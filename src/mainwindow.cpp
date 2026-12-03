#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "layerpanel.h"
#include "filesimport.h"

#include <QCheckBox>
#include <QDebug>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    setupLayerPanel();
    setupImportFiles();
}

void MainWindow::setupImportFiles(){
    m_importPanel = new ImportFilesPanel(this);
    m_importPanel->resize(300, 180);
    m_importPanel->hide();

    connect(ui->comboBox, &QComboBox::activated, this, [this](int index){
    if (ui->comboBox->itemText(index) == "Import données"){
        m_importPanel->show();
        m_importPanel->raise();
        m_importPanel->activateWindow();
    }
    else{
        m_importPanel->hide();
        }
    });
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::setupLayerPanel()
{
    // 1. On retire du groupe "Layers" les cases "Couche 1/2/3" posées en dur dans le .ui
    for (QCheckBox *box : {ui->checkBox, ui->checkBox_2, ui->checkBox_3}) {
        ui->verticalLayout->removeWidget(box);
        box->deleteLater();
    }
    ui->verticalLayout->removeItem(ui->verticalSpacer);   // le panneau doit occuper la place
    delete ui->verticalSpacer;

    // 2. On met notre panneau à leur place, dans le même layout
    m_layerPanel = new LayerPanel;
    ui->verticalLayout->addWidget(m_layerPanel);

    // 3. Couches de test, à remplacer par les vraies couches du projet
    m_layerPanel->addLayer(1, "Couche 1");
    m_layerPanel->addLayer(2, "Couche 2");
    m_layerPanel->addLayer(3, "Couche 3");

    // 4. Le panneau prévient la fenêtre quand l'utilisateur agit
    connect(m_layerPanel, &LayerPanel::visibilityChanged,
            this, &MainWindow::onLayerVisibilityChanged);
    connect(m_layerPanel, &LayerPanel::orderChanged,
            this, &MainWindow::onLayerOrderChanged);
}

void MainWindow::onLayerVisibilityChanged(int id, bool visible)
{
    qDebug() << "couche" << id << (visible ? "affichée" : "masquée");
    // TODO : mettre à jour la couche (backend) puis redessiner la vue
    ui->graphicsView->viewport()->update();
}

void MainWindow::onLayerOrderChanged(const QVector<int>& idsTopToBottom)
{
    qDebug() << "nouvel ordre (haut -> bas) :" << idsTopToBottom;
    // TODO : transmettre l'ordre au backend puis redessiner la vue
    ui->graphicsView->viewport()->update();
}
