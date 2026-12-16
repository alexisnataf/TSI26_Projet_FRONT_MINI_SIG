#include "viewmenu.h"
#include "bottombar.h"
#include "mapwidget.h"

#include <QAction>
#include <QButtonGroup>
#include <QDebug>
#include <QKeySequence>
#include <QList>
#include <QMainWindow>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

// Inclinaison de la carte en vue 3D (en degrés), valeur provisoire
static const double TILT_3D_DEGREES = 45.0;

// Taille des boutons « + » et « - » posés sur la carte
static const int ZOOM_BUTTON_SIZE = 36;


ViewMenu::ViewMenu(QMainWindow* mainWindow, QMenu* menu) : QObject(mainWindow)
{
    m_mainWindow = mainWindow;

    // Entrées du menu « Vue ». Les raccourcis portés par les actions sont actifs
    // dans toute la fenêtre : Ctrl+Maj++ pour zoomer, Ctrl+Maj+- pour dézoomer
    QAction* zoomInAction = menu->addAction("Zoom +", this, &ViewMenu::zoomIn);
    zoomInAction->setShortcut(QKeySequence("Ctrl+Shift++"));
    QAction* zoomOutAction = menu->addAction("Zoom -", this, &ViewMenu::zoomOut);
    zoomOutAction->setShortcut(QKeySequence("Ctrl+Shift+-"));
    menu->addAction("Zoomer sur la couche", this, &ViewMenu::zoomToLayerRequested);

    m_action3D = menu->addAction("Passer en vue 3D");
    m_action3D->setCheckable(true);
    connect(m_action3D, &QAction::triggered, this, &ViewMenu::on3DActionTriggered);

    // On retrouve les boutons 2D et 3D déjà dessinés dans l'interface (par leur texte).
    // Ils RESTENT à leur place : on ne les déplace pas.
    const QList<QPushButton*> allButtons = mainWindow->findChildren<QPushButton*>();
    for (QPushButton* oneButton : allButtons) {
        if (oneButton->text() == "2D") m_button2D = oneButton;
        if (oneButton->text() == "3D") m_button3D = oneButton;
    }

    // 2D et 3D : un seul des deux est « enfoncé » à la fois (2D au départ),
    // pour que l'on voie toujours dans quel mode on est
    if (m_button2D != nullptr && m_button3D != nullptr) {
        m_button2D->setCheckable(true);
        m_button3D->setCheckable(true);
        m_button2D->setChecked(true);

        QButtonGroup* viewModeGroup = new QButtonGroup(this);
        viewModeGroup->setExclusive(true);
        viewModeGroup->addButton(m_button2D);
        viewModeGroup->addButton(m_button3D);

        // Un clic sur un bouton (ou sur le menu « Vue ») applique le mode
        connect(m_button2D, SIGNAL(clicked()), this, SLOT(apply2DView()));
        connect(m_button3D, SIGNAL(clicked()), this, SLOT(apply3DView()));
    }

    // Au démarrage on est en 2D. On attend la fin de la construction de la fenêtre
    // (la barre du bas n'existe pas encore à cet instant), puis on applique le mode 2D.
    QTimer::singleShot(0, this, SLOT(apply2DView()));

    // Les boutons « + » et « - » placés À L'INTÉRIEUR de la carte, en bas à droite
    MapWidget* mapWidget = findMapWidget();
    if (mapWidget != nullptr && mapWidget->layout() == nullptr) {

        // Les boutons ont la carte comme parent : ils s'affichent par-dessus
        QPushButton* zoomInButton = new QPushButton("+", mapWidget);
        zoomInButton->setToolTip("Zoom + (Ctrl+Maj++)");
        zoomInButton->setFixedSize(ZOOM_BUTTON_SIZE, ZOOM_BUTTON_SIZE);
        connect(zoomInButton, SIGNAL(clicked()), this, SLOT(zoomIn()));

        QPushButton* zoomOutButton = new QPushButton("-", mapWidget);
        zoomOutButton->setToolTip("Zoom - (Ctrl+Maj+-)");
        zoomOutButton->setFixedSize(ZOOM_BUTTON_SIZE, ZOOM_BUTTON_SIZE);
        connect(zoomOutButton, SIGNAL(clicked()), this, SLOT(zoomOut()));

        // Une mise en page verticale dans la carte : les boutons restent en bas à droite,
        // même quand la fenêtre est redimensionnée
        QVBoxLayout* buttonsLayout = new QVBoxLayout(mapWidget);
        buttonsLayout->setContentsMargins(10, 10, 10, 10);
        buttonsLayout->setSpacing(5);
        buttonsLayout->addStretch();   // pousse les boutons vers le bas
        buttonsLayout->addWidget(zoomInButton, 0, Qt::AlignRight);
        buttonsLayout->addWidget(zoomOutButton, 0, Qt::AlignRight);
    }
}


// Case « Passer en vue 3D » cochée : vue 3D ; décochée : retour en 2D
void ViewMenu::on3DActionTriggered(bool checked)
{
    if (checked) {
        switchTo3DView();
    } else {
        switchTo2DView();
    }
}


// Cherche la carte OpenGL (MapWidget)
MapWidget* ViewMenu::findMapWidget()
{
    MapWidget* mapWidget = m_mainWindow->findChild<MapWidget*>();
    if (mapWidget == nullptr) {
        qWarning() << "ViewMenu : carte introuvable dans la fenêtre";
    }
    return mapWidget;
}


void ViewMenu::zoomIn()
{
    changeZoom(+1);
}


void ViewMenu::zoomOut()
{
    changeZoom(-1);
}


// zoomChange vaut +1 (zoomer) ou -1 (dézoomer) : un niveau, comme le champ Zoom de la barre du bas
void ViewMenu::changeZoom(int zoomChange)
{
    MapWidget* mapWidget = findMapWidget();
    if (mapWidget == nullptr) {
        return;
    }

    mapWidget->setZoomLevel(mapWidget->zoomLevel() + zoomChange);
}


// Le menu « Vue » fait la même chose qu'un clic sur le bouton 3D
void ViewMenu::switchTo3DView()
{
    if (m_button3D != nullptr) {
        m_button3D->click();
    } else {
        apply3DView();
    }
}


// Le menu « Vue » fait la même chose qu'un clic sur le bouton 2D
void ViewMenu::switchTo2DView()
{
    if (m_button2D != nullptr) {
        m_button2D->click();
    } else {
        apply2DView();
    }
}


// Mode 3D : on active le champ Inclinaison de la barre du bas et on incline la carte
void ViewMenu::apply3DView()
{
    m_action3D->setChecked(true);

    BottomBar* bottomBar = m_mainWindow->findChild<BottomBar*>();
    if (bottomBar != nullptr) {
        bottomBar->set3DMode(true);
    }

    MapWidget* mapWidget = findMapWidget();
    if (mapWidget != nullptr) {
        const double maxTilt = MapWidget::MaxTilt;   // on ne dépasse pas l'inclinaison maximale
        mapWidget->setTilt(qMin(TILT_3D_DEGREES, maxTilt));
        mapWidget->set3DMode(true);    // extrusion des GeoJSON avec Z
    }
}


// Mode 2D : la barre du bas grise l'inclinaison et remet la carte à plat toute seule
void ViewMenu::apply2DView()
{
    m_action3D->setChecked(false);

    BottomBar* bottomBar = m_mainWindow->findChild<BottomBar*>();
    if (bottomBar != nullptr) {
        bottomBar->set3DMode(false);
    }

    MapWidget* mapWidget = findMapWidget();
    if (mapWidget != nullptr) {
        mapWidget->set3DMode(false);   // GeoJSON avec Z : retour à plat
    }
}
