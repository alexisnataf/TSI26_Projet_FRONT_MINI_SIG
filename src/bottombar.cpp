#include "bottombar.h"
#include "mapwidget3D.h"
#include "preparation_couche.h"
#include "crs.h"

#include <cmath>

#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QGeoCoordinate>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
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

}

BottomBar::BottomBar(QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(4, 0, 4, 0);
    layout->setSpacing(6);

    // --- SCR de la vue : Lambert-93 par défaut, comme la carte ---
    m_crsButton = new QPushButton(tr("SCR : EPSG:2154"), this);
    m_crsButton->setToolTip(tr("Changer le système de coordonnées de référence"));
    connect(m_crsButton, &QPushButton::clicked, this, &BottomBar::showCrsDialog);

    m_rotation = makeSpinBox(this, 0.0, 360.0, QStringLiteral("°"),
                             tr("Rotation de la carte (degrés)"));
    m_rotation->setWrapping(true);
    m_rotation->setSingleStep(5.0);

    m_tilt = makeSpinBox(this, 0.0, 0.0, QStringLiteral("°"),
                         tr("Inclinaison de la vue (mode 3D uniquement)"));
    m_tilt->setSingleStep(5.0);

    m_zoom = makeSpinBox(this, 0.0, 20.0, QString(), tr("Niveau de zoom de la carte"));

    // Coordonnées et emprise : dans le SCR du projet (textes posés par updateCrsTexts)
    m_coords = new QLineEdit(this);
    m_coords->setMinimumWidth(170);

    m_extent = new QLineEdit(this);
    m_extent->setReadOnly(true);
    m_extent->setMinimumWidth(290);
    updateCrsTexts();

    layout->addStretch(1);
    layout->addWidget(new QLabel(tr("Emprise"), this));
    layout->addWidget(m_extent);
    layout->addWidget(new QLabel(tr("Coordonnées"), this));
    layout->addWidget(m_coords);
    layout->addWidget(new QLabel(tr("Zoom"), this));
    layout->addWidget(m_zoom);
    layout->addWidget(new QLabel(tr("Rotation"), this));
    layout->addWidget(m_rotation);
    layout->addWidget(new QLabel(tr("Inclinaison"), this));
    layout->addWidget(m_tilt);
    layout->addWidget(m_crsButton);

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

void BottomBar::attachMap(MapWidget3D *map)
{
    if (!map)
        return;
    m_map = map;

    const QSignalBlocker blockZoom(m_zoom);
    const QSignalBlocker blockTilt(m_tilt);
    m_zoom->setRange(MapWidget3D::MinZoomLevel, MapWidget3D::MaxZoomLevel);
    m_tilt->setRange(MapWidget3D::MinTilt, MapWidget3D::MaxTilt);

    connect(map, &MapWidget3D::viewChanged, this, &BottomBar::onViewChanged);
    // Le bouton SCR affiche toujours le SCR réel de la vue
    updateCrsTexts();
    connect(map, &prep::viewCrsChanged, this, [this] {
        updateCrsTexts();
        updateExtent();
    });
    onViewChanged();

    const QGeoCoordinate center = map->center();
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

bool BottomBar::geographic() const
{
    return crs::isGeographic(m_map ? m_map->viewCrs() : crs::kDefaultCrs);
}

// En degrés : « lat, lon » ; en mètres : « X, Y »
QString BottomBar::formatPosition(double x, double y, int decimalsMeters, int decimalsDegrees) const
{
    if (geographic())
        return QStringLiteral("%1, %2").arg(y, 0, 'f', decimalsDegrees).arg(x, 0, 'f', decimalsDegrees);
    return QStringLiteral("%1, %2").arg(x, 0, 'f', decimalsMeters).arg(y, 0, 'f', decimalsMeters);
}

void BottomBar::updateCrsTexts()
{
    const QString epsg = m_map ? m_map->viewCrs() : crs::kDefaultCrs;
    m_crsButton->setText(tr("SCR : %1").arg(epsg));
    m_crsButton->setToolTip(tr("SCR du projet : %1\nCliquer pour le changer").arg(crs::displayName(epsg)));
    if (geographic()) {
        m_coords->setPlaceholderText(tr("lat, lon"));
        m_coords->setToolTip(tr("Position de la souris (lat, lon en degrés, %1).\n"
                                "Saisir des coordonnées puis Entrée pour centrer la carte.").arg(epsg));
        m_extent->setToolTip(tr("Emprise de la vue courante (%1) :\n"
                                "lat min, lon min : lat max, lon max (degrés)").arg(epsg));
    } else {
        m_coords->setPlaceholderText(tr("X, Y (m)"));
        m_coords->setToolTip(tr("Position de la souris (X, Y en mètres, %1).\n"
                                "Saisir des coordonnées puis Entrée pour centrer la carte.").arg(epsg));
        m_extent->setToolTip(tr("Emprise de la vue courante (%1) :\n"
                                "X min, Y min : X max, Y max (mètres)").arg(epsg));
    }
    if (!m_coords->hasFocus()) m_coords->clear();
}

void BottomBar::onMouseMapPosition(double x, double y)
{
    // On n'écrase pas ce que l'utilisateur est en train de taper.
    if (m_coords->hasFocus())
        return;
    m_coords->setText(formatPosition(x, y, 2, 5));
}

void BottomBar::set3DMode(bool on)
{
    m_3dMode = on;
    m_tilt->setEnabled(on && m_map);
    if (!on && m_map)
        m_map->setTilt(MapWidget3D::MinTilt);
}

void BottomBar::onViewChanged()
{
    if (!m_map)
        return;
    {
        const QSignalBlocker b1(m_rotation);
        const QSignalBlocker b2(m_tilt);
        const QSignalBlocker b3(m_zoom);
        m_rotation->setValue(m_map->bearing());
        m_tilt->setValue(m_map->tilt());
        m_zoom->setValue(m_map->zoomLevel());
    }
    updateExtent();
}

void BottomBar::updateExtent()
{
    if (!m_map)
        return;

    const double w = m_map->width();
    const double h = m_map->height();
    if (w <= 0.0 || h <= 0.0)
        return;

    // Les 4 coins de la vue, dans le SCR du projet : gère la rotation (le rectangle englobant
    // les contient tous). En 3D, un coin peut viser au-dessus de l'horizon : il est alors ignoré.
    double minX = HUGE_VAL, minY = HUGE_VAL, maxX = -HUGE_VAL, maxY = -HUGE_VAL;
    bool any = false;
    for (const QPointF &corner : {QPointF(0, 0), QPointF(w, 0), QPointF(0, h), QPointF(w, h)}) {
        double x, y;
        if (!m_map->screenToMap(corner, x, y))
            continue;
        any = true;
        minX = qMin(minX, x); maxX = qMax(maxX, x);
        minY = qMin(minY, y); maxY = qMax(maxY, y);
    }

    if (!any) {
        m_extent->clear();
        return;
    }
    m_extent->setText(formatPosition(minX, minY, 0, 4) + QStringLiteral(" : ")
                      + formatPosition(maxX, maxY, 0, 4));
    m_extent->setCursorPosition(0);
}

void BottomBar::applyRotation()
{
    if (m_map)
        m_map->setBearing(m_rotation->value());
}

void BottomBar::applyTilt()
{
    if (m_map && m_3dMode)
        m_map->setTilt(m_tilt->value());
}

void BottomBar::applyZoom()
{
    if (m_map)
        m_map->setZoomLevel(m_zoom->value());
}

void BottomBar::applyCoordinates()
{
    if (!m_map)
        return;

    // Accepte "a, b", "a; b" ou "a b" (point décimal) : lat, lon en degrés, sinon X, Y en mètres
    const QStringList parts = m_coords->text().trimmed().split(
        QRegularExpression(QStringLiteral("\\s*[,;]\\s*|\\s+")), Qt::SkipEmptyParts);

    bool okA = false;
    bool okB = false;
    const double a = parts.size() == 2 ? parts[0].toDouble(&okA) : 0.0;
    const double b = parts.size() == 2 ? parts[1].toDouble(&okB) : 0.0;
    const bool deg = geographic();
    const bool inRange = !deg || (a >= -90.0 && a <= 90.0 && b >= -180.0 && b <= 180.0);

    if (!okA || !okB || !inRange) {
        setCoordinatesError(true);
        QToolTip::showText(m_coords->mapToGlobal(QPoint(0, -m_coords->height())),
                           deg ? tr("Format attendu : lat, lon (ex. 45.76400, 4.83570)")
                               : tr("Format attendu : X, Y en mètres (ex. 652000, 6862000)"),
                           m_coords);
        return;
    }

    setCoordinatesError(false);
    if (deg)
        m_map->setCenterMap(b, a);      // x = lon, y = lat
    else
        m_map->setCenterMap(a, b);
    m_coords->clearFocus();
}

void BottomBar::setCoordinatesError(bool error)
{
    m_coords->setStyleSheet(error ? QStringLiteral("QLineEdit { border: 1px solid red; }")
                                  : QString());
}

void BottomBar::showCrsDialog()
{
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Système de coordonnées de référence"));

    auto *layout = new QVBoxLayout(&dialog);
    layout->addWidget(new QLabel(tr("Choisir le SCR de la vue :"), &dialog));

    auto *list = new QListWidget(&dialog);
    for (const QString &epsg : crs::supportedCrs())      // EPSG:2154 (par défaut) en tête
        list->addItem(crs::displayName(epsg));
    // Présélection du SCR actuel de la vue
    const QString current = m_map ? m_map->viewCrs() : crs::kDefaultCrs;
    list->setCurrentRow(0);
    for (int i = 0; i < list->count(); ++i)
        if (list->item(i)->text().startsWith(current + QLatin1Char(' ')))
            list->setCurrentRow(i);
    layout->addWidget(list);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                         &dialog);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);
    connect(list, &QListWidget::itemDoubleClicked, &dialog, &QDialog::accept);

    if (dialog.exec() != QDialog::Accepted || !m_map || !list->currentItem())
        return;
    // « EPSG:3857 - Pseudo-Mercator » -> « EPSG:3857 » : la carte reprojette toutes les couches
    const QString epsg = list->currentItem()->text().section(QLatin1Char(' '), 0, 0);
    QString error;
    if (!m_map->setViewCrs(epsg, &error))
        QMessageBox::warning(this, tr("Changement de SCR impossible"), error);
}
