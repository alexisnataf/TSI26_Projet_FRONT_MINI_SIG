#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "layerstyle.h"
#include "mapwidget.h"
#include <optional>
#include "layerformats.h"
#include "export.h"
#include <QMainWindow>
#include <QPoint>
#include <QString>
#include <QStringList>
#include "layer_manager.h"
#include "geoback/layer_manager.h"
#include "projectsave.h"
#include "projectload.h"
class LayerZoomController;
class BottomReturn;
class LayerPanel;
class AttributeTablePanel;
class FluxRefresher;
class SymbologyPanel;
class ResizeGrip;
class QToolButton;
class QAction;
class SaveProjectPanel;
class LoadProjectPanel;
class BRCalculator;
class BRSlope;
class BRAspect;
class BRRugosite;
class BRHillshade;
class BRExtraction;
class BRVectorisation;
class BRLignesNiveau;
class BottomBar;
class BVIntersection;
class BVUniqueToMultiple;
class BVCentroides;
class BVZoneTampon;
class BVSelectionRayon;
class BVSelectionAttributs;
class BVPlusPetitRect;
class BVRasteurisation;
class BoxLayerInfo;
class BIntersectionShapefileGML;

namespace Ui {
class MainWindow;
}

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void onLayerVisibilityChanged(const QString& id, bool visible);
    void onLayerOrderChanged(const QStringList& idsTopToBottom);
    void onLayerContextMenu(const QString& id, const QPoint& globalPos);
    void onRefreshRequested();

private:
    void setupLayerPanel();
    void setupToolBox();
    void setToolBoxCollapsed(bool collapsed);
    void importLayerFile(const QString& path, bool raster);
    void setupSaveProject();
    void setupLoadProject();
    void saveProject(const QString& path);
    void loadProject(const QString& path);
    void openAttributeTable(const QString& id);
    void showLayerInfo(const QString& id);
    void openSelectedAttributeTable();  
    void onBackendLayerAdded(geoback::LayerId id);
    void onBackendLayerRemoved(geoback::LayerId id);
    void showFeatureAttributes(geoback::LayerId layerId, int rowIndex);
    void setupRasterCalculator();
    void setupRasterSlope();
    void setupRasterAspect();
    void setupRasterRugosite();
    void setupRasterHillshade();
    void setupRasterExtraction();
    void setupRasterVectorisation();
    void setupRasterLignesNiveau();
    void setupBottomBar();
    void setupVecteurIntersection();
    void setupVecteurUniqueToMultiple();
    void setupVecteurCentroides();
    void setupVecteurZoneTampon();
    void setupVecteurSelectionRayon();
    void setupVecteurSelectionAttributs();
    void setupVecteurPlusPetitRectangle();
    void setupVecteurRasteurisation();
    void setupIntersectionShapefileGML();
    

    // Première barre supérieure : Projet, Vue, Couche, Vecteur, Raster, Traitement 3D
    void setupMenuBar();
    void showTool(QWidget* w);
    void notAvailable(const QString& feature);
    void duplicateLayer(const QString& id);
    QString layerDisplayName(const QString& id) const;   // nom du panneau (éventuellement renommé)         // réimporte la source de la couche : <nom>_duplicate
    QString requireCurrentLayer();                  // id de la couche sélectionnée, ou message + vide
    void browseAndImportLayers();                        // tous les formats acceptés
    void browseAndImportLayer(layerformats::Kind kind);  // une catégorie (menu Couche)
    void showFluxDialog();

    Ui::MainWindow *ui;
    LayerPanel *m_layerPanel = nullptr;
    AttributeTablePanel *m_attrPanel = nullptr;
    FluxRefresher *m_fluxRefresher = nullptr;     // rechargement des flux WMS / WMTS quand la vue change
    QString m_pendingLayerName;                   // nom à donner à la couche en cours d'import (flux, copie)
    // Hauteur choisie dans le panneau 2.5D pour le GeoJSON en cours d'import (cf. importLayerFile)
    std::optional<MapWidget::Extrusion> m_pendingExtrusion;   // tables attributaires, superposées en bas de la carte
    QWidget *m_toolBoxBody = nullptr;            // contenu de la ToolBox (masqué quand on réduit)
    QToolButton *m_toolBoxCollapseBtn = nullptr;
    ResizeGrip *m_toolBoxGrip = nullptr;
    bool m_toolBoxCollapsed = false;
    SymbologyPanel *m_symbologyPanel = nullptr;
    SaveProjectPanel *m_savePanel = nullptr;
    LoadProjectPanel *m_loadPanel = nullptr;
    BRCalculator *rastcalc = nullptr;
    BRSlope *rastslope = nullptr;
    BRAspect *rastaspect = nullptr;
    BRRugosite *rastrugosite = nullptr;
    BRHillshade *rastHillshade = nullptr;
    BRExtraction *rastExtraction = nullptr;
    BRVectorisation *rastVectorisation = nullptr;
    BRLignesNiveau *rastLignesNiveau = nullptr;
    BottomBar *m_bottomBar = nullptr;
    BVIntersection *vectIntersected = nullptr;
    BVUniqueToMultiple *vectUTM = nullptr;
    BVCentroides *vectCentroides = nullptr;
    BVZoneTampon *vectZoneTampon = nullptr;
    BVSelectionRayon *vectSelectionRayon = nullptr;
    BVSelectionAttributs *vectSelectionAttributs = nullptr;
    BVPlusPetitRect *vectPPRect = nullptr;
    BVRasteurisation *vectRasteurisation = nullptr;
    BIntersectionShapefileGML *gmlIntersect = nullptr;
    // Données des couches (import, géométries, tables) : gestionnaire du backend geoback
    geoback::LayerManager m_backend;
    // État d'affichage côté interface (visibilité, ordre), même identifiants que le backend
    //SelectLocalisationWindow *m_selectLoc = nullptr;
    LayerManager m_manager;
    ExportWindow *expw = nullptr;
    LayerZoomController *m_zoomController = nullptr;
    BottomReturn *m_viewHistory = nullptr;
    // Style copié (« Copier le style ») : vide = style par défaut ; m_hasStyleClipboard faux = rien de copié
    std::optional<LayerStyle> m_styleClipboard;
    bool m_hasStyleClipboard = false;
    QAction *m_pasteStyleAction = nullptr;
};

#endif
