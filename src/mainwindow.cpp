#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QUrl>
#include <QQuickWidget>
#include "layerpanel.h"
#include "filesimport.h"
#include "export.h"
#include "BoxRasterCalculator.h"
#include "BoxRasterSlope.h"
#include "BoxRasterAspect.h"
#include "BoxRasterRugosite.h"
#include <QCheckBox>
#include <QDebug>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    setupLayerPanel();
    setupImportFiles();
    setupRasterCalculator();
    setupRasterSlope();
    setupRasterAspect();
    setupRasterRugosite();
    // Charge fichier QML
    ui->quickWidgetMap->setSource(QUrl::fromLocalFile("./src/map.qml"));
    ui->quickWidgetMap->setResizeMode(QQuickWidget::SizeRootObjectToView);

}

void MainWindow::setupImportFiles(){
    m_importPanel = new ImportFilesPanel(this);
    m_importPanel->resize(300, 180);
    m_importPanel->hide();

    connect(ui->comboBox, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this, [this](int index){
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
    expw = new ExportWindow(this);
    connect(ui->comboBox,
        static_cast<void (QComboBox::*)(int)>(&QComboBox::activated),
        this,
            [this](int index)
            {
                if (ui->comboBox->itemText(index) == "Export données")
                {
                    expw->show();
                    expw->raise();
                    expw->activateWindow();
                }
            });

    for (QCheckBox *box : {ui->checkBox, ui->checkBox_2, ui->checkBox_3}) {
        ui->verticalLayout->removeWidget(box);
        box->deleteLater();
    }
    ui->verticalLayout->removeItem(ui->verticalSpacer);
    delete ui->verticalSpacer;

    m_layerPanel = new LayerPanel;
    ui->verticalLayout->addWidget(m_layerPanel);

    // Couches de test créées dans le LayerManager, puis affichées dans le panneau
    m_manager.addLayer({"1", "Couche 1", true});
    m_manager.addLayer({"2", "Couche 2", true});
    m_manager.addLayer({"3", "Couche 3", true});
    for (const Layer& l : m_manager.getLayers())
        m_layerPanel->addLayer(QString::fromStdString(l.id),
                               QString::fromStdString(l.name), l.visible);

    connect(m_layerPanel, &LayerPanel::visibilityChanged,
            this, &MainWindow::onLayerVisibilityChanged);
    connect(m_layerPanel, &LayerPanel::orderChanged,
            this, &MainWindow::onLayerOrderChanged);
    ui->groupBox->resize(220, 400);
    ui->verticalLayoutWidget->setGeometry(0, 30, 220, 370);
}

void MainWindow::onLayerVisibilityChanged(const QString& id, bool visible)
{
    m_manager.setVisible(id.toStdString(), visible);
    qDebug() << "couche" << id << (visible ? "affichée" : "masquée");
    ui->graphicsView->viewport()->update();
}

void MainWindow::onLayerOrderChanged(const QStringList& idsTopToBottom)
{
    for (int i = 0; i < idsTopToBottom.size(); ++i)
        m_manager.moveLayer(idsTopToBottom[i].toStdString(), static_cast<size_t>(i));
    qDebug() << "nouvel ordre (haut -> bas) :" << idsTopToBottom;
    ui->graphicsView->viewport()->update();
}

void MainWindow::setupRasterCalculator(){
    rastcalc = new BRCalculator(this);
    rastcalc->resize(600, 600);
    rastcalc->hide();

    connect(ui->RasterTree, &QTreeWidget::itemClicked,
            this, [this](QTreeWidgetItem *item, int column) {
        Q_UNUSED(column);

        if (item && item->text(0) == "Calculatrice") {
            rastcalc->show();
            rastcalc->raise();
            rastcalc->activateWindow();
        } else {
            rastcalc->hide();
        }
    });
}

void MainWindow::setupRasterSlope() {
    rastslope = new BRSlope(this);
    rastslope->hide();
    connect(ui->RasterTree, &QTreeWidget::itemClicked,
            this, [this](QTreeWidgetItem *item, int column) {
        Q_UNUSED(column);

        if (item && item->text(0) == "Pente") {
            rastslope->show();
            rastslope->raise();
            rastslope->activateWindow();
        } else {
            rastslope->hide();
        }
    });
}

void MainWindow::setupRasterAspect() {
    rastaspect = new BRAspect(this);
    rastaspect->hide();
    connect(ui->RasterTree, &QTreeWidget::itemClicked,
            this, [this](QTreeWidgetItem *item, int column) {
        Q_UNUSED(column);

        if (item && item->text(0) == "Aspect") {
            rastaspect->show();
            rastaspect->raise();
            rastaspect->activateWindow();
        } else {
            rastaspect->hide();
        }
    });
}

void MainWindow::setupRasterRugosite() {
    rastrugosite = new BRRugosite(this);
    rastrugosite->hide();
    connect(ui->RasterTree, &QTreeWidget::itemClicked,
            this, [this](QTreeWidgetItem *item, int column) {
        Q_UNUSED(column);

        if (item && item->text(0) == "Rugosité") {
            rastrugosite->show();
            rastrugosite->raise();
            rastrugosite->activateWindow();
        } else {
            rastrugosite->hide();
        }
    });
}