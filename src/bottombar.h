#ifndef BOTTOMBAR_H
#define BOTTOMBAR_H

#include <QWidget>

class QDoubleSpinBox;
class QLineEdit;
class QPushButton;

// Barre inférieure (US4-116) : SCR, rotation, inclinaison, zoom et coordonnées.
// Elle se synchronise avec l'objet Map du QML (objectName "map") via attachMap().
class BottomBar : public QWidget
{
    Q_OBJECT

public:
    explicit BottomBar(QWidget *parent = nullptr);

    // A appeler une fois le QML chargé. Tant qu'aucune carte n'est attachée,
    // les champs restent désactivés.
    void attachMap(QObject *map);

public slots:
    // Position de la souris sur la carte (émise par map.qml).
    void onMouseCoordinate(double lat, double lon);

    // Active le champ Inclinaison (mode 3D) ou le grise et remet la carte à plat.
    // Point d'accroche pour la future US du mode 3D : pas encore branché.
    void set3DMode(bool on);

private slots:
    void onBearingChanged();
    void onTiltChanged();
    void onZoomLevelChanged();
    void updateExtent();
    void applyRotation();
    void applyTilt();
    void applyZoom();
    void applyCoordinates();
    void showCrsDialog();

private:
    void setCoordinatesError(bool error);

    QObject        *m_map = nullptr;
    bool            m_3dMode = false;

    QPushButton    *m_crsButton = nullptr;
    QDoubleSpinBox *m_rotation = nullptr;
    QDoubleSpinBox *m_tilt = nullptr;
    QDoubleSpinBox *m_zoom = nullptr;
    QLineEdit      *m_coords = nullptr;
    QLineEdit      *m_extent = nullptr;
};

#endif // BOTTOMBAR_H
