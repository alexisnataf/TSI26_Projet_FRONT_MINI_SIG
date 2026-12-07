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

    layout->addStretch(1);
    layout->addWidget(m_crsButton);
    layout->addWidget(new QLabel(tr("Rotation"), this));
    layout->addWidget(m_rotation);
    layout->addWidget(new QLabel(tr("Inclinaison"), this));
    layout->addWidget(m_tilt);
    layout->addWidget(new QLabel(tr("Zoom"), this));
    layout->addWidget(m_zoom);
    layout->addWidget(new QLabel(tr("Coordonnées"), this));
    layout->addWidget(m_coords);

    connect(m_rotation, &QDoubleSpinBox::editingFinished, this, &BottomBar::applyRotation);
    connect(m_tilt, &QDoubleSpinBox::editingFinished, this, &BottomBar::applyTilt);
    connect(m_zoom, &QDoubleSpinBox::editingFinished, this, &BottomBar::applyZoom);
    connect(m_coords, &QLineEdit::returnPressed, this, &BottomBar::applyCoordinates);
    connect(m_coords, &QLineEdit::textEdited, this, [this] { setCoordinatesError(false); });

    // Désactivé tant qu'aucune carte n'est attachée.
    for (QWidget *w : {static_cast<QWidget *>(m_rotation), static_cast<QWidget *>(m_tilt),
                       static_cast<QWidget *>(m_zoom), static_cast<QWidget *>(m_coords)})
        w->setEnabled(false);
}

void BottomBar::attachMap(QObject *map)
{
    if (!map)
        return;
    m_map = map;

    m_zoom->setRange(map->property("minimumZoomLevel").toDouble(),
                     map->property("maximumZoomLevel").toDouble());
    m_tilt->setRange(map->property("minimumTilt").toDouble(),
                     map->property("maximumTilt").toDouble());

    connect(map, SIGNAL(bearingChanged(qreal)), this, SLOT(onBearingChanged()));
    connect(map, SIGNAL(tiltChanged(qreal)), this, SLOT(onTiltChanged()));
    connect(map, SIGNAL(zoomLevelChanged(qreal)), this, SLOT(onZoomLevelChanged()));

    onBearingChanged();
    onTiltChanged();
    onZoomLevelChanged();

    const QGeoCoordinate center = map->property("center").value<QGeoCoordinate>();
    if (center.isValid())
        onMouseCoordinate(center.latitude(), center.longitude());

    m_rotation->setEnabled(true);
    m_zoom->setEnabled(true);
    m_coords->setEnabled(true);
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
