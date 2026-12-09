#ifndef VIEWMENU_H
#define VIEWMENU_H

#include <QObject>

class QMainWindow;
class QComboBox;
class QPushButton;
class MapWidget;

// Cette classe gère le menu « Vue » et les boutons de la carte :
// zoom + et -, vue 2D et vue 3D
class ViewMenu : public QObject {
    Q_OBJECT

public:
    explicit ViewMenu(QMainWindow* mainWindow);

private slots:
    void onViewComboChosen(int chosenIndex);
    void zoomIn();
    void zoomOut();
    void switchTo3DView();
    void switchTo2DView();
    void apply3DView();
    void apply2DView();

private:
    MapWidget* findMapWidget();
    void changeZoom(int zoomChange);

    QMainWindow* m_mainWindow = nullptr;
    QComboBox*   m_viewCombo = nullptr;
    QPushButton* m_button2D = nullptr;   // le bouton 2D (dessiné dans le .ui)
    QPushButton* m_button3D = nullptr;   // le bouton 3D (dessiné dans le .ui)
};

#endif // VIEWMENU_H
