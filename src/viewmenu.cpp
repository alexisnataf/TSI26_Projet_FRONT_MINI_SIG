#include "viewmenu.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QDebug>
#include <QKeySequence>
#include <QMainWindow>
#include <QMessageBox>
#include <QOpenGLWidget>
#include <QPushButton>
#include <QShortcut>
#include <QVBoxLayout>
#include <QWheelEvent>

static const QString TEXT_VIEW_3D = "Passer en vue 3D";
static const QString TEXT_VIEW_2D = "Passer en vue 2D";

// Angle de molette qui correspond à un niveau de zoom
static const int WHEEL_ANGLE_FOR_ONE_ZOOM_LEVEL = 462;


ViewMenu::ViewMenu(QMainWindow* mainWindow) : QObject(mainWindow)
{
    m_mainWindow = mainWindow;

    m_viewCombo = mainWindow->findChild<QComboBox*>("comboBox_2");

    // Quand l'utilisateur choisit une ligne, on appelle onViewComboChosen
    if (m_viewCombo != nullptr) {
        connect(m_viewCombo, SIGNAL(activated(int)),
                this, SLOT(onViewComboChosen(int)));
    }

    // Raccourcis clavier : Ctrl+Maj++ pour zoomer, Ctrl+Maj+- pour dézoomer
    QShortcut* shortcutZoomIn = new QShortcut(QKeySequence("Ctrl+Shift++"), mainWindow);
    connect(shortcutZoomIn, SIGNAL(activated()), this, SLOT(zoomIn()));

    QShortcut* shortcutZoomOut = new QShortcut(QKeySequence("Ctrl+Shift+-"), mainWindow);
    connect(shortcutZoomOut, SIGNAL(activated()), this, SLOT(zoomOut()));

    // Les boutons « + » et « - » placés À L'INTÉRIEUR de la carte, en haut à gauche
    QOpenGLWidget* mapWidget = findMapWidget();
    if (mapWidget != nullptr && mapWidget->layout() == nullptr) {

        // Les boutons ont la carte comme parent : ils s'affichent par-dessus
        QPushButton* zoomInButton = new QPushButton("+", mapWidget);
        zoomInButton->setToolTip("Zoom + (Ctrl+Maj++)");
        zoomInButton->setFixedSize(32, 32);
        connect(zoomInButton, SIGNAL(clicked()), this, SLOT(zoomIn()));

        QPushButton* zoomOutButton = new QPushButton("-", mapWidget);
        zoomOutButton->setToolTip("Zoom - (Ctrl+Maj+-)");
        zoomOutButton->setFixedSize(32, 32);
        connect(zoomOutButton, SIGNAL(clicked()), this, SLOT(zoomOut()));


        QVBoxLayout* buttonsLayout = new QVBoxLayout(mapWidget);
        buttonsLayout->setContentsMargins(10, 10, 10, 10);
        buttonsLayout->setSpacing(5);
        buttonsLayout->addStretch();
        buttonsLayout->addWidget(zoomInButton, 0, Qt::AlignRight);
        buttonsLayout->addWidget(zoomOutButton, 0, Qt::AlignRight);
    }
}


void ViewMenu::onViewComboChosen(int chosenIndex)
{
    // On lit le texte de la ligne choisie
    QString chosenText = m_viewCombo->itemText(chosenIndex);

    if (chosenText == TEXT_VIEW_3D) {
        switchTo3DView();
    } else if (chosenText == TEXT_VIEW_2D) {
        switchTo2DView();
    } else {
        // Autres lignes (« Liste de couches », « Boite à outils »...) :
        // leur action est faite par MainWindow, on ne fait rien ici.
    }

    // Le combo revient sur le titre « Vue » (ligne 0)
    m_viewCombo->setCurrentIndex(0);
}


// Cherche la carte OpenGL
QOpenGLWidget* ViewMenu::findMapWidget()
{
    QOpenGLWidget* mapWidget = m_mainWindow->findChild<QOpenGLWidget*>();
    if (mapWidget == nullptr) {
        qWarning() << "ViewMenu : carte OpenGL introuvable dans la fenêtre";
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


// zoomChange vaut +1 (zoomer) ou -1 (dézoomer)
void ViewMenu::changeZoom(int zoomChange)
{
    QOpenGLWidget* mapWidget = findMapWidget();
    if (mapWidget == nullptr) {
        return;
    }

    // On simule un coup de molette au centre de la carte
    QPointF centerPosition(mapWidget->width() / 2.0, mapWidget->height() / 2.0);
    QPointF globalPosition = mapWidget->mapToGlobal(centerPosition.toPoint());
    QPoint angleDelta(0, zoomChange * WHEEL_ANGLE_FOR_ONE_ZOOM_LEVEL);

    QWheelEvent wheelEvent(centerPosition, globalPosition, QPoint(0, 0), angleDelta,
                           Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);

    QCoreApplication::sendEvent(mapWidget, &wheelEvent);
}


void ViewMenu::switchTo3DView()
{
    QMessageBox::information(m_mainWindow, "Vue 3D",
                             "La vue 3D sera disponible quand le mode 3D sera implémenté.");
}


void ViewMenu::switchTo2DView()
{
    // La carte actuelle est toujours en 2D
    QMessageBox::information(m_mainWindow, "Vue 2D",
                             "La carte est déjà en 2D.");
}
