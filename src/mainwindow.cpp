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
#include "BoxRasterHillshade.h"
#include "BoxRasterExtraction.h"
#include "BoxRasterVectorisation.h"
#include "BoxRasterLignesNiveau.h"
#include "BoxVecteurIntersection.h"
#include "BoxVecteurUniqueToMultiple.h"
#include "BoxVecteurCentroides.h"
#include "BoxVecteurZoneTampon.h"
#include "BoxVecteurSelectionRayon.h"
#include "BoxVecteurSelectionAttributs.h"
#include "BoxVecteurRasteurisation.h"
#include "projectmenu.h"


#include <QAction>
#include <QCheckBox>
#include <QMenu>
#include <QMessageBox>
#include <QDebug>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    new ProjectMenu(this);
    setupLayerPanel();
    setupImportFiles();
    setupRasterCalculator();
    setupRasterSlope();
    setupRasterAspect();
    setupRasterRugosite();
    setupRasterHillshade();
    setupRasterExtraction();
    setupRasterVectorisation();
    setupRasterLignesNiveau();
    setupVecteurIntersection();
    setupVecteurUniqueToMultiple();
    setupVecteurCentroides();
    setupVecteurZoneTampon();
    setupVecteurSelectionRayon();
    setupVecteurSelectionAttributs();
    setupVecteurRasteurisation();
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
    connect(m_layerPanel, &LayerPanel::layerContextMenuRequested,
            this, &MainWindow::onLayerContextMenu);
    ui->groupBox->resize(220, 400);
    //ui->verticalLayoutWidget->setGeometry(0, 30, 220, 370);
}

void MainWindow::onLayerVisibilityChanged(const QString& id, bool visible)
{
    m_manager.setVisible(id.toStdString(), visible);
    qDebug() << "couche" << id << (visible ? "affichée" : "masquée");
    //ui->graphicsView->viewport()->update();
}

void MainWindow::onLayerOrderChanged(const QStringList& idsTopToBottom)
{
    for (int i = 0; i < idsTopToBottom.size(); ++i)
        m_manager.moveLayer(idsTopToBottom[i].toStdString(), static_cast<size_t>(i));
    qDebug() << "nouvel ordre (haut -> bas) :" << idsTopToBottom;
    //ui->graphicsView->viewport()->update();
}

void MainWindow::onLayerContextMenu(const QString& id, const QPoint& globalPos)
{
    // Nom de la couche, pour les messages
    QString layerName = id;
    for (const Layer& l : m_manager.getLayers())
        if (QString::fromStdString(l.id) == id)
            layerName = QString::fromStdString(l.name);

    auto notAvailable = [this, layerName](const QString& feature) {
        QMessageBox::information(this, feature,
            QString("pour l'instant j'ai pas codé mais revenez plus tard")
                .arg(feature, layerName));
    };

    QMenu menu(this);
    QAction* actSymbology  = menu.addAction("Symbologie");
    QAction* actZoom       = menu.addAction("Zoomer sur la couche");
    QAction* actAttrTable  = menu.addAction("Ouvrir la table attributaire");
    QAction* actProjection = menu.addAction("Changer la projection");
    QAction* actSelectAttr = menu.addAction("Sélectionner par attribut");
    menu.addSeparator();
    QAction* actExport     = menu.addAction("Exporter les entités sélectionnées");

    QAction* chosen = menu.exec(globalPos);
    if (!chosen) return;

    if (chosen == actExport) {
        expw->show();
        expw->raise();
        expw->activateWindow();
    }

    /////!!!attention cela ne marche pas encore c'est pour la suite
    else if (chosen == actSymbology)  notAvailable("Symbologie");
    else if (chosen == actZoom)       notAvailable("Zoomer sur la couche");
    else if (chosen == actAttrTable)  notAvailable("Ouvrir la table attributaire");
    else if (chosen == actProjection) notAvailable("Changer la projection");
    else if (chosen == actSelectAttr) notAvailable("Sélectionner par attribut");
}

void MainWindow::setupRasterCalculator(){
    rastcalc = new BRCalculator(this);
    rastcalc->resize(600, 600);
    rastcalc->hide();

    connect(ui->comboBox_4, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this, [this](int index){
        if (ui->comboBox_4->itemText(index) == "Calculatrice"){
            rastcalc->show();
            rastcalc->raise();
            rastcalc->activateWindow();
        }
        else{
            rastcalc->hide();
            }
        });
}

void MainWindow::setupRasterSlope() {
    rastslope = new BRSlope(this);
    rastslope->hide();
    connect(ui->comboBox_4, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this, [this](int index){
        if (ui->comboBox_4->itemText(index) == "Pente"){
            rastslope->show();
            rastslope->raise();
            rastslope->activateWindow();
        }
        else{
            rastslope->hide();
            }
        });
}

void MainWindow::setupRasterAspect() {
    rastaspect = new BRAspect(this);
    rastaspect->hide();
    connect(ui->comboBox_4, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this, [this](int index){
        if (ui->comboBox_4->itemText(index) == "Aspect"){
            rastaspect->show();
            rastaspect->raise();
            rastaspect->activateWindow();
        }
        else{
            rastaspect->hide();
            }
        });
}

void MainWindow::setupRasterRugosite() {
    rastrugosite = new BRRugosite(this);
    rastrugosite->hide();
    connect(ui->comboBox_4, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this, [this](int index){
        if (ui->comboBox_4->itemText(index) == "Rugosité"){
            rastrugosite->show();
            rastrugosite->raise();
            rastrugosite->activateWindow();
        }
        else{
            rastrugosite->hide();
            }
        });
}

void MainWindow::setupRasterHillshade() {
    rastHillshade = new BRHillshade(this);
    rastHillshade->hide();
    connect(ui->comboBox_4, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this, [this](int index){
        if (ui->comboBox_4->itemText(index) == "Hillshade"){
            rastHillshade->show();
            rastHillshade->raise();
            rastHillshade->activateWindow();
        }
        else{
            rastHillshade->hide();
            }
        });
}

void MainWindow::setupRasterExtraction() {
    rastExtraction = new BRExtraction(this);
    rastExtraction->hide();
    connect(ui->comboBox_4, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this, [this](int index){
        if (ui->comboBox_4->itemText(index) == "Extraction par emprise"){
            rastExtraction->show();
            rastExtraction->raise();
            rastExtraction->activateWindow();
        }
        else{
            rastExtraction->hide();
            }
        });
}

void MainWindow::setupRasterVectorisation() {
    rastVectorisation = new BRVectorisation(this);
    rastVectorisation->hide();
    connect(ui->comboBox_4, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this, [this](int index){
        if (ui->comboBox_4->itemText(index) == "Vectorisation"){
            rastVectorisation->show();
            rastVectorisation->raise();
            rastVectorisation->activateWindow();
        }
        else{
            rastVectorisation->hide();
            }
        });
}

void MainWindow::setupRasterLignesNiveau() {
    rastLignesNiveau = new BRLignesNiveau(this);
    rastLignesNiveau->hide();
    connect(ui->comboBox_4, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this, [this](int index){
        if (ui->comboBox_4->itemText(index) == "Lignes de niveau"){
            rastLignesNiveau->show();
            rastLignesNiveau->raise();
            rastLignesNiveau->activateWindow();
        }
        else{
            rastLignesNiveau->hide();
            }
        });
}

void MainWindow::setupVecteurIntersection() {
    vectIntersected = new BVIntersection(this);
    vectIntersected->hide();
    connect(ui->comboBox_5, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this, [this](int index){
        if (ui->comboBox_5->itemText(index) == "Intersection"){
            vectIntersected->show();
            vectIntersected->raise();
            vectIntersected->activateWindow();
        }
        else{
            vectIntersected->hide();
            }
        });
}


void MainWindow::setupVecteurUniqueToMultiple() {
    vectUTM = new BVUniqueToMultiple(this);
    vectUTM->hide();
    connect(ui->comboBox_5, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this, [this](int index){
        if (ui->comboBox_5->itemText(index) == "De morceaux multiples à morceau unique"){
            vectUTM->show();
            vectUTM->raise();
            vectUTM->activateWindow();
        }
        else{
            vectUTM->hide();
            }
        });
}

void MainWindow::setupVecteurCentroides() {
    vectCentroides = new BVCentroides(this);
    vectCentroides->hide();
    connect(ui->comboBox_5, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this, [this](int index){
        if (ui->comboBox_5->itemText(index) == "Centroides"){
            vectCentroides->show();
            vectCentroides->raise();
            vectCentroides->activateWindow();
        }
        else{
            vectCentroides->hide();
            }
        });
}

void MainWindow::setupVecteurZoneTampon() {
    vectZoneTampon = new BVZoneTampon(this);
    vectZoneTampon->hide();
    connect(ui->comboBox_5, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this, [this](int index){
        if (ui->comboBox_5->itemText(index) == "Zone Tampon"){
            vectZoneTampon->show();
            vectZoneTampon->raise();
            vectZoneTampon->activateWindow();
        }
        else{
            vectZoneTampon->hide();
            }
        });
}

void MainWindow::setupVecteurSelectionRayon() {
    vectSelectionRayon = new BVSelectionRayon(this);
    vectSelectionRayon->hide();
    connect(ui->comboBox_5, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this, [this](int index){
        if (ui->comboBox_5->itemText(index) == "Sélection dans un rayon"){
            vectSelectionRayon->show();
            vectSelectionRayon->raise();
            vectSelectionRayon->activateWindow();
        }
        else{
            vectSelectionRayon->hide();
            }
        });
}

void MainWindow::setupVecteurSelectionAttributs() {
    vectSelectionAttributs = new BVSelectionAttributs(this);
    vectSelectionAttributs->hide();
    connect(ui->comboBox_5, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this, [this](int index){
        if (ui->comboBox_5->itemText(index) == "Sélection par attribut"){
            vectSelectionAttributs->show();
            vectSelectionAttributs->raise();
            vectSelectionAttributs->activateWindow();
        }
        else{
            vectSelectionAttributs->hide();
            }
        });
}

void MainWindow::setupVecteurRasteurisation() {
    vectRasteurisation = new BVRasteurisation(this);
    vectRasteurisation->hide();
    connect(ui->comboBox_5, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this, [this](int index){
        if (ui->comboBox_5->itemText(index) == "Rasterisation"){
            vectRasteurisation->show();
            vectRasteurisation->raise();
            vectRasteurisation->activateWindow();
        }
        else{
            vectRasteurisation->hide();
            }
        });
}