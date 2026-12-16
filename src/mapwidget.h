#pragma once

#include <QGeoCoordinate>
#include <QMatrix4x4>
#include <QMouseEvent>
#include <QOpenGLFunctions_3_3_Core>
#include <QOpenGLShaderProgram>
#include <QOpenGLWidget>
#include <QPoint>
#include <QPointF>
#include <QString>
#include <QVector3D>
#include <QWheelEvent>

#include <array>
#include <memory>
#include <string>
#include <vector>
#include <map>
#include <QRectF>

#include "geoback/layer_manager.h"

#include <proj.h>

#include "rasteroverlay.h"




class OGRCoordinateTransformation;

// Rayon lancé dans la scène 3D (sélection au clic), exprimé par rapport au centre de la vue
struct Ray {
    QVector3D origin;
    QVector3D dir;      // normalisé
};

// Carte OpenGL 3D : affiche TOUTES les couches vectorielles du gestionnaire geoback (partagé avec
// MainWindow), avec leurs altitudes. La carte ne possède pas les données : elle garde seulement
// les buffers GPU.
class MapSelection;
class RasterLayers;   // dessin des rasters (rasterlayers.h)
class OsmBaseMap;     // fond de carte OpenStreetMap (osmbasemap.h)
class QLabel;
struct LayerStyle;

class MapWidget : public QOpenGLWidget, protected QOpenGLFunctions_3_3_Core {
    Q_OBJECT

public:
    explicit MapWidget(QWidget* parent = nullptr);
    ~MapWidget() override;

    // Gestionnaire de données partagé (il appartient à MainWindow)
    void setBackend(geoback::LayerManager* backend) { m_backend = backend; }

    // À appeler quand le backend émet Added / Removed.
    // addLayer renvoie false (couche non affichée, raison dans error) si le SCR de la couche
    // n'est pas accepté (EPSG:2154, 3857, 4326) ou si la reprojection est impossible.
    bool addLayer(geoback::LayerId id, QString* error = nullptr);
    void removeLayer(geoback::LayerId id);
    void setLayerVisible(geoback::LayerId id, bool visible);
    void setIdentifyMode(bool enabled);

    // Entité sélectionnée par un clic
    geoback::LayerId selectedLayerId() const { return selectedLayer; }
    int selectedFeatureId() const { return selectedId; }

    // Ordre du panneau : la première couche est au-dessus des autres
    void setLayerOrder(const std::vector<geoback::LayerId>& idsTopToBottom);
    void zoomToLayer(geoback::LayerId id);
    void setLayerStyle(geoback::LayerId id, const LayerStyle& style);
    // Style choisi par l'utilisateur pour la couche ; false si elle a le style par défaut
    bool layerStyle(geoback::LayerId id, LayerStyle* style) const;
    void resetLayerStyle(geoback::LayerId id);   // retour au style par défaut (contour noir 1 px)
    void refresh();

    // SCR de la vue (« EPSG:2154 » par défaut) : toutes les couches sont reprojetées dedans.
    // Changer de SCR garde le même centre et la même échelle à l'écran.
    QString viewCrs() const { return m_viewCrs; }
    // false (vue inchangée, raison dans error) si une couche ne peut pas être reprojetée
    bool setViewCrs(const QString& epsg, QString* error = nullptr);

    // Coordonnées dans le SCR de la vue (mètres, ou x = lon / y = lat en EPSG:4326)
    bool screenToMap(const QPointF& pixel, double& x, double& y) const;
    void setCenterMap(double x, double y);

    // --- Vue (utilisée par la barre inférieure) ---
    // Les coordonnées géographiques sont en WGS 84 (lat/lon) ; la carte, elle, travaille dans
    // le système de la première couche chargée (ex. Lambert 93) : conversion via GDAL/OGR.
    static constexpr double MinZoomLevel = 0.0;
    static constexpr double MaxZoomLevel = 24.0;
    static constexpr double MinTilt = 0.0;
    static constexpr double MaxTilt = 60.0;

    double bearing() const { return m_bearing; }      // rotation, degrés [0, 360[
    double tilt() const { return m_tilt; }            // inclinaison, degrés [0, 60]
    double zoomLevel() const;                         // niveau de zoom « type web » (0 = monde)
    QGeoCoordinate center() const;

    void setBearing(double degrees);
    void setTilt(double degrees);
    void setZoomLevel(double level);
    void setCenter(const QGeoCoordinate& c);

    // Pixel du widget -> lat/lon. Invalide si le pixel vise au-dessus de l'horizon (inclinaison).
    QGeoCoordinate toCoordinate(const QPointF& pixel) const;

    //la sélection
    void setSelectionMode(bool on);
    bool selectionMode() const;
    void clearSelection();
    void selectWithinRadius(double radiusMetres);
    // Lignes de la table sélectionnées
    std::map<geoback::LayerId, std::vector<int>> selectedRows() const;
    void invertSelection();

    //Raster
    void setRasterImage(const RasterImage& r);
    void clearRaster();
    void setRasterVisible(bool v);

    // Vue 3D : les couches GeoJSON dont les polygones ont un Z ou une colonne « hauteur »
    // sont extrudées (cf. prep::extruder). En 2D, elles restent à plat.
    void set3DMode(bool on);

    // Hauteur d'une couche GeoJSON, choisie à l'import (panneau 2.5D).
    // Sans choix (ex. projet rechargé), Z ou colonne « hauteur » / « height » sont détectés.
    struct Extrusion {
        enum Mode { None, Z, Field } mode = None;
        QString field;                     // mode Field : nom du champ qui donne la hauteur
    };
    void setExtrusion(geoback::LayerId id, const Extrusion& extrusion);   // avant addLayer
    bool extrusion(geoback::LayerId id, Extrusion* extrusion) const;      // false : pas de choix fait
    bool is3DMode() const { return m_mode3D; }

    // Partie visible de la carte : emprise [minX, minY, maxX, maxY] dans le SCR de la vue et taille
    // de la carte en pixels physiques. En vue inclinée, bornée à 3 fois la taille de la vue.
    bool visibleExtent(double out[4], QSize* pixels = nullptr) const;

    // Remplace l'image d'une couche raster affichée (flux rechargé). `data` doit rester valide
    // jusqu'au prochain remplacement ou à la suppression de la couche.
    bool replaceRasterData(geoback::LayerId id, const geoback::RasterData& data);

    // Fond de carte OpenStreetMap, sous toutes les couches (affiché par défaut)
    void setBaseMapVisible(bool visible);
    bool baseMapVisible() const;


protected:
    void initializeGL() override;
    void paintGL() override;
    void resizeGL(int w, int h) override;

    void mousePressEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void wheelEvent(QWheelEvent* e) override;

private:
    // Buffers GPU d'un maillage (points, lignes ou polygones d'une couche)
    struct GpuMesh {
        GLuint  vao = 0, vboPos = 0, vboId = 0, vboSel = 0, ebo = 0;
        GLsizei indexCount = 0;
        GLenum  mode = GL_TRIANGLES;
    };

    //Raster image
    RasterOverlay m_rasterOverlay;
    bool m_rasterVisible = true;
    QRectF m_rasterExtent;
    bool m_hasRaster = false;

    struct GpuLayer {
        geoback::LayerId id = geoback::InvalidLayerId;
        const geoback::VectorData* data = nullptr;
        bool  visible  = true;
        bool  uploaded = false;
        float color[3] = {0.3f, 0.3f, 0.8f};
        GpuMesh points, lines, polygons;
    };

    GpuLayer* find(geoback::LayerId id);
    void upload(GpuLayer& layer);
    void uploadMesh(GpuMesh& gpu, const geoback::Mesh& mesh, GLenum mode);
    void freeLayer(GpuLayer& layer);
    void freeMesh(GpuMesh& gpu);
    void drawMesh(const GpuMesh& gpu);
    void freeLayerOutline(geoback::LayerId id);
    void drawLayerStyled(const GpuLayer& layer);

    bool reproj_crs(int id, const char* fromCRS, const char* toCRS);
    // Données d'origine du backend reprojetées dans le SCR toCrs (dans out)
    bool projectLayerData(geoback::LayerId id, const QString& toCrs,
                          geoback::VectorData& out, QString* error) const;
    // Cadre la vue sur un rectangle (coordonnées de la vue), en gardant les proportions
    void fitView(double minX, double minY, double maxX, double maxY, double margin);
    // Emprise de toutes les couches affichées (coordonnées de la vue) ; false s'il n'y en a pas
    bool layersExtent(double& minX, double& minY, double& maxX, double& maxY) const;
    // Envoie au GPU les éléments sélectionnés (MapSelection) pour la surbrillance
    void refreshSelectionBuffer(const GpuLayer& layer, const GpuMesh& gpu, const geoback::Mesh& mesh);

    // Rasters : définis dans mapwidget_raster.cpp. Chacune renvoie true si la couche est un raster
    // (déjà traitée) : la fonction vecteur correspondante s'arrête alors.
    bool addRasterLayer(geoback::LayerId id);
    bool removeRasterLayer(geoback::LayerId id);
    bool setRasterVisible(geoback::LayerId id, bool visible);
    bool zoomToRasterLayer(geoback::LayerId id);
    // Pixel -> coordonnées de la carte (sur le sol, z = 0) ; false si le rayon ne touche pas le plan
    bool screenToWorld(double mx, double my, double& wx, double& wy) const;
    // Pixel -> rayon 3D, relatif au centre de la vue (pour retrouver l'entité cliquée)
    Ray screenToRay(double mx, double my) const;
    QMatrix4x4 viewMatrix() const;      // coordonnées relatives au centre -> NDC
    void viewUpdated();                 // redessine et émet viewChanged()
    void setMapCrs(const std::string& wkt);
    bool mapToGeo(double x, double y, double& lat, double& lon) const;
    bool geoToMap(double lat, double lon, double& x, double& y) const;
    // Entité touchée par le rayon (la plus proche de la caméra) ; -1 si aucune
    int  polygonAt(const GpuLayer& layer, const Ray& ray) const;
    // tolerance : en unités de la carte (quelques pixels)
    int  featureAt(const GpuLayer& layer, const Ray& ray, double tolerance) const;
    // Entité interrogée (mode « Interroger une entité ») : remplissage rouge pâle + contour pointillé
    void setIdentified(geoback::LayerId layer, int featureId);
    void clearIdentified();
    void buildIdentifiedOutline();      // contour 3D de l'entité interrogée (CPU), envoyé au GPU dans paintGL
    void drawIdentifiedOutline();

    // Vue : centre et taille en coordonnées réelles (double : le Lambert 93 dépasse la précision d'un float)
    struct ViewState { double cx = 0, cy = 0, w = 1, h = 1; };
    ViewState view;
    double m_bearing = 0.0;
    double m_tilt = 0.0;
    // Altitude (en mètres) du sol de la carte : les Z affichés sont comptés à partir d'elle,
    // sinon la caméra coupe les bâtiments. Fixée par la première couche vectorielle chargée.
    double m_zRef = 0.0;

    // Conversion système de la carte <-> WGS 84 (nulles : la carte est déjà en lon/lat)
    struct CtDeleter { void operator()(OGRCoordinateTransformation* ct) const; };
    std::unique_ptr<OGRCoordinateTransformation, CtDeleter> m_toWgs84, m_fromWgs84;
    double m_metersPerUnit = 111319.49079327357;   // degré à l'équateur, par défaut

    // Sélection : la couche et l'objet cliqués
    geoback::LayerId selectedLayer = geoback::InvalidLayerId;
    int              selectedId = -1;
    bool m_identifyMode = false;

    // Entité interrogée et son contour (segments GL_LINES, coordonnées relatives à l'origine de la couche)
    geoback::LayerId   m_identifiedLayer = geoback::InvalidLayerId;
    int                m_identifiedId = -1;
    std::vector<float> m_outlineVertices;     // 3 floats (x, y, z) par sommet
    bool               m_outlineDirty = false;
    GpuMesh            m_outline;

    // Clic vs drag
    QPointF pressPos;
    static constexpr double CLICK_THRESHOLD = 5.0;
    QPointF lastPos;

    // Sélection par localisation : toute la logique est dans MapSelection (mapselection.cpp)
    MapSelection* m_selection = nullptr;

    // Rasters : toute la logique est dans RasterLayers (rasterlayers.cpp)
    std::unique_ptr<RasterLayers> m_rasters;

    // Fond de carte OSM (osmbasemap.cpp) et sa mention de source, en bas à droite
    OsmBaseMap* m_baseMap = nullptr;
    QLabel* m_osmCredit = nullptr;
    void drawBaseMap(const QMatrix4x4& mvp);
    // Points du sol visibles (grille de l'écran), bornés à 3 fois la taille de la vue
    std::vector<std::array<double, 2>> visibleFootprint() const;
    void placeOsmCredit();

    // OpenGL
    QOpenGLShaderProgram prog;
    GLint uOffset = -1, uMvp = -1, uSelectedId = -1, uIdentifiedId = -1, uColor = -1;
    GLint uShade = -1;                  // 1 = ombrage des faces (polygones), 0 = couleur unie
    QOpenGLShaderProgram outlineProg;   // contour pointillé de l'entité interrogée
    GLint uOlOffset = -1, uOlMvp = -1, uOlViewport = -1, uOlColor = -1;

    geoback::LayerManager* m_backend = nullptr;
    std::vector<GpuLayer>  m_layers;   // du dessous vers le dessus (la dernière est dessinée en dernier)
    std::map<int, geoback::VectorData> m_projected;
    // Couches GeoJSON avec Z ou colonne « hauteur » : version extrudée (utilisée en vue 3D à la place de m_projected)
    std::map<int, geoback::VectorData> m_extruded;
    bool m_mode3D = false;
    // Choix de l'utilisateur à l'import, et colonne de hauteur retenue (-1 : Z des sommets)
    std::map<int, Extrusion> m_extrusionChoice;
    std::map<int, int>       m_extrusionColumn;
    // Vrai si la couche GeoJSON est à extruder ; *column : colonne de hauteur (-1 : Z des sommets)
    bool isExtrudable(geoback::LayerId id, const geoback::VectorData& d, int* column) const;
    // Données à afficher selon le mode (extrudées en 3D si elles existent)
    const geoback::VectorData* displayedData(geoback::LayerId id) const;
    // Ordre de dessin de TOUTES les couches (vecteurs et rasters), du dessous vers le dessus.
    // C'est l'ordre du panneau : un raster placé au-dessus d'un vecteur le recouvre, et inversement.
    std::vector<geoback::LayerId> m_drawOrder;
    void drawOrderPutOnTop(geoback::LayerId id);
    void drawOrderRemove(geoback::LayerId id);
    QString m_viewCrs;   // SCR de la vue (EPSG:2154 par défaut, cf. crs.h)

private slots:
    void onSelectionChanged();

signals:
    void mouseCoordinateChanged(double lat, double lon);
    void selectionChanged(int count); // nombre d'éléments selectionnés
    void viewChanged();     // centre, zoom, rotation, inclinaison ou taille modifiés
    void viewCrsChanged(const QString& epsg);
    // Position de la souris dans le SCR de la vue (cf. screenToMap)
    void mouseMapPositionChanged(double x, double y);
    void featureIdentified(geoback::LayerId layerId, int rowIndex);
};

