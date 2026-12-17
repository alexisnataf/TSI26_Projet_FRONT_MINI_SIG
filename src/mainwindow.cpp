#include "mainwindow.h"
#include "crs.h"
#include "ui_mainwindow.h"
#include "mapwidget.h"
#include <QUrl>
#include <iostream>
#include <map>
#include <set>
#include "layerpanel.h"
#include "projectsave.h"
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
#include <QShortcut>
#include "iconbar.h"
#include "attribute_table_panel.h"
#include "geojsonextrusiondialog.h"
#include "fluximportdialog.h"
#include "fluxrefresher.h"
#include <QQuickItem>
#include "zoomtolayer.h"
#include "symbologypanel.h"
#include "button_backward.h"
#include "BoxLayerInfo.h"
#include "rasterimport.h"
#include "BoxIntersectionShapefileGML.h"
#include "osmbasemap.h"
 
#include "layerstyle.h"
#include "rasterimage.h"
#include <QAction>
#include <QComboBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QToolButton>
#include <QCheckBox>
#include <QMenu>
#include <QMessageBox>
#include <QInputDialog>
#include <QTimer>
#include <QButtonGroup>
#include <QMenuBar>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QApplication>
#include <cmath>
#include <QFileInfo>
#include <QFormLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QDebug>
#include <algorithm>
 
MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    ui->mapwidget->setBackend(&m_backend);   // la carte lit les couches du gestionnaire geoback
    ui->mapwidget->setMinimumSize(500, 500);
    m_attrPanel = new AttributeTablePanel(ui->mapwidget);   // monte depuis le bas de la carte
    m_fluxRefresher = new FluxRefresher(ui->mapwidget, this);
    connect(m_fluxRefresher, &FluxRefresher::refreshFailed, this, [this](const QString& message) {
        statusBar()->showMessage(message, 8000);
    });
    // Deuxième barre supérieure (icônes), juste sous la barre de menus,
    // sur la même ligne que les boutons 2D / 3D (qui restent à droite)
    auto *iconBar = new IconBar(this);
    ui->horizontalLayout_2->insertWidget(0, iconBar, 1);
 
    // Sélection par localisation : le nombre d'éléments sélectionnés s'affiche dans la barre d'état
    connect(ui->mapwidget, &MapWidget::selectionChanged, this, [this](int count) {
        statusBar()->showMessage(tr("%1 élément(s) sélectionné(s) — clic droit sur la carte pour exporter").arg(count));
    });
    setupLayerPanel();
    connect(iconBar, &IconBar::attributeTableRequested, this, [this] {
        openAttributeTable(m_layerPanel->selectedLayerId());
    });
    setupToolBox();
    setupSaveProject();
    setupLoadProject();
    setupBottomBar();
 
    // Icône "Importer une couche" (add_layer.svg) -> explorateur de fichiers, tous formats acceptés
    for (QToolButton *b : iconBar->findChildren<QToolButton*>()) {
        if (b->toolTip() == "Importer une couche") {
            QObject::disconnect(b, &QToolButton::clicked, nullptr, nullptr);  // enlève "non implémenté"
            connect(b, &QToolButton::clicked, this, &MainWindow::browseAndImportLayers);
        }
        if (b->toolTip() == "Enregistrer le projet") {
            QObject::disconnect(b, &QToolButton::clicked, nullptr, nullptr);  // enlève "non implémenté"
            connect(b, &QToolButton::clicked, this, [this] {
                m_savePanel->show();
                m_savePanel->raise();
                m_savePanel->activateWindow();
            });
        }
        if (b->toolTip() == "Interroger une entité") {
            QObject::disconnect(b, &QToolButton::clicked, nullptr, nullptr);
            b->setCheckable(true);
            connect(b, &QToolButton::toggled, ui->mapwidget, &MapWidget::setIdentifyMode);
        }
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
        if (b->toolTip() == "Table d'attributs des entités sélectionnées") {
            QObject::disconnect(b, &QToolButton::clicked, nullptr, nullptr);  // enlève "non implémenté"
            connect(b, &QToolButton::clicked, this, &MainWindow::openSelectedAttributeTable);
        }
    }
    connect(ui->mapwidget, &MapWidget::featureIdentified,
            this, &MainWindow::showFeatureAttributes);
 
    // Outils de la carte : un seul actif à la fois. « Navigation » (hand.svg) est le mode
    // par défaut : on fait glisser la carte à la souris. Activer « Interroger une entité »
    // désactive la navigation, et cliquer sur la main y revient.
    QToolButton *navBtn = nullptr, *identifyBtn = nullptr, *selectBtn = nullptr;
    QToolButton *invertBtn = nullptr;
    for (QToolButton *b : iconBar->findChildren<QToolButton*>()) {
        if (b->toolTip() == "Navigation") navBtn = b;
        else if (b->toolTip() == "Interroger une entité") identifyBtn = b;
        else if (b->toolTip() == "Sélection") selectBtn = b;
        else if (b->toolTip() == "Inverser la sélection") invertBtn = b;
    }
    // Icône "Sélection" : active le rectangle de sélection par localisation sur la carte
    if (selectBtn) {
        QObject::disconnect(selectBtn, &QToolButton::clicked, nullptr, nullptr);  // enlève "non implémenté"
        selectBtn->setCheckable(true);
        connect(selectBtn, &QToolButton::toggled, ui->mapwidget, &MapWidget::setSelectionMode);
    }

    // Invert the selection
    if (invertBtn) {
        QObject::disconnect(invertBtn, &QToolButton::clicked, nullptr, nullptr);
        connect(invertBtn, &QToolButton::clicked, ui->mapwidget, &MapWidget::invertSelection);
    }

    if (navBtn) {
        QObject::disconnect(navBtn, &QToolButton::clicked, nullptr, nullptr);  // enlève "non implémenté"
        navBtn->setCheckable(true);
        auto *mapTools = new QButtonGroup(this);
        mapTools->setExclusive(true);
        mapTools->addButton(navBtn);
        if (identifyBtn) mapTools->addButton(identifyBtn);
        if (selectBtn) mapTools->addButton(selectBtn);
        navBtn->setChecked(true);
    }
 
    // Icônes "Retour en arrière" (return.svg) / "Retour en avant" (restore.svg) :
    // historique des vues de la carte (classe BottomReturn, button_backward.cpp/.h)
    QToolButton *backBtn = nullptr, *forwardBtn = nullptr;
    for (QToolButton *b : iconBar->findChildren<QToolButton*>()) {
        if (b->toolTip() == "Retour en arrière") backBtn = b;
        else if (b->toolTip() == "Retour en avant") forwardBtn = b;
    }
    m_viewHistory = new BottomReturn(ui->mapwidget, backBtn, forwardBtn, this);
 
    // Icône Actualiser et touche F5 pour recharge la carte
    for (QToolButton *b : iconBar->findChildren<QToolButton*>()) {
        if (b->toolTip() == "Actualiser") {
            QObject::disconnect(b, &QToolButton::clicked, nullptr, nullptr);
            connect(b, &QToolButton::clicked, this, &MainWindow::onRefreshRequested);
        }
    }
    connect(new QShortcut(QKeySequence(Qt::Key_F5), this), &QShortcut::activated,
            this, &MainWindow::onRefreshRequested);
 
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
    setupIntersectionShapefileGML();
    setupMenuBar();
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
    // Position de la souris dans le SCR du projet (mètres, ou lat / lon en EPSG:4326)
    connect(ui->mapwidget, &MapWidget::mouseMapPositionChanged,
            m_bottomBar, &BottomBar::onMouseMapPosition);
}
 
void MainWindow::setupSaveProject(){
    m_savePanel = new SaveProjectPanel(this);
    m_savePanel->hide();

    // Sauvegarde du fichier
    connect(m_savePanel, &SaveProjectPanel::layerFileSelected,
            this, &MainWindow::saveProject);

    qDebug()<<"Projet sauvegardé";
}

void MainWindow::setupLoadProject(){
    m_loadPanel = new LoadProjectPanel(this);
    m_loadPanel->hide();

    // Sauvegarde du fichier
    connect(m_loadPanel, &LoadProjectPanel::layerFileSelected,
            this, &MainWindow::loadProject);

    qDebug()<<"Projet chargé";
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
    m_symbologyPanel = new SymbologyPanel(m_layerPanel, ui->mapwidget, this);
    connect(m_symbologyPanel, &SymbologyPanel::styleApply, ui->mapwidget, &MapWidget::setLayerStyle);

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
    connect(m_layerPanel, &LayerPanel::layerInfoRequested,
            this, &MainWindow::showLayerInfo);

    // Fond de carte OSM : affiché par défaut, tout en bas du panneau (case = afficher / masquer)
    m_layerPanel->addBaseLayer(kOsmLayerId, QStringLiteral("Fond OpenStreetMap"),
                               ui->mapwidget->baseMapVisible());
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
}
 
void MainWindow::setupToolBox()
{
    QGroupBox* gb = ui->groupBox_2;
 
    // 1) Le contenu (les deux listes déroulantes) est regroupé dans un widget "corps" qu'on pourra masquer
    m_toolBoxBody = new QWidget;
    m_toolBoxBody->setObjectName("toolBoxBody");   // repéré par les feuilles de style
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
    if (id == kOsmLayerId) {                 // fond de carte : pas une couche du backend
        ui->mapwidget->setBaseMapVisible(visible);
        return;
    }
    m_manager.setVisible(id.toStdString(), visible);
    ui->mapwidget->setLayerVisible(static_cast<geoback::LayerId>(id.toUInt()), visible);
    try {
        const geoback::LayerId lid = static_cast<geoback::LayerId>(id.toUInt());
        if (m_fluxRefresher->has(lid)) {                 // flux : rechargé s'il réapparaît
            m_fluxRefresher->setLayerVisible(lid, visible);
        }
    } catch (const std::exception&) {}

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
    if (id == kOsmLayerId) {                 // fond de carte : seulement afficher / masquer
        QMenu menu(this);
        const bool visible = ui->mapwidget->baseMapVisible();
        QAction* toggle = menu.addAction(visible ? "Masquer le fond de carte" : "Afficher le fond de carte");
        if (menu.exec(globalPos) == toggle) m_layerPanel->setCheck(!visible, m_layerPanel->indexOf(id));
        return;
    }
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
    QAction* actRename     = menu.addAction("Renommer la couche…");
    QAction* actAttrTable  = menu.addAction("Ouvrir la table attributaire");
    QAction* actProjection = menu.addAction("Changer la projection");
    QAction* actSelectAttr = menu.addAction("Sélectionner par attribut");
    menu.addSeparator();
    QAction* actExport     = menu.addAction("Exporter la couche…");
    menu.addSeparator();
    QAction* actRemove     = menu.addAction("Supprimer la couche");
 
    QAction* chosen = menu.exec(globalPos);
    if (!chosen) return;
 
    if (chosen == actAttrTable) {
        openAttributeTable(id);
    }
    else if (chosen == actExport) {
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
    else if (chosen == actRename) {
        bool ok = false;
        const QString newName = QInputDialog::getText(this, "Renommer la couche", "Nouveau nom :",
                                                      QLineEdit::Normal, layerName, &ok).trimmed();
        if (ok && !newName.isEmpty()) {
            m_manager.renameLayer(id.toStdString(), newName.toStdString());
            m_layerPanel->renameLayer(id, newName);
        }
    }

    else if (chosen == actSymbology) {
        emit m_layerPanel->symbologyChosen(id, layerName); //
    }
    /////!!!attention cela ne marche pas encore c'est pour la suite
    else if (chosen == actAttrTable)  notAvailable("Ouvrir la table attributaire");
 
    /////!!!attention cela ne marche pas encore c'est pour la suite
    // else if (chosen == actSymbology)  notAvailable("Symbologie");
    // else if (chosen == actZoom)       notAvailable("Zoomer sur la couche");
    // else if (chosen == actAttrTable)  notAvailable("Ouvrir la table attributaire");
    else if (chosen == actProjection) notAvailable("Changer la projection");
    else if (chosen == actSelectAttr) notAvailable("Sélectionner par attribut");
}
 
void MainWindow::openAttributeTable(const QString& id)
{
    bool valid = false;
    const geoback::LayerId layerId = id.toUInt(&valid);
    if (!valid) {
        QMessageBox::information(this, tr("Table attributaire"),
                                 tr("Sélectionnez une seule couche dans le panneau Couches."));
        return;
    }
 
    try {
        const geoback::LayerInfo layer = m_backend.getLayerInfo(layerId);
        if (layer.kind != geoback::LayerKind::Vector) {
            QMessageBox::information(this, tr("Table attributaire"),
                                     tr("Cette action est réservée aux couches vectorielles."));
            return;
        }
        m_attrPanel->showTable(id, QString::fromStdString(layer.name),
                               m_backend.getVectorData(layerId).table);
    } catch (const geoback::Error& e) {
        QMessageBox::warning(this, tr("Table attributaire"), QString::fromUtf8(e.what()));
    }
}

// Shows the basic information of a layer when the user double-clicks it in the layer panel
void MainWindow::showLayerInfo(const QString& id)
{
    bool valid = false;
    const geoback::LayerId layerId = id.toUInt(&valid);
    if (!valid) return;

    try {
        const geoback::LayerInfo info = m_backend.getLayerInfo(layerId);

        QString text = tr("Nom : %1\n").arg(QString::fromStdString(info.name));

        if (info.kind == geoback::LayerKind::Raster) {
            text += tr("Type : raster\n");
        } else {
            QString geometry;
            switch (info.geometryType) {
            case geoback::GeometryType::Point: geometry = tr("points"); break;
            case geoback::GeometryType::Line: geometry = tr("lignes"); break;
            case geoback::GeometryType::Polygon: geometry = tr("polygones"); break;
            case geoback::GeometryType::Mixed: geometry = tr("mixte"); break;
            default: geometry = tr("aucune"); break;
            }

            QStringList fields;
            for (const std::string& field : m_backend.getVectorData(layerId).table.fields)
                fields << QString::fromStdString(field);

            text += tr("Géométrie : %1\nNombre d'entités : %2\nChamps : %3\n")
                        .arg(geometry, QString::number(info.featureCount), fields.join(", "));
        }

        QString crs = QString::fromStdString(info.crsWkt).section('"', 1, 1);
        if (crs.isEmpty()) crs = tr("inconnu");

        text += tr("SCR : %1\nSource : %2").arg(crs, QString::fromStdString(info.source.location));

        QMessageBox::information(this, tr("Informations sur la couche"), text);
    } catch (const geoback::Error& e) {
        QMessageBox::warning(this, tr("Informations sur la couche"), QString::fromUtf8(e.what()));
    }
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

void MainWindow::openSelectedAttributeTable()
{
    try {
        // lignes du rectangle de sélection + entité cliquée pour que les deux s'affichent dans la table d'entités
        std::map<geoback::LayerId, std::set<int>> merged;
        for (const auto& [id, rows] : ui->mapwidget->selectedRows())
            merged[id].insert(rows.begin(), rows.end());

        const geoback::LayerId clickedLayer = ui->mapwidget->selectedLayerId();
        const int clickedRow = ui->mapwidget->selectedFeatureId();
        if (clickedLayer != geoback::InvalidLayerId && clickedRow >= 0)
            merged[clickedLayer].insert(clickedRow);

        if (merged.empty()) {
            QMessageBox::information(this, tr("Table attributaire"),
                tr("Aucune entité sélectionnée. Cliquez sur une entité ou utilisez l'outil de sélection."));
            return;
        }

        bool opened = false;
        for (const auto& [layerId, rows] : merged) {
            const geoback::LayerInfo layer = m_backend.getLayerInfo(layerId);
            const geoback::AttributeTable& full = m_backend.getVectorData(layerId).table;

            geoback::AttributeTable selection;
            selection.fields = full.fields;
            for (int row : rows)
                if (row >= 0 && static_cast<std::size_t>(row) < full.rows.size())
                    selection.rows.push_back(full.rows[static_cast<std::size_t>(row)]);
            if (selection.rows.empty()) continue;

            m_attrPanel->showTable(QString::number(layerId) + QStringLiteral("/sel"),
                                   QString::fromStdString(layer.name)
                                       + tr(" (sélection : %1)").arg(selection.rows.size()),
                                   selection);
            opened = true;
        }
        if (!opened)
            QMessageBox::information(this, tr("Table attributaire"),
                                     tr("Aucun attribut disponible pour la sélection."));
    } catch (const geoback::Error& e) {
        QMessageBox::warning(this, tr("Table attributaire"), QString::fromUtf8(e.what()));
    }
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

    // Import du fichier de sortie
    connect(rastaspect, &BRAspect::layerFileSelected,
            this, &MainWindow::importLayerFile);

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
 
    // Import du fichier de sortie
    connect(vectIntersected, &BVIntersection::layerFileSelected,
            this, &MainWindow::importLayerFile);
            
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
 
    // Import du fichier de sortie
    connect(vectUTM, &BVUniqueToMultiple::layerFileSelected,
            this, &MainWindow::importLayerFile);
            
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
 
    // Import du fichier de sortie
    connect(vectCentroides, &BVCentroides::layerFileSelected,
            this, &MainWindow::importLayerFile);
            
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
 
    // Import du fichier de sortie
    connect(vectZoneTampon, &BVZoneTampon::layerFileSelected,
            this, &MainWindow::importLayerFile);
            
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
    connect(vectSelectionRayon, &BVSelectionRayon::selectionRequested, this, [this](double radius) {
        try {
            ui->mapwidget->selectWithinRadius(radius);
            vectSelectionRayon->hide();
        } catch (const geoback::Error& e) {
            QMessageBox::warning(vectSelectionRayon, tr("Sélection dans un rayon"),
                                 QString::fromUtf8(e.what()));
        }
    });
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
 
    // Import du fichier de sortie
    connect(vectPPRect, &BVPlusPetitRect::layerFileSelected,
            this, &MainWindow::importLayerFile);
 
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
    qDebug() << "importLayerFile appelé:" << path << "flag=" << raster;
    if (raster) {
        QString error;
        if (!rasterimport::check(path, &error)) {       // évite le plantage du backend sur un .tif illisible
            QMessageBox::warning(this, "Import impossible", error);
            return;
        }
    }
    // GeoJSON : on demande s'il porte une information 2.5D (Z ou champ de hauteur)
    m_pendingExtrusion.reset();
    const QString ext = QFileInfo(path).suffix().toLower();
    if (!raster && (ext == QLatin1String("geojson") || ext == QLatin1String("json"))) {
        MapWidget::Extrusion extrusion;
        switch (geojsonextrusion::ask(this, path, &extrusion)) {
        case geojsonextrusion::Result::Cancelled:     return;      // import abandonné
        case geojsonextrusion::Result::Chosen:        m_pendingExtrusion = extrusion; break;
        case geojsonextrusion::Result::NotApplicable: break;
        }
    }
    try {
        const std::string p = path.toStdString();
        m_backend.importLayer(raster ? geoback::SourceDescriptor::GeoTiffFile(p)
                                     : geoback::SourceDescriptor::file(p));   // -> onBackendLayerAdded
    } catch (const geoback::Error& e) {
        QMessageBox::warning(this, "Import impossible", QString::fromStdString(e.what()));
    }
    m_pendingExtrusion.reset();
}

void MainWindow::saveProject(const QString& path)
{
    qDebug() << "saveProject appelé:" << path <<"\n";
    const std::string p=path.toStdString();
    std::vector<Layer> layers = m_manager.getLayers();
    std::vector<std::string> ids;
    std::vector<bool> visible;
    for (Layer layer : layers){
        ids.push_back(layer.id);
        visible.push_back(layer.visible);
    }
    //Inversion des vecteurs pour que les choses soient dans le bon ordre à l'import
    std::reverse(ids.begin(),ids.end()); 
    std::reverse(visible.begin(),visible.end());
    m_backend.save(p,ids,visible);
    
}

void MainWindow::loadProject(const QString& path)
{
    qDebug() << "loadProject appelé:" << path <<"\n";
    
    const std::string p=path.toStdString();

    std::vector<bool> visibles;
    visibles = m_backend.load(p);
    std::reverse(visibles.begin(),visibles.end());
    std::vector<Layer> layers;
    Layer layer;
    layers = m_manager.getLayers();
    for (int i=0;i<int(layers.size());i++){
        layer = layers[i];
        onLayerVisibilityChanged(QString::fromStdString(layer.id), visibles[i]);
        m_layerPanel->setCheck(visibles[i],i);
    }
    
}
 
// Bouton Actualiser ou F5 (recharge les couches de la carte depuis le backend)
void MainWindow::onRefreshRequested()
{
    ui->mapwidget->refresh();
    if (expw && expw->isVisible()) expw->refreshLayers();
}
 
// Appelé par le backend (dans le thread de l'interface) quand une couche est prête.
// Ne doit surtout pas lancer d'exception : elle remonterait dans le backend.
void MainWindow::onBackendLayerAdded(geoback::LayerId id)
{
    try {
        const geoback::LayerInfo info = m_backend.getLayerInfo(id);
        const std::string sid = std::to_string(id);        // identifiant côté interface = celui du backend

        // Couche vecteur : SCR accepté (EPSG:2154, 3857, 4326) et reprojetée dans le SCR du projet,
        // sinon elle est refusée. Les rasters sont ajoutés à la carte plus bas.
        if (info.kind == geoback::LayerKind::Vector) {
            QString error;
            const bool known = !crs::identifySupportedCrs(info.crsWkt).isEmpty();
            if (m_pendingExtrusion) ui->mapwidget->setExtrusion(id, *m_pendingExtrusion);
            if (!known || !ui->mapwidget->addLayer(id, &error)) {
                const QString name = QString::fromStdString(info.name);
                QMessageBox::warning(this, known ? "Couche non affichable" : "SCR non reconnu",
                    known ? QString("La couche « %1 » ne peut pas être reprojetée en %2 :\n%3")
                                .arg(name, ui->mapwidget->viewCrs(), error)
                          : QString("Le SCR de la couche « %1 » n'est pas reconnu.\n"
                                    "SCR acceptés : %2.\nLa couche n'est pas ajoutée au projet.")
                                .arg(name, crs::supportedCrs().join(", ")));
                // On est encore dans l'appel du backend qui signale l'ajout : suppression différée
                QTimer::singleShot(0, this, [this, id] {
                    try { m_backend.removeLayer(id); } catch (const std::exception&) {}
                });
                return;
            }
        }

 
        m_manager.addLayer({sid, info.name, true});         // état d'affichage (visible, ordre)
        m_manager.moveLayer(sid, 0);                        // la nouvelle couche passe au-dessus des autres
        m_layerPanel->addLayer(QString::fromStdString(sid),
                               QString::fromStdString(info.name), true, /*onTop=*/true);

 
        if (info.kind == geoback::LayerKind::Vector)
            ui->mapwidget->addLayer(id);                    // les rasters sont ajoutés plus bas

        const bool rasterFlux = info.source.type == geoback::SourceType::Wms ||
                                info.source.type == geoback::SourceType::Wmts;
        if (rasterFlux) {
            // Flux WMS / WMTS : couche raster de la carte (ordre, visibilité), rechargée quand la vue change
            ui->mapwidget->addLayer(id);
            m_fluxRefresher->addLayer(id, info.source.type == geoback::SourceType::Wmts,
                                      info.source.location, info.source.layerName);
        } else if (info.kind == geoback::LayerKind::Raster) {
            ui->mapwidget->addLayer(id);                    // raster : une entrée par couche (RasterLayers)
        }

        // Flux : nom lisible du GetCapabilities ; copie : <nom>_duplicate
        if (!m_pendingLayerName.isEmpty()) {
            m_manager.renameLayer(sid, m_pendingLayerName.toStdString());
            m_layerPanel->renameLayer(QString::fromStdString(sid), m_pendingLayerName);
        }
 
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
    m_attrPanel->closeLayerTables(QString::fromStdString(sid));   // "12" et "12/sel"
    ui->mapwidget->removeLayer(id);
    m_fluxRefresher->removeLayer(id);        // après la carte, qui référence encore son image
    if (expw && expw->isVisible()) expw->refreshLayers();
}
 
 
// ---------------------------------------------------------------------------
// Première barre supérieure (cf. documentation/Interaction de l'interface.md)
// ---------------------------------------------------------------------------
 
 
void MainWindow::setupMenuBar()
{
    QMenuBar* bar = menuBar();
 
    // --- Projet ---
    QMenu* projet = bar->addMenu("Projet");
    auto* projectMenu = new ProjectMenu(this, projet);
    connect(projectMenu, &ProjectMenu::saveFile,
            this, [this] {showTool(m_savePanel);});
    connect(projectMenu, &ProjectMenu::loadFile,
            this, [this] {showTool(m_loadPanel);});    
 
    // --- Vue --- (zoom, zoom sur la couche, 3D : gérés par ViewMenu)
    QMenu* vue = bar->addMenu("Vue");
    auto* viewMenu = new ViewMenu(this, vue);
    connect(viewMenu, &ViewMenu::zoomToLayerRequested, this, [this] {
        const QString id = requireCurrentLayer();
        if (!id.isEmpty()) emit m_layerPanel->zoomToLayerRequested(id);
    });
    // --- Couche ---
    QMenu* couche = bar->addMenu("Couche");
    QMenu* import = couche->addMenu("Importer une couche");
    import->addAction("Vecteur…", this, [this] { browseAndImportLayer(layerformats::Kind::Vector); });
    import->addAction("3D (GML, CityGML)…", this, [this] { browseAndImportLayer(layerformats::Kind::City3D); });
    import->addAction("Raster…",  this, [this] { browseAndImportLayer(layerformats::Kind::Raster); });
    import->addAction("Flux…",    this, &MainWindow::showFluxDialog);
    couche->addAction("Exporter une couche…", this, [this] {
        const QString id = requireCurrentLayer();
        if (!id.isEmpty()) expw->openForLayer(static_cast<geoback::LayerId>(id.toUInt()));
    });
    couche->addAction("Dupliquer une couche", this, [this] {
        const QString id = requireCurrentLayer();
        if (!id.isEmpty()) duplicateLayer(id);
    });
    couche->addSeparator();
    // Même panneau de symbologie que « Symbologie » dans le clic droit sur une couche
    couche->addAction("Gestion de style…", this, [this] {
        const QString id = requireCurrentLayer();
        if (!id.isEmpty()) emit m_layerPanel->symbologyChosen(id, layerDisplayName(id));
    });
    // Copie du style au moment du clic : le collage marche même si la couche source a changé
    couche->addAction("Copier le style", this, [this] {
        const QString id = requireCurrentLayer();
        if (id.isEmpty()) return;
        LayerStyle style;
        if (ui->mapwidget->layerStyle(static_cast<geoback::LayerId>(id.toUInt()), &style))
            m_styleClipboard = style;
        else
            m_styleClipboard.reset();                // style par défaut
        m_hasStyleClipboard = true;
        m_pasteStyleAction->setEnabled(true);
        statusBar()->showMessage(QString("Style de « %1 » copié").arg(layerDisplayName(id)), 5000);
    });
    // Sans style dans le presse-papier, « Coller le style » est grisé
    m_pasteStyleAction = couche->addAction("Coller le style", this, [this] {
        if (!m_hasStyleClipboard) return;
        const QString id = requireCurrentLayer();
        if (id.isEmpty()) return;
        const geoback::LayerId target = static_cast<geoback::LayerId>(id.toUInt());
        if (m_styleClipboard) ui->mapwidget->setLayerStyle(target, *m_styleClipboard);
        else ui->mapwidget->resetLayerStyle(target);
        statusBar()->showMessage(QString("Style collé sur « %1 »").arg(layerDisplayName(id)), 5000);
    });
    m_pasteStyleAction->setEnabled(false);
    couche->addSeparator();
    couche->addAction("Ouvrir la table d'attributs", this, [this] {
        const QString id = requireCurrentLayer();
        if (!id.isEmpty())
            openAttributeTable(id);
    });
 
    // --- Vecteur ---
    QMenu* vecteur = bar->addMenu("Vecteur");
    vecteur->addAction("Intersecter…",                 this, [this] { showTool(vectIntersected); });
    vecteur->addAction("Zone tampon…",                 this, [this] { showTool(vectZoneTampon); });
    vecteur->addAction("Centroïdes…",                  this, [this] { showTool(vectCentroides); });
    vecteur->addAction("De morceaux multiples à morceaux uniques…",
                                                       this, [this] { showTool(vectUTM); });
    vecteur->addAction("Extraction de l'emprise…",     this, [this] { showTool(vectPPRect); });
    vecteur->addSeparator();
    vecteur->addAction("Sélection par attributs…",     this, [this] { showTool(vectSelectionAttributs); });
    vecteur->addAction("Sélection par localisation…",  this, [this] { notAvailable("Sélection par localisation"); });
    vecteur->addAction("Sélection dans un rayon…",     this, [this] { showTool(vectSelectionRayon); });
    vecteur->addSeparator();
    vecteur->addAction("Rasterisation…",               this, [this] { showTool(vectRasteurisation); });
 
    // --- Raster ---
    QMenu* raster = bar->addMenu("Raster");
    raster->addAction("Calculatrice…",                 this, [this] { showTool(rastcalc); });
    raster->addSeparator();
    raster->addAction("Hillshade…",                    this, [this] { showTool(rastHillshade); });
    raster->addAction("Pente…",                        this, [this] { showTool(rastslope); });
    raster->addAction("Aspect…",                       this, [this] { showTool(rastaspect); });
    raster->addAction("Rugosité…",                     this, [this] { showTool(rastrugosite); });
    raster->addAction("Lignes de niveau…",             this, [this] { showTool(rastLignesNiveau); });
    raster->addSeparator();
    raster->addAction("Extraction de l'emprise…",      this, [this] { notAvailable("Extraction de l'emprise"); });
    raster->addAction("Extraction selon une emprise…", this, [this] { showTool(rastExtraction); });
    raster->addAction("Vectorisation…",                this, [this] { showTool(rastVectorisation); });
 
    // --- Panneaux --- (pour rouvrir les panneaux une fois fermés)
    QMenu* panneaux = bar->addMenu("Panneaux");
    panneaux->addAction("Liste de couches", this, [this] {
        ui->groupBox->show();
        ui->groupBox->raise();
        m_layerPanel->setCollapsed(false);
    });
    panneaux->addAction("Boîte à outils", this, [this] {
        ui->groupBox_2->show();
        ui->groupBox_2->raise();
        setToolBoxCollapsed(false);
    });
}
 
void MainWindow::showTool(QWidget* w)
{
    if (!w) return;
    w->show();
    w->raise();
    w->activateWindow();
}
 
void MainWindow::notAvailable(const QString& feature)
{
    QMessageBox::information(this, feature,
                             QString("« %1 » n'est pas encore disponible.").arg(feature));
}
 
QString MainWindow::requireCurrentLayer()
{
    QString id = m_layerPanel ? m_layerPanel->currentLayerId() : QString();
    if (id == kOsmLayerId) id.clear();       // le fond de carte n'est pas une couche du projet
    if (id.isEmpty())
        QMessageBox::information(this, "Aucune couche sélectionnée",
                                 "Sélectionnez d'abord une couche dans le panneau des couches.");
    return id;
}
 
namespace {
// Dossier du dernier import : l'explorateur s'y rouvre (toutes les façons d'importer)
QString g_lastImportDir;

QStringList pickLayerFiles(QWidget* parent, const QString& title, const QString& filter)
{
    const QStringList paths = QFileDialog::getOpenFileNames(parent, title, g_lastImportDir, filter);
    if (!paths.isEmpty()) g_lastImportDir = QFileInfo(paths.front()).absolutePath();
    return paths;
}
}  // namespace

// Icône « Importer une couche » : tous les formats acceptés, le type est déduit de l'extension
void MainWindow::browseAndImportLayers()
{
    for (const QString& path : pickLayerFiles(this, "Importer une couche", layerformats::allFilter()))
        importLayerFile(path, layerformats::isRaster(path));   // -> backend -> panneau + carte
}

// Menu Couche > Importer une couche > Vecteur / 3D / Raster
void MainWindow::browseAndImportLayer(layerformats::Kind kind)
{
    const QString title = kind == layerformats::Kind::Raster ? "Importer une couche raster"
                        : kind == layerformats::Kind::City3D ? "Importer une couche 3D (GML, CityGML)"
                                                             : "Importer une couche vecteur";
    for (const QString& path : pickLayerFiles(this, title, layerformats::filter(kind)))
        importLayerFile(path, kind == layerformats::Kind::Raster);
}
 
QString MainWindow::layerDisplayName(const QString& id) const
{
    for (const Layer& l : m_manager.getLayers())
        if (l.id == id.toStdString()) return QString::fromStdString(l.name);
    try {
        return QString::fromStdString(m_backend.getLayerInfo(static_cast<geoback::LayerId>(id.toUInt())).name);
    } catch (const std::exception&) {
        return id;
    }
}

// Le backend ne sait pas copier une couche : on réimporte sa source (fichier, GeoTIFF, flux)
// sous le nom <nom>_duplicate, puis on lui redonne le style et le choix d'extrusion de l'originale.
void MainWindow::duplicateLayer(const QString& id)
{
    const geoback::LayerId source = static_cast<geoback::LayerId>(id.toUInt());
    geoback::LayerInfo info;
    try {
        info = m_backend.getLayerInfo(source);
    } catch (const geoback::Error& e) {
        QMessageBox::warning(this, "Dupliquer une couche", QString::fromStdString(e.what()));
        return;
    }

    const QString name = layerDisplayName(id);

    MapWidget::Extrusion extrusion;
    if (ui->mapwidget->extrusion(source, &extrusion)) m_pendingExtrusion = extrusion;
    m_pendingLayerName = name + "_duplicate";

    // Le backend émet Added pendant importLayer : on repère la nouvelle couche à son identifiant
    geoback::LayerId copy = geoback::InvalidLayerId;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    try {
        copy = m_backend.importLayer(info.source);   // -> onBackendLayerAdded (panneau + carte)
    } catch (const geoback::Error& e) {
        QApplication::restoreOverrideCursor();
        QMessageBox::warning(this, "Dupliquer une couche",
                             QString("Impossible de dupliquer « %1 » :\n%2").arg(name, QString::fromStdString(e.what())));
    }
    if (QApplication::overrideCursor()) QApplication::restoreOverrideCursor();
    m_pendingLayerName.clear();
    m_pendingExtrusion.reset();
    if (copy == geoback::InvalidLayerId) return;

    LayerStyle style;
    if (ui->mapwidget->layerStyle(source, &style)) ui->mapwidget->setLayerStyle(copy, style);
}

void MainWindow::showFluxDialog()
{
    FluxImportDialog dlg(this);
    if (dlg.exec() != QDialog::Accepted) return;

    // Emprise : la partie visible de la carte, en Lambert-93
    fluxfetch::Request view;
    if (!m_fluxRefresher->viewRequest(&view)) {
        QMessageBox::warning(this, "Import impossible", "La partie visible de la carte n'a pas pu être calculée.");
        return;
    }
    const double* b = view.bbox;
    // WMS / WMTS : petite image à l'import (rapide), l'image nette arrive ensuite (FluxRefresher)
    const int w = 256;
    const int h = std::max(16, static_cast<int>(std::lround(w * (b[3] - b[1]) / (b[2] - b[0]))));
    const std::string service = dlg.serviceUrl().toString().toStdString();
    const std::string capabilities = dlg.capabilitiesUrl().toString().toStdString();

    QStringList failures;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    for (const flux::Layer& layer : dlg.selectedLayers()) {
        const std::string name = layer.name.toStdString();
        geoback::SourceDescriptor src;
        switch (dlg.type()) {
        case flux::Type::Wms:  src = geoback::SourceDescriptor::wms (service, name, b[0], b[1], b[2], b[3], w, h); break;
        case flux::Type::Wmts: src = geoback::SourceDescriptor::wmts(capabilities, name, b[0], b[1], b[2], b[3], w, h); break;
        case flux::Type::Wfs:  src = geoback::SourceDescriptor::wfs (service, name, b[0], b[1], b[2], b[3]); break;
        }
        m_pendingLayerName = layer.title.isEmpty() ? layer.name : layer.title;
        try {
            m_backend.importLayer(src);   // -> onBackendLayerAdded (panneau + carte)
        } catch (const geoback::Error& e) {
            failures << QString("%1 : %2").arg(m_pendingLayerName, QString::fromStdString(e.what()));
        }
        m_pendingLayerName.clear();
    }
    QApplication::restoreOverrideCursor();

    if (!failures.isEmpty())
        QMessageBox::warning(this, "Import impossible", failures.join("\n\n"));
}

void MainWindow::setupIntersectionShapefileGML() {
    gmlIntersect = new BIntersectionShapefileGML(this);
    gmlIntersect->hide();
 
    // Import du fichier de sortie
    connect(gmlIntersect, &BIntersectionShapefileGML::layerFileSelected,
            this, &MainWindow::importLayerFile);
            
    connect(ui->comboBox_6, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this, [this](int index){
        if (ui->comboBox_6->itemText(index) == "Intersection Shapefile GML"){
            gmlIntersect->show();
            gmlIntersect->raise();
            gmlIntersect->activateWindow();
        }
        else{
            gmlIntersect->hide();
        }
    });
}
 
