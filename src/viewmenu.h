#ifndef VIEWMENU_H
#define VIEWMENU_H

#include <QObject>

class QMainWindow;
class QComboBox;
class QOpenGLWidget;

// Classe  menu « Vue »
// et les boutons de zoom « + » et « - »
class ViewMenu : public QObject {
    Q_OBJECT

public:
    // Le constructeur : appelé une seule fois, au démarrage
    explicit ViewMenu(QMainWindow* mainWindow);

private slots:

    // Appelée quand l'utilisateur choisit une ligne dans le combo « Vue »
    void onViewComboChosen(int chosenIndex);

    void zoomIn();
    void zoomOut();
    void switchTo3DView();
    void switchTo2DView();

private:

    QOpenGLWidget* findMapWidget();

    // Change le zoom de la carte :  pour zoomer ou dézoomer
    void changeZoom(int zoomChange);

    QMainWindow* m_mainWindow = nullptr;   // la fenêtre principale
    QComboBox*   m_viewCombo = nullptr;
};

#endif // VIEWMENU_H
