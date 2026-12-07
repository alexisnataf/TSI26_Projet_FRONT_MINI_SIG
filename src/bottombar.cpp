#include "bottombar.h"

#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QGeoCoordinate>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QToolTip>
#include <QVBoxLayout>
#include <QVariant>

namespace {

QDoubleSpinBox *makeSpinBox(QWidget *parent, double min, double max,
                            const QString &suffix, const QString &tooltip)
{
    auto *box = new QDoubleSpinBox(parent);
    box->setRange(min, max);
    box->setDecimals(1);
    box->setSuffix(suffix);
    box->setToolTip(tooltip);
    box->setKeyboardTracking(false);
    box->setAlignment(Qt::AlignRight);
    return box;
}

} // namespace

BottomBar::BottomBar(QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(4, 0, 4, 0);
    layout->setSpacing(6);

    // --- SCR : visuel uniquement pour l'instant ---
    m_crsButton = new QPushButton(tr("SCR : EPSG:4326"), this);
    m_crsButton->setToolTip(tr("Changer le système de coordonnées de référence"));
    connect(m_crsButton, &QPushButton::clicked, this, &BottomBar::showCrsDialog);

    m_rotation = makeSpinBox(this, 0.0, 360.0, QStringLiteral("°"),
                             tr("Rotation de la carte (degrés)"));
    m_rotation->setWrapping(true);

    m_tilt = makeSpinBox(this, 0.0, 0.0, QStringLiteral("°"),
                         tr("Inclinaison de la vue (mode 3D uniquement)"));

    m_zoom = makeSpinBox(this, 0.0, 20.0, QString(), tr("Niveau de zoom de la carte"));

    m_coords = new QLineEdit(this);
    m_coords->setPlaceholderText(tr("lat, lon"));
    m_coords->setToolTip(tr("Position de la souris (lat, lon en degrés).\n"
                            "Saisir des coordonnées puis Entrée pour centrer la carte."));
    m_coords->setMinimumWidth(170);

    m_extent = new QLineEdit(this);
    m_extent->setReadOnly(true);
    m_extent->setToolTip(tr("Emprise de la vue courante :\n"
                            "lat min, lon min : lat max, lon max (degrés)"));
    m_extent->setMinimumWidth(290);

    // Ordre de gauche à droite : Emprise, Coordonnées, Zoom, Inclinaison, Rotation, SCR
    // Le stretch en tête colle l'ensemble à droite de la barre.
    layout->addStretch(1);
    layout->addWidget(new QLabel(tr("Emprise"), this));
    layout->addWidget(m_extent);
    layout->addWidget(new QLabel(tr("Coordonnées"), this));
    layout->addWidget(m_coords);
    layout->addWidget(new QLabel(tr("Zoom"), this));
    layout->addWidget(m_zoom);
    layout->addWidget(new QLabel(tr("Inclinaison"), this));
    layout->addWidget(m_tilt);
    layout->addWidget(new QLabel(tr("Rotation"), this));
    layout->addWidget(m_rotation);
    layout->addWidget(m_crsButton);

    // valueChanged (et non editingFinished) pour que les flèches et les touches
    // haut/bas agissent aussi. keyboardTracking(false) : pas d'envoi à chaque frappe.
    connect(m_rotation, qOverload<double>(&QDoubleSpinBox::valueChanged),
            this, &BottomBar::applyRotation);
    connect(m_tilt, qOverload<double>(&QDoubleSpinBox::valueChanged),
            this, &BottomBar::applyTilt);
    connect(m_zoom, qOverload<double>(&QDoubleSpinBox::valueChanged),
            this, &BottomBar::applyZoom);
    connect(m_coords, &QLineEdit::returnPressed, this, &BottomBar::applyCoordinates);
    connect(m_coords, &QLineEdit::textEdited, this, [this] { setCoordinatesError(false); });

    // Désactivé tant qu'aucune carte n'est attachée.
    for (QWidget *w : {static_cast<QWidget *>(m_rotation), static_cast<QWidget *>(m_tilt),
                       static_cast<QWidget *>(m_zoom), static_cast<QWidget *>(m_coords),
                       static_cast<QWidget *>(m_extent)})
        w->setEnabled(false);
}

void BottomBar::attachMap(QObject *map)
{
    if (!map)
        return;
    m_map = map;

    // Bloqués : un recadrage de valeur par setRange ne doit pas être renvoyé à la carte.
    const QSignalBlocker blockZoom(m_zoom);
    const QSignalBlocker blockTilt(m_tilt);
    m_zoom->setRange(map->property("minimumZoomLevel").toDouble(),
                     map->property("maximumZoomLevel").toDouble());
    m_tilt->setRange(map->property("minimumTilt").toDouble(),
                     map->property("maximumTilt").toDouble());

    connect(map, SIGNAL(bearingChanged(qreal)), this, SLOT(onBearingChanged()));
    connect(map, SIGNAL(tiltChanged(qreal)), this, SLOT(onTiltChanged()));
    connect(map, SIGNAL(zoomLevelChanged(qreal)), this, SLOT(onZoomLevelChanged()));

    // L'emprise dépend de tout ce qui change la vue.
    for (const char *sig : {SIGNAL(centerChanged(QGeoCoordinate)), SIGNAL(zoomLevelChanged(qreal)),
                            SIGNAL(bearingChanged(qreal)), SIGNAL(tiltChanged(qreal)),
                            SIGNAL(widthChanged()), SIGNAL(heightChanged())})
        connect(map, sig, this, SLOT(updateExtent()));

    onBearingChanged();
    onTiltChanged();
    onZoomLevelChanged();
    updateExtent();

    const QGeoCoordinate center = map->property("center").value<QGeoCoordinate>();
    if (center.isValid())
        onMouseCoordinate(center.latitude(), center.longitude());

    m_rotation->setEnabled(true);
    m_zoom->setEnabled(true);
    m_coords->setEnabled(true);
    m_extent->setEnabled(true);
    m_tilt->setEnabled(m_3dMode);
}

void BottomBar::onMouseCoordinate(double lat, double lon)
{
    // On n'écrase pas ce que l'utilisateur est en train de taper.
    if (m_coords->hasFocus())
        return;
    m_coords->setText(QStringLiteral("%1, %2").arg(lat, 0, 'f', 5).arg(lon, 0, 'f', 5));
}

void BottomBar::set3DMode(bool on)
{
    m_3dMode = on;
    m_tilt->setEnabled(on && m_map);
    if (!on && m_map)
        m_map->setProperty("tilt", m_tilt->minimum());
}

void BottomBar::onBearingChanged()
{
    const QSignalBlocker blocker(m_rotation);
    m_rotation->setValue(m_map->property("bearing").toDouble());
}

void BottomBar::onTiltChanged()
{
    const QSignalBlocker blocker(m_tilt);
    m_tilt->setValue(m_map->property("tilt").toDouble());
}

void BottomBar::onZoomLevelChanged()
{
    const QSignalBlocker blocker(m_zoom);
    m_zoom->setValue(m_map->property("zoomLevel").toDouble());
}

void BottomBar::updateExtent()
{
    if (!m_map)
        return;

    const double w = m_map->property("width").toDouble();
    const double h = m_map->property("height").toDouble();
    if (w <= 0.0 || h <= 0.0)
        return;

    // Les 4 coins de la vue : gère la rotation (le rectangle englobant les contient tous).
    // En 3D, un coin peut viser au-dessus de l'horizon : il est alors ignoré.
    double latMin = 90.0, latMax = -90.0, lonMin = 180.0, lonMax = -180.0;
    bool any = false;
    for (const QPointF &corner : {QPointF(0, 0), QPointF(w, 0), QPointF(0, h), QPointF(w, h)}) {
        QGeoCoordinate c;
        QMetaObject::invokeMethod(m_map, "toCoordinate", Q_RETURN_ARG(QGeoCoordinate, c),
                                  Q_ARG(QPointF, corner), Q_ARG(bool, false));
        if (!c.isValid())
            continue;
        any = true;
        latMin = qMin(latMin, c.latitude());
        latMax = qMax(latMax, c.latitude());
        lonMin = qMin(lonMin, c.longitude());
        lonMax = qMax(lonMax, c.longitude());
    }

    if (!any) {
        m_extent->clear();
        return;
    }
    m_extent->setText(QStringLiteral("%1, %2 : %3, %4")
                          .arg(latMin, 0, 'f', 4).arg(lonMin, 0, 'f', 4)
                          .arg(latMax, 0, 'f', 4).arg(lonMax, 0, 'f', 4));
    m_extent->setCursorPosition(0);
}

void BottomBar::applyRotation()
{
    if (m_map)
        m_map->setProperty("bearing", m_rotation->value());
}

void BottomBar::applyTilt()
{
    if (m_map && m_3dMode)
        m_map->setProperty("tilt", m_tilt->value());
}

void BottomBar::applyZoom()
{
    if (m_map)
        m_map->setProperty("zoomLevel", m_zoom->value());
}

void BottomBar::applyCoordinates()
{
    if (!m_map)
        return;

    // Accepte "lat, lon", "lat; lon" ou "lat lon" (point décimal).
    const QStringList parts = m_coords->text().trimmed().split(
        QRegularExpression(QStringLiteral("\\s*[,;]\\s*|\\s+")), Qt::SkipEmptyParts);

    bool okLat = false;
    bool okLon = false;
    const double lat = parts.size() == 2 ? parts[0].toDouble(&okLat) : 0.0;
    const double lon = parts.size() == 2 ? parts[1].toDouble(&okLon) : 0.0;

    if (!okLat || !okLon || lat < -90.0 || lat > 90.0 || lon < -180.0 || lon > 180.0) {
        setCoordinatesError(true);
        QToolTip::showText(m_coords->mapToGlobal(QPoint(0, -m_coords->height())),
                           tr("Format attendu : lat, lon (ex. 45.76400, 4.83570)"), m_coords);
        return;
    }

    setCoordinatesError(false);
    m_map->setProperty("center", QVariant::fromValue(QGeoCoordinate(lat, lon)));
    m_coords->clearFocus();
}

void BottomBar::setCoordinatesError(bool error)
{
    m_coords->setStyleSheet(error ? QStringLiteral("QLineEdit { border: 1px solid red; }")
                                  : QString());
}

void BottomBar::showCrsDialog()
{
    // TODO : appliquer la reprojection quand le back exposera une fonction dédiée.
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Système de coordonnées de référence"));

    auto *layout = new QVBoxLayout(&dialog);
    layout->addWidget(new QLabel(tr("Choisir le SCR de la vue :"), &dialog));

    auto *list = new QListWidget(&dialog);
    list->addItems({QStringLiteral("EPSG:4326 - WGS 84"),
                    QStringLiteral("EPSG:3857 - WGS 84 / Pseudo-Mercator"),
                    QStringLiteral("EPSG:2154 - RGF93 v1 / Lambert-93")});
    list->setCurrentRow(0);
    layout->addWidget(list);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                         &dialog);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);

    dialog.exec();
}
