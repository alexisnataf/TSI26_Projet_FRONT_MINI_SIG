#ifndef VIEWMENU_H
#define VIEWMENU_H

#include <QObject>

class QMainWindow;
class QAction;
class QMenu;
class QPushButton;
class MapWidget3D;

// Cette classe gère le menu « Vue » de la barre de menus et les boutons de la carte :
// zoom + et -, zoom sur la couche, vue 2D et vue 3D
class ViewMenu : public QObject {
    Q_OBJECT

public:
    ViewMenu(QMainWindow* mainWindow, QMenu* menu);

signals:
    // « Zoomer sur la couche » : MainWindow sait quelle couche est sélectionnée
    void zoomToLayerRequested();

private slots:
    void on3DActionTriggered(bool checked);
    void zoomIn();
    void zoomOut();
    void switchTo3DView();
    void switchTo2DView();
    void apply3DView();
    void apply2DView();

private:
    MapWidget3D* findMapWidget();
    void changeZoom(int zoomChange);

    QMainWindow* m_mainWindow = nullptr;
    QAction*     m_action3D = nullptr;   // « Passer en vue 3D » (case à cocher)
    QPushButton* m_button2D = nullptr;   // le bouton 2D (dessiné dans le .ui)
    QPushButton* m_button3D = nullptr;   // le bouton 3D (dessiné dans le .ui)
};

#endif // VIEWMENU_H
