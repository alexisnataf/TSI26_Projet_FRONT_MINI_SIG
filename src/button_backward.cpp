#include "button_backward.h"
#include "mapwidget3D.h"

#include <QGeoCoordinate>
#include <QToolButton>
#include <QtMath>

bool BottomReturn::ViewSnapshot::operator==(const ViewSnapshot &o) const
{
    return qAbs(lat - o.lat) < 1e-7 && qAbs(lon - o.lon) < 1e-7
           && qAbs(zoom - o.zoom) < 1e-3 && qAbs(bearing - o.bearing) < 1e-3
           && qAbs(tilt - o.tilt) < 1e-3;
}

BottomReturn::BottomReturn(MapWidget3D *map, QToolButton *back, QToolButton *forward,
                           QObject *parent)
    : QObject(parent), m_map(map), m_back(back), m_forward(forward)
{
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(400);   // ms sans mouvement avant d'enregistrer la vue
    connect(&m_debounce, &QTimer::timeout, this, &BottomReturn::recordView);

    if (m_back) {
        // On remplace le message "Non implémenté" de l'IconBar.
        QObject::disconnect(m_back, &QToolButton::clicked, nullptr, nullptr);
        connect(m_back, &QToolButton::clicked, this, &BottomReturn::goBack);
    }
    if (m_forward) {
        QObject::disconnect(m_forward, &QToolButton::clicked, nullptr, nullptr);
        connect(m_forward, &QToolButton::clicked, this, &BottomReturn::goForward);
    }

    if (m_map) {
        connect(m_map, &MapWidget3D::viewChanged, this, &BottomReturn::onViewChanged);
        // La carte n'a pas encore de couche à ce stade : la vue initiale est enregistrée
        // dès le premier changement de vue (voir recordView()).
    }
    updateButtons();
}

bool BottomReturn::canGoBack() const    { return m_index > 0; }
bool BottomReturn::canGoForward() const { return m_index >= 0 && m_index + 1 < static_cast<int>(m_history.size()); }

BottomReturn::ViewSnapshot BottomReturn::currentView() const
{
    ViewSnapshot v;
    const QGeoCoordinate c = m_map->center();
    v.lat = c.latitude();
    v.lon = c.longitude();
    v.zoom = m_map->zoomLevel();
    v.bearing = m_map->bearing();
    v.tilt = m_map->tilt();
    return v;
}

void BottomReturn::onViewChanged()
{
    if (m_restoring)
        return;
    m_debounce.start();   // relance le délai à chaque mouvement
}

void BottomReturn::recordView()
{
    if (!m_map || !m_map->center().isValid())
        return;

    const ViewSnapshot v = currentView();
    if (m_index >= 0 && m_history[m_index] == v)
        return;   // rien n'a vraiment changé

    // Nouvelle action après un retour en arrière : on supprime la branche "en avant".
    m_history.resize(m_index + 1);
    m_history.push_back(v);
    if (static_cast<int>(m_history.size()) > MaxHistory)
        m_history.erase(m_history.begin());
    m_index = static_cast<int>(m_history.size()) - 1;
    updateButtons();
}

void BottomReturn::goBack()
{
    // Si la vue a bougé depuis la dernière entrée (délai pas encore écoulé), on l'enregistre
    // d'abord pour pouvoir y revenir avec "Retour en avant".
    if (m_debounce.isActive()) {
        m_debounce.stop();
        recordView();
    }
    if (!canGoBack())
        return;
    --m_index;
    restore(m_history[m_index]);
}

void BottomReturn::goForward()
{
    if (m_debounce.isActive()) {
        m_debounce.stop();
        recordView();
    }
    if (!canGoForward())
        return;
    ++m_index;
    restore(m_history[m_index]);
}

void BottomReturn::restore(const ViewSnapshot &v)
{
    if (!m_map)
        return;
    m_restoring = true;   // les setters ci-dessous émettent viewChanged() : à ignorer
    m_map->setZoomLevel(v.zoom);
    m_map->setCenter(QGeoCoordinate(v.lat, v.lon));
    m_map->setBearing(v.bearing);
    m_map->setTilt(v.tilt);
    m_restoring = false;
    updateButtons();
}

void BottomReturn::updateButtons()
{
    if (m_back)
        m_back->setEnabled(canGoBack());
    if (m_forward)
        m_forward->setEnabled(canGoForward());
}
