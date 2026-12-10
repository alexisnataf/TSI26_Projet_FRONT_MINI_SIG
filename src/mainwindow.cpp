#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "mapwidget.h"
#include <QUrl>
#include <iostream>
#include "layerpanel.h"
#include "filesimport.h"
#include "export.h"
#include "resizegrip.h"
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
#include "BoxVecteurPlusPetitRectangle.h"
#include "BoxVecteurRasteurisation.h"
#include "projectmenu.h"
#include "bottombar.h"
#include "viewmenu.h"
#include "iconbar.h"
#include "zoomtolayer.h"
#include "BoxLayerInfo.h"

#include <QAction>
#include <QComboBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QToolButton>
#include <QCheckBox>
#include <QMenu>
#include <QMessageBox>
#include <QDebug>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    ui->mapwidget->setBackend(&m_backend);   // la carte lit les couches du gestionnaire geoback
    ui->mapwidget->setMinimumSize(500, 500);
    new ProjectMenu(this);
    new ViewMenu(this);
    // Deuxième barre supérieure (icônes), juste sous la barre de menus
    auto *iconBar = new IconBar(this);
    ui->verticalLayout_3->insertWidget(1, iconBar);
    setupLayerPanel();
    setupToolBox();
    setupImportFiles();      // crée m_importPanel : doit venir avant le connect ci-dessous
    setupBottomBar();

    // Icône "Importer une couche" (add_layer.svg) -> fenêtre d'import
    for (QToolButton *b : iconBar->findChildren<QToolButton*>()) {
        if (b->toolTip() == "Importer une couche") {
            QObject::disconnect(b, &QToolButton::clicked, nullptr, nullptr);  // enlève "non implémenté"
            connect(b, &QToolButton::clicked, this, [this] {
                m_importPanel->show();
                m_importPanel->raise();
                m_importPanel->activateWindow();
            });
        }
        if (b->toolTip() == "Interroger une entité") {
            QObject::disconnect(b, &QToolButton::clicked, nullptr, nullptr);
            b->setCheckable(true);
            connect(b, &QToolButton::toggled, ui->mapwidget, &MapWidget::setIdentifyMode);
        // Implementing the ToolBox icon
        else if (b->toolTip() == "Toolbox") {
            QObject::disconnect(b, &QToolButton::clicked, nullptr, nullptr);
            connect(b, &QToolButton::clicked, this, [this] {
                // Show and expand the toolbox panel
                ui->groupBox_2->show();
                ui->groupBox_2->raise();
                setToolBoxCollapsed(false);
            });
        }
        if (b->toolTip() == "Toolbox") {
            QObject::disconnect(b, &QToolButton::clicked, nullptr, nullptr);
            connect(b, &QToolButton::clicked, this, [this] {
                ui->groupBox_2->show();
                ui->groupBox_2->raise();
                setToolBoxCollapsed(false);
            });
        }
    }
    connect(ui->mapwidget, &MapWidget::featureIdentified,
            this, &MainWindow::showFeatureAttributes);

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
    setupVecteurPlusPetitRectangle();
    setupVecteurRasteurisation();
}

void MainWindow::setupBottomBar()
{
    m_bottomBar = new BottomBar(this);
    ui->statusbar->addPermanentWidget(m_bottomBar, 1);

    if (!ui->mapwidget) {
        std::cout<<"pas de barre";
        qWarning() << "Barre inférieure : carte introuvable"
                   << "(lancer l'application depuis la racine du dépôt)";
        return;
    }
    m_bottomBar->attachMap(ui->mapwidget);
    connect(ui->mapwidget, &MapWidget::mouseCoordinateChanged,
            m_bottomBar, &BottomBar::onMouseCoordinate);
}

void MainWindow::setupImportFiles(){
    m_importPanel = new ImportFilesPanel(this);
    m_importPanel->hide();

    // « Importer » : le fichier est ajouté au gestionnaire geoback (-> panneau + carte)
    connect(m_importPanel, &ImportFilesPanel::layerFileSelected,
            this, &MainWindow::importLayerFile);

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
    std::cout<<"Fichier importé";
}

MainWindow::~MainWindow()
{
    m_backend.setListener({});   // plus d'événements vers une fenêtre en cours de destruction
    delete ui;
}


void MainWindow::setupLayerPanel()
{
    expw = new ExportWindow(this);
    expw->setManager(&m_backend);
    expw->hide();
    connect(ui->comboBox,
            static_cast<void (QComboBox::*)(int)>(&QComboBox::activated),
            this,
            [this](int index)
            {
                if (ui->comboBox->itemText(index) == "Export données")
                {
                    // Couche sélectionnée dans le panneau (sinon la première de la liste)
                    const QString sel = m_layerPanel ? m_layerPanel->currentLayerId() : QString();
                    expw->openForLayer(sel.isEmpty() ? geoback::InvalidLayerId
                                                     : static_cast<geoback::LayerId>(sel.toUInt()));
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

    // Zoom sur la couche : LayerPanel (signal zoomToLayerRequested) -> MapWidget::zoomToLayer.
    // La BottomBar se met à jour toute seule via MapWidget::viewChanged().
    m_zoomController = new LayerZoomController(m_layerPanel, ui->mapwidget, this);

    // Le backend prévient quand une couche est ajoutée ou supprimée : c'est la seule source
    // des couches affichées dans le panneau de gauche et sur la carte
    m_backend.setListener([this](const geoback::LayerEvent& e) {
        if (e.type == geoback::LayerEventType::Added)        onBackendLayerAdded(e.id);
        else if (e.type == geoback::LayerEventType::Removed) onBackendLayerRemoved(e.id);
    });

    connect(m_layerPanel, &LayerPanel::visibilityChanged,
            this, &MainWindow::onLayerVisibilityChanged);
    connect(m_layerPanel, &LayerPanel::orderChanged,
            this, &MainWindow::onLayerOrderChanged);
    connect(m_layerPanel, &LayerPanel::layerContextMenuRequested,
            this, &MainWindow::onLayerContextMenu);
    ui->groupBox->resize(220, 400);
    //ui->verticalLayoutWidget->setGeometry(0, 30, 220, 370);

    // Poignée en bas à droite du cadre "Couches" : on la glisse pour le redimensionner à la souris
    // (double-clic sur la poignée : retour à la taille automatique)
    auto* grip = new ResizeGrip(ui->groupBox);
    grip->setMaxSizeProvider([this] {
        // largeur : on garde de la place pour la carte et la ToolBox ; hauteur : celle de la carte
        return QSize(centralWidget()->width() - ui->groupBox_2->width() - 250,
                     ui->mapwidget->height());
    });

    // Ancre le cadre en haut de sa colonne (sinon il est centré verticalement quand il est réduit)
    ui->horizontalLayout->setAlignment(ui->groupBox, Qt::AlignTop);

    // Réduire : le cadre se resserre sur la barre du haut ; agrandir : il retrouve sa taille
    connect(m_layerPanel, &LayerPanel::collapsedChanged, this, [this, grip](bool collapsed) {
        QWidget* gb = ui->groupBox;
        if (collapsed) {
            const int w = gb->width();                   // on garde la largeur actuelle
            gb->setMinimumSize(0, 0);
            gb->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
            gb->layout()->activate();
            gb->setFixedSize(w, gb->minimumSizeHint().height());   // hauteur = juste ce qu'il faut
        } else if (grip->hasUserSize()) {
            grip->applyUserSize();                       // taille choisie à la souris
        } else {
            gb->setMinimumSize(0, 0);                    // le layout reprend la main (largeur et hauteur)
            gb->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
        }
        grip->setVisible(!collapsed);                    // pas de redimensionnement si réduit
    });
    // Fermer : le cadre disparaît et la carte reprend la place
    connect(m_layerPanel, &LayerPanel::closeRequested, ui->groupBox, &QWidget::hide);

    // Rouvrir le panneau depuis le menu "Vue" > "Liste de couches"
    connect(ui->comboBox_2,
            static_cast<void (QComboBox::*)(int)>(&QComboBox::activated),
            this, [this](int index) {
                if (ui->comboBox_2->itemText(index) == "Liste de couches") {
                    ui->groupBox->show();
                    ui->groupBox->raise();
                    m_layerPanel->setCollapsed(false);
                }
            });
}

void MainWindow::setupToolBox()
{
    QGroupBox* gb = ui->groupBox_2;

    // 1) Le contenu (les deux listes déroulantes) est regroupé dans un widget "corps" qu'on pourra masquer
    m_toolBoxBody = new QWidget;
    auto* bodyLayout = new QVBoxLayout(m_toolBoxBody);
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    for (QComboBox* combo : {ui->comboBox_4, ui->comboBox_5}) {
        ui->verticalLayout_2->removeWidget(combo);
        bodyLayout->addWidget(combo);
    }
    bodyLayout->addStretch();
    ui->verticalLayout_2->removeItem(ui->verticalSpacer_2);
    delete ui->verticalSpacer_2;

    // 2) Barre du haut : réduire / fermer (comme pour le panneau des couches)
    m_toolBoxCollapseBtn = new QToolButton;
    m_toolBoxCollapseBtn->setText("–");
    m_toolBoxCollapseBtn->setToolTip("Réduire");
    auto* closeBtn = new QToolButton;
    closeBtn->setText("×");
    closeBtn->setToolTip("Fermer");

    auto* header = new QHBoxLayout;
    header->addStretch();
    header->addWidget(m_toolBoxCollapseBtn);
    header->addWidget(closeBtn);

    ui->verticalLayout_5->insertLayout(0, header);
    ui->verticalLayout_5->addWidget(m_toolBoxBody);

    // 3) Poignée en bas à GAUCHE : la ToolBox est collée au bord droit, elle s'agrandit vers la gauche
    m_toolBoxGrip = new ResizeGrip(gb, QSize(160, 110), Qt::BottomLeftCorner);
    m_toolBoxGrip->setMaxSizeProvider([this] {
        // on garde de la place pour la carte et pour le cadre des couches
        return QSize(centralWidget()->width() - ui->groupBox->width() - 250,
                     ui->mapwidget->height());
    });
    // Une fois redimensionnée (ou remise en automatique), on l'ancre en haut de sa colonne
    connect(m_toolBoxGrip, &ResizeGrip::targetResized, this, [this] {
        ui->horizontalLayout->setAlignment(ui->groupBox_2,
                                           m_toolBoxGrip->hasUserSize() ? Qt::AlignTop : Qt::Alignment());
    });

    connect(m_toolBoxCollapseBtn, &QToolButton::clicked, this,
            [this] { setToolBoxCollapsed(!m_toolBoxCollapsed); });
    connect(closeBtn, &QToolButton::clicked, gb, &QWidget::hide);

    // Rouvrir depuis le menu "Vue" > "Boite à outils"
    connect(ui->comboBox_2,
            static_cast<void (QComboBox::*)(int)>(&QComboBox::activated),
            this, [this, gb](int index) {
                if (ui->comboBox_2->itemText(index) == "Boite à outils") {
                    gb->show();
                    gb->raise();
                    setToolBoxCollapsed(false);
                }
            });
}

void MainWindow::setToolBoxCollapsed(bool collapsed)
{
    if (m_toolBoxCollapsed == collapsed) return;
    m_toolBoxCollapsed = collapsed;
    m_toolBoxCollapseBtn->setText(collapsed ? "+" : "–");
    m_toolBoxCollapseBtn->setToolTip(collapsed ? "Agrandir" : "Réduire");
    m_toolBoxBody->setVisible(!collapsed);

    QWidget* gb = ui->groupBox_2;
    if (collapsed) {
        const int w = gb->width();                       // on garde la largeur actuelle
        gb->setMinimumSize(0, 0);
        gb->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
        gb->layout()->activate();
        gb->setFixedSize(w, gb->minimumSizeHint().height());   // hauteur = juste la barre du haut
        ui->horizontalLayout->setAlignment(gb, Qt::AlignTop);  // reste en haut de sa colonne
    } else if (m_toolBoxGrip->hasUserSize()) {
        m_toolBoxGrip->applyUserSize();                  // taille choisie à la souris
    } else {
        gb->setMinimumSize(0, 0);                        // le layout reprend la main
        gb->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
        ui->horizontalLayout->setAlignment(gb, Qt::Alignment());   // la ToolBox reprend toute la hauteur
    }
    m_toolBoxGrip->setVisible(!collapsed);               // pas de redimensionnement si réduit
}

void MainWindow::onLayerVisibilityChanged(const QString& id, bool visible)
{
    m_manager.setVisible(id.toStdString(), visible);
    ui->mapwidget->setLayerVisible(static_cast<geoback::LayerId>(id.toUInt()), visible);
    qDebug() << "couche" << id << (visible ? "affichée" : "masquée");
    //ui->graphicsView->viewport()->update();
}

void MainWindow::onLayerOrderChanged(const QStringList& idsTopToBottom)
{
    for (int i = 0; i < idsTopToBottom.size(); ++i)
        m_manager.moveLayer(idsTopToBottom[i].toStdString(), static_cast<size_t>(i));
    std::vector<geoback::LayerId> ids;
    for (const QString& s : idsTopToBottom) ids.push_back(static_cast<geoback::LayerId>(s.toUInt()));
    ui->mapwidget->setLayerOrder(ids);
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
                                 QString("« %1 » n'est pas encore disponible pour la couche « %2 ».")
                                     .arg(feature, layerName));
    };

    QMenu menu(this);
    QAction* actSymbology  = menu.addAction("Symbologie");
    QAction* actZoom       = menu.addAction("Zoomer sur la couche");
    QAction* actAttrTable  = menu.addAction("Ouvrir la table attributaire");
    QAction* actProjection = menu.addAction("Changer la projection");
    QAction* actSelectAttr = menu.addAction("Sélectionner par attribut");
    menu.addSeparator();
    QAction* actExport     = menu.addAction("Exporter la couche…");
    menu.addSeparator();
    QAction* actRemove     = menu.addAction("Supprimer la couche");

    QAction* chosen = menu.exec(globalPos);
    if (!chosen) return;

    if (chosen == actExport) {
        expw->openForLayer(static_cast<geoback::LayerId>(id.toUInt()));   // couche cliquée
    }
    else if (chosen == actRemove) {
        const auto answer = QMessageBox::question(this, "Supprimer la couche",
                                                  QString("Supprimer la couche « %1 » du projet ?").arg(layerName));
        if (answer == QMessageBox::Yes) {
            try {
                m_backend.removeLayer(static_cast<geoback::LayerId>(id.toUInt()));
            } catch (const geoback::Error& e) {
                QMessageBox::warning(this, "Suppression impossible", QString::fromStdString(e.what()));
            }
        }
    }
    else if (chosen == actZoom) {
        emit m_layerPanel->zoomToLayerRequested(id);    // -> LayerZoomController -> MapWidget
    }

    /////!!!attention cela ne marche pas encore c'est pour la suite
    else if (chosen == actSymbology)  notAvailable("Symbologie");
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

void MainWindow::setupVecteurPlusPetitRectangle() {
    vectPPRect = new BVPlusPetitRect(this);
    vectPPRect->hide();
    connect(ui->comboBox_5, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this, [this](int index){
        if (ui->comboBox_5->itemText(index) == "Plus Petit Rectangle"){
            vectPPRect->show();
            vectPPRect->raise();
            vectPPRect->activateWindow();
        }
        else{
            vectPPRect->hide();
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


// ------------------------------------------------------------------------------------------
// Lien entre le backend (geoback) et l'interface
// ------------------------------------------------------------------------------------------

// Importe un fichier dans le gestionnaire geoback. Le backend émet ensuite « Added »
// (voir onBackendLayerAdded). L'import est bloquant : quelques secondes sur un gros fichier.
void MainWindow::importLayerFile(const QString& path, bool raster)
{
    try {
        const std::string p = path.toStdString();
        m_backend.importLayer(raster ? geoback::SourceDescriptor::GeoTiffFile(p)
                                     : geoback::SourceDescriptor::file(p));
    } catch (const geoback::Error& e) {
        QMessageBox::warning(this, "Import impossible", QString::fromStdString(e.what()));
    }
}

// Appelé par le backend (dans le thread de l'interface) quand une couche est prête.
// Ne doit surtout pas lancer d'exception : elle remonterait dans le backend.
void MainWindow::onBackendLayerAdded(geoback::LayerId id)
{
    try {
        const geoback::LayerInfo info = m_backend.getLayerInfo(id);
        const std::string sid = std::to_string(id);        // identifiant côté interface = celui du backend

        m_manager.addLayer({sid, info.name, true});         // état d'affichage (visible, ordre)
        m_manager.moveLayer(sid, 0);                        // la nouvelle couche passe au-dessus des autres
        m_layerPanel->addLayer(QString::fromStdString(sid),
                               QString::fromStdString(info.name), true, /*onTop=*/true);

        if (info.kind == geoback::LayerKind::Vector)
            ui->mapwidget->addLayer(id);                    // les rasters sont listés mais pas encore dessinés

        if (expw && expw->isVisible()) expw->refreshLayers();   // fenêtre d'export à jour
    } catch (const std::exception& e) {
        qWarning() << "Ajout de couche impossible :" << e.what();
    }
}

void MainWindow::showFeatureAttributes(geoback::LayerId layerId, int rowIndex)
{
    try {
        const geoback::LayerInfo info = m_backend.getLayerInfo(layerId);
        const geoback::VectorData& data = m_backend.getVectorData(layerId);
        if (rowIndex < 0 || static_cast<std::size_t>(rowIndex) >= data.table.rows.size()) {
            qWarning() << "Entité ignorée : index d'attributs invalide" << rowIndex;
            return;
        }

        auto* dialog = new BoxLayerInfo(
            QString::fromStdString(info.name), data.table, static_cast<std::size_t>(rowIndex), this);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->show();
        dialog->raise();
        dialog->activateWindow();
    } catch (const std::exception& e) {
        QMessageBox::warning(this, tr("Interrogation impossible"), QString::fromUtf8(e.what()));
    }
}

// La couche est déjà supprimée du backend : on la retire du panneau et de la carte.
void MainWindow::onBackendLayerRemoved(geoback::LayerId id)
{
    const std::string sid = std::to_string(id);
    m_manager.removeLayer(sid);
    m_layerPanel->removeLayer(QString::fromStdString(sid));
    ui->mapwidget->removeLayer(id);
    if (expw && expw->isVisible()) expw->refreshLayers();
}

}