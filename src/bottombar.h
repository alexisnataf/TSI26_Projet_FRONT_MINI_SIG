#ifndef BOTTOMBAR_H
#define BOTTOMBAR_H

#include <QWidget>

class MapWidget3D;
class QDoubleSpinBox;
class QLineEdit;
class QPushButton;

// Barre inférieure (US4-116) : SCR, rotation, inclinaison, zoom et coordonnées.
// Elle se synchronise avec la carte OpenGL (MapWidget) via attachMap().
class BottomBar : public QWidget
{
    Q_OBJECT

public:
    explicit BottomBar(QWidget *parent = nullptr);

    // A appeler une fois le QML chargé. Tant qu'aucune carte n'est attachée,
    // les champs restent désactivés.
    void attachMap(MapWidget3D *map);

public slots:
    // Position de la souris sur la carte (émise par map.qml).
    void onMouseCoordinate(double lat, double lon);
    // Position de la souris dans le SCR du projet (x = lon / y = lat en EPSG:4326)
    void onMouseMapPosition(double x, double y);

    // Active le champ Inclinaison (mode 3D) ou le grise et remet la carte à plat.
    // Point d'accroche pour la future US du mode 3D : pas encore branché.
    void set3DMode(bool on);

private slots:
    void onViewChanged();       // met à jour rotation, inclinaison, zoom et emprise
    void updateExtent();
    void applyRotation();
    void applyTilt();
    void applyZoom();
    void applyCoordinates();
    void showCrsDialog();

private:
    void setCoordinatesError(bool error);
    void updateCrsTexts();          // libellés, aides et formats selon le SCR du projet
    bool geographic() const;        // SCR du projet en degrés (EPSG:4326)
    QString formatPosition(double x, double y, int decimalsMeters, int decimalsDegrees) const;

    MapWidget3D      *m_map = nullptr;
    // Inclinaison active par défaut ; le futur mode 3D pourra la piloter via set3DMode().
    bool            m_3dMode = true;

    QPushButton    *m_crsButton = nullptr;
    QDoubleSpinBox *m_rotation = nullptr;
    QDoubleSpinBox *m_tilt = nullptr;
    QDoubleSpinBox *m_zoom = nullptr;
    QLineEdit      *m_coords = nullptr;
    QLineEdit      *m_extent = nullptr;
};

#endif // BOTTOMBAR_H
