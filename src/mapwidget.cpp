#include "mapwidget.h"
#include "crs.h"
#include "layer_prep.h"
#include "layerstyle.h"

#include <QDebug>
#include <QFileInfo>
#include <QOpenGLShader>
#include <QOpenGLShaderProgram>
#include <QSurfaceFormat>

#include <cstdint>
#include <filesystem>
#include <iostream>
#include <vector>
#include <proj.h>
#include <ogrsf_frmts.h>
#include <QVector4D>
#include <QtMath>

#include <ogr_spatialref.h>

#include "mapselection.h"
#include "osmbasemap.h"
#include "selectionmenu.h"
#include <QFileDialog>
#include <QInputDialog>
#include <QMenu>
#include <QMessageBox>
#include <QStandardPaths>
#include "rasterlayers.h"

#include <QLabel>
#include <algorithm>
#include <array>
#include <limits>
#include <map>
#include <tuple>
#include <cmath>

// --- Shaders ---
// Les sommets du backend sont recentrés sur l'origine de leur couche : le décalage
// (origine de la couche - centre de la vue) est calculé en double côté CPU (uOffset).
// Les Z sont exprimés par rapport au sol de la carte (m_zRef) et dans l'unité de la carte.
static const char* vs_src = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in uint aFeatureId;
layout(location = 2) in uint aSel;
uniform vec3 uOffset;
uniform mat4 uMvp;      // rotation + échelle + inclinaison (perspective), relatif au centre de la vue
flat out uint vFeatureId;
flat out uint vSel;
out vec3 vPos;
void main() {
    vFeatureId = aFeatureId;
    vSel = aSel;
    vPos = aPos + uOffset;
    gl_Position = uMvp * vec4(vPos, 1.0);
}
)";

// uShade = 1 : ombrage des faces selon leur orientation (soleil au sud-ouest), pour les polygones
static const char* fs_src = R"(
#version 330 core
flat in uint vFeatureId;
flat in uint vSel;
in vec3 vPos;
out vec4 FragColor;
uniform int uSelectedId;
uniform int uIdentifiedId;
uniform vec3 uColor;
uniform int uShade;
void main() {
    vec3 c = uColor;
    if (int(vFeatureId) == uIdentifiedId)
        c = vec3(1.0, 0.72, 0.72);     // entité interrogée : rouge pâle
    else if (vSel != 0u || int(vFeatureId) == uSelectedId)
        c = vec3(1.0, 0.85, 0.2);
    vec3 n = normalize(cross(dFdx(vPos), dFdy(vPos)));
    c *= 0.55 + 0.45 * abs(dot(n, vec3(-0.42, -0.56, 0.71)));
    FragColor = vec4(c, 1.0);
}
)";

// Contour pointillé : chaque fragment mesure sa distance (en pixels) à l'extrémité du segment
// et on supprime un tiret sur deux
static const char* outline_vs_src = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
uniform vec3 uOffset;
uniform mat4 uMvp;
uniform vec2 uViewport;     // taille de la vue en pixels
noperspective out vec2 vPixel;
flat out vec2 vStart;
void main() {
    vec4 p = uMvp * vec4(aPos + uOffset, 1.0);
    gl_Position = p;
    vec2 pixel = (p.xy / p.w * 0.5 + 0.5) * uViewport;
    vPixel = pixel;
    vStart = pixel;         // « flat » : valeur d'une seule extrémité pour tout le segment
}
)";

static const char* outline_fs_src = R"(
#version 330 core
noperspective in vec2 vPixel;
flat in vec2 vStart;
uniform vec3 uColor;
out vec4 FragColor;
void main() {
    if (mod(length(vPixel - vStart), 10.0) > 6.0) discard;   // tirets de 6 px, espaces de 4 px
    FragColor = vec4(uColor, 1.0);
}
)";

// Möller–Trumbore : intersection d'un rayon et d'un triangle
// pour gérer au niveau du z et de la vue quand on clic
static bool rayTriangle(const Ray& ray,
                        float ax, float ay, float az,
                        float bx, float by, float bz,
                        float cx, float cy, float cz,
                        float& t) {
    const QVector3D e1{bx - ax, by - ay, bz - az};
    const QVector3D e2{cx - ax, cy - ay, cz - az};
    const QVector3D p = QVector3D::crossProduct(ray.dir, e2);
    const float det = QVector3D::dotProduct(e1, p);
    // seuil relatif : un seuil absolu rejetterait tout quand la carte est en degrés (triangles de ~1e-5)
    if (std::abs(det) < 1e-7f * e1.length() * p.length()) return false;
    const float invDet = 1.0f / det;

    const QVector3D s = ray.origin - QVector3D(ax, ay, az);
    const float u = QVector3D::dotProduct(s, p) * invDet;
    if (u < 0.0f || u > 1.0f) return false;

    const QVector3D q = QVector3D::crossProduct(s, e1);
    const float v = QVector3D::dotProduct(ray.dir, q) * invDet;
    if (v < 0.0f || u + v > 1.0f) return false;

    t = QVector3D::dotProduct(e2, q) * invDet;
    return t > 0.0f;
}

// Distance entre une demi-droite (le rayon) et un segment AB, ou un point si A == B.
static float distanceRaySegment(const Ray& r, const QVector3D& A, const QVector3D& B)
{
    const QVector3D v = B - A;
    const QVector3D w0 = r.origin - A;
    const float b = QVector3D::dotProduct(r.dir, v);
    const float c = QVector3D::dotProduct(v, v);
    const float d = QVector3D::dotProduct(r.dir, w0);
    const float e = QVector3D::dotProduct(v, w0);
    const float denom = c - b * b;                       // a = 1 : le rayon est normalisé
    float t = 0.0f;                                      // paramètre sur le segment
    if (c > 0.0f && denom > 1e-6f * c) t = std::clamp((e - b * d) / denom, 0.0f, 1.0f);
    const QVector3D q = A + t * v;                       // point du segment
    const float s = std::max(0.0f, QVector3D::dotProduct(r.dir, q - r.origin));
    return (r.origin + s * r.dir - q).length();
}

// Champ de vue vertical de la caméra (visible seulement quand la carte est inclinée)
// on reprend le meme syst de caméra qu'en 2D : 
// c est la carte qui bouge, la caméra reste fixe (plus simple pour le passage 2D/3D)
static constexpr float FOV_DEG = 45.0f;
// Mètres par pixel au niveau de zoom 0 (convention des tuiles web 256 px)
static constexpr double ZOOM0_RESOLUTION = 156543.03392804097;


MapWidget::MapWidget(QWidget* parent) : QOpenGLWidget(parent)
{
    // Tampon de profondeur -> pur la 3D
    QSurfaceFormat fmt = format();
    fmt.setDepthBufferSize(24);
    setFormat(fmt);

    setMouseTracking(true); // coordonnées de la souris même sans clic
    m_viewCrs = crs::kDefaultCrs; // la vue est en Lambert-93 par défaut -> voir si on chaneg?
    setMapCrs(crs::wktFor(m_viewCrs));
    setCursor(Qt::OpenHandCursor); // mode navigation par défaut

    m_rasters = std::make_unique<RasterLayers>(this); // Raster
    m_rasters->setTargetCrs(crs::wktFor(m_viewCrs)); // Raster : même SCR que la vue

    // Fond de carte OSM, sous toutes les couches
    m_baseMap = new OsmBaseMap(this);
    m_baseMap->setTargetCrs(crs::wktFor(m_viewCrs));
    m_osmCredit = new QLabel(QStringLiteral("© les contributeurs d'OpenStreetMap"), this);
    m_osmCredit->setStyleSheet(QStringLiteral(
        "QLabel { background: rgba(255, 255, 255, 190); color: #333; padding: 1px 4px; font-size: 10px; }"));
    m_osmCredit->adjustSize();

    // Vue de départ : la France métropolitaine (en Lambert-93), pour voir le fond de carte
    // avant le premier import (la première couche importée recadre la vue)
    if (m_viewCrs == QLatin1String("EPSG:2154")) {
        view.cx = 660000.0;
        view.cy = 6600000.0;
        view.h = 1100000.0;
        view.w = view.h;
    }

    // Sélection par rectangle : voir mapselection.cpp
    m_selection = new MapSelection(this);
    m_selection->setScreenToWorld([this](double mx, double my, double& wx, double& wy) {
        return screenToWorld(mx, my, wx, wy);
    });
    m_selection->setLayerProvider([this]() {
        std::vector<MapSelection::LayerInput> layers;
        for (const GpuLayer& l : m_layers)
            layers.push_back({l.id, l.data, l.visible});
        return layers;
    });
    connect(m_selection, &MapSelection::changed, this, &MapWidget::onSelectionChanged);
    connect(m_selection, &MapSelection::selectionChanged, this, &MapWidget::selectionChanged);
}


void MapWidget::CtDeleter::operator()(OGRCoordinateTransformation* ct) const
{
    OGRCoordinateTransformation::DestroyCT(ct);
}

MapWidget::~MapWidget() {
    if (!isValid()) return; // contexte jamais créé : rien à libérer
    makeCurrent();
    m_rasters->releaseGL(); // Raster
    m_baseMap->releaseGL(); // fond OSM
    for (GpuLayer& l : m_layers) freeLayer(l);
    freeMesh(m_outline);
    doneCurrent();
}

void MapWidget::initializeGL()
{
    if (!initializeOpenGLFunctions()) {
        qWarning() << "OpenGL 3.3 core indisponible :" << context()->format();
        return;
    }
    // glGetString peut renvoyer nullptr : l'envoyer tel quel dans std::cout bloque toute sortie suivante
    const auto* version = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    qDebug() << "GL:" << (version ? version : "inconnue");
    m_rasters->initializeGL();                             // Raster
    m_baseMap->initializeGL();                             // fond OSM

    if (!prog.addShaderFromSourceCode(QOpenGLShader::Vertex, vs_src)) {
        qWarning() << "VS ERROR:" << prog.log();
        return;
    }
    if (!prog.addShaderFromSourceCode(QOpenGLShader::Fragment, fs_src)) {
        qWarning() << "FS ERROR:" << prog.log();
        return;
    }
    if (!prog.link()) {
        qWarning() << "LINK ERROR:" << prog.log();
        return;
    }

    uOffset     = prog.uniformLocation("uOffset");
    uMvp        = prog.uniformLocation("uMvp");
    uSelectedId = prog.uniformLocation("uSelectedId");
    uIdentifiedId = prog.uniformLocation("uIdentifiedId");
    uColor      = prog.uniformLocation("uColor");
    uShade      = prog.uniformLocation("uShade");

    // Programme du contour pointillé (facultatif : sans lui, seul le remplissage est mis en évidence)
    if (outlineProg.addShaderFromSourceCode(QOpenGLShader::Vertex, outline_vs_src) &&
        outlineProg.addShaderFromSourceCode(QOpenGLShader::Fragment, outline_fs_src) &&
        outlineProg.link()) {
        uOlOffset   = outlineProg.uniformLocation("uOffset");
        uOlMvp      = outlineProg.uniformLocation("uMvp");
        uOlViewport = outlineProg.uniformLocation("uViewport");
        uOlColor    = outlineProg.uniformLocation("uColor");
    } else {
        qWarning() << "Contour d'interrogation :" << outlineProg.log();
    }

    m_rasterOverlay.init();

    // Couches arrivées avant la création du contexte OpenGL (ex. couche de départ)
    for (GpuLayer& l : m_layers)
        if (!l.uploaded) upload(l);
}

// ---------------------------------------------------------------- layers

MapWidget::GpuLayer* MapWidget::find(geoback::LayerId id)
{
    for (GpuLayer& l : m_layers)
        if (l.id == id) return &l;
    return nullptr;
}

bool MapWidget::addLayer(geoback::LayerId id, QString* error){
    if (addRasterLayer(id)) return true;                   // Raster
    if (!m_backend) {
        if (error) *error = QStringLiteral("Aucun gestionnaire de couches");
        return false;
    }
    if (find(id)) return true;

    GpuLayer layer;
    layer.id = id;

    // On récupère les données et on les reprojette dans le SCR de la vue
    geoback::VectorData projected;
    if (!projectLayerData(id, m_viewCrs, projected, error)) {
        qWarning() << "Couche non affichable :" << (error ? *error : QString());
        return false;
    }

    // 3D : les Z passent en relatif au sol de la carte, dans l'unité de la carte
    // (sans cela la caméra coupe les bâtiments, et en degrés ils seraient écrasés).
    // GeoJSON extrudable (Z ou colonne « hauteur ») : les hauteurs sont comptées depuis
    // le sol (z = 0), elles ne sont pas rebasées et ne fixent pas le sol de la carte.
    int heightColumn = -1;
    const bool extrudable = isExtrudable(id, projected, &heightColumn);
    if (m_layers.empty() && !extrudable) m_zRef = prep::altitudeMin(projected);
    prep::rebaserZ(projected, extrudable ? 0.0 : m_zRef,
                   1.0 / prep::metresParUnite(crs::wktFor(m_viewCrs)));

    if (extrudable) {
        m_extrusionColumn[id] = heightColumn;
        m_extruded[id] = prep::extruder(projected, 1.0 / prep::metresParUnite(crs::wktFor(m_viewCrs)),
                                        heightColumn);
    }
    m_projected[id] = std::move(projected);
    layer.data = displayedData(id);

    // couleur
    static const float palette[][3] = {
        {0.30f, 0.30f, 0.80f}, {0.20f, 0.65f, 0.35f}, {0.85f, 0.40f, 0.20f},
        {0.60f, 0.30f, 0.70f}, {0.80f, 0.70f, 0.20f}};
    const float* c = palette[id % 5];
    std::copy(c, c + 3, layer.color);

    if (m_layers.empty()) setMapCrs(layer.data->crsWkt);   // la première couche fixe le système
    m_layers.push_back(layer); // la nouvelle couche est au-dessus des autres
    drawOrderPutOnTop(id);
    if (isValid()) {
        makeCurrent();
        m_rasterOverlay.clear();
        m_hasRaster = false;
        upload(m_layers.back());
        doneCurrent();
    }
    if (m_layers.size() == 1 && m_rasters->count() == 0) zoomToLayer(id);   // Raster : seule la toute 1re couche cadre la vue
    update();
    return true;
}

void MapWidget::removeLayer(geoback::LayerId id)
{
    if (removeRasterLayer(id)) return; // Raster

    if (!find(id) && m_hasRaster) {      // ce n'est pas un vecteur : c'est le raster
        clearRaster();
        return;
    }

    for (auto it = m_layers.begin(); it != m_layers.end(); ++it) {
        if (it->id != id) continue;
        if (isValid()) {
            makeCurrent();
            freeLayer(*it);
            doneCurrent();
        }
        m_layers.erase(it);
        m_projected.erase(id);
        m_extruded.erase(id);
        m_extrusionChoice.erase(id);
        m_extrusionColumn.erase(id);
        drawOrderRemove(id);
        m_selection->removeLayer(id);
        if (selectedLayer == id) { selectedLayer = geoback::InvalidLayerId; selectedId = -1; }
        if (m_identifiedLayer == id) clearIdentified();
        update();
        return;
    }
}

void MapWidget::setLayerVisible(geoback::LayerId id, bool visible)
{
    if (setRasterVisible(id, visible)) return;  // Raster
    if (GpuLayer* l = find(id)) {
        l->visible = visible;
        update();
    }
}

void MapWidget::setIdentifyMode(bool enabled)
{
    m_identifyMode = enabled;
    // mode clic ou main 
    setCursor(enabled || m_selection->isActive() ? Qt::CrossCursor : Qt::OpenHandCursor);
    // a la fin plus rien n'est sélectioné
    if (!enabled) clearIdentified();
}

void MapWidget::drawOrderPutOnTop(geoback::LayerId id)
{
    drawOrderRemove(id);
    m_drawOrder.push_back(id);
}

void MapWidget::drawOrderRemove(geoback::LayerId id)
{
    m_drawOrder.erase(std::remove(m_drawOrder.begin(), m_drawOrder.end(), id), m_drawOrder.end());
}

void MapWidget::setLayerOrder(const std::vector<geoback::LayerId>& idsTopToBottom)
{
    m_rasters->setOrder(idsTopToBottom); // Raster

    // Ordre haut vers bas = premier pla/ dernier plan. Une couche connue absente de la liste reste tout en bas.
    std::vector<geoback::LayerId> order;
    for (auto it = idsTopToBottom.rbegin(); it != idsTopToBottom.rend(); ++it)
        if (std::find(m_drawOrder.begin(), m_drawOrder.end(), *it) != m_drawOrder.end()
            && std::find(order.begin(), order.end(), *it) == order.end())
            order.push_back(*it);
    for (auto it = m_drawOrder.rbegin(); it != m_drawOrder.rend(); ++it)
        if (std::find(order.begin(), order.end(), *it) == order.end())
            order.insert(order.begin(), *it);
    m_drawOrder = std::move(order);
    update();
    // Le panneau va du dessus vers le dessous ; m_layers va du dessous vers le dessus
    std::vector<GpuLayer> sorted;
    for (auto it = idsTopToBottom.rbegin(); it != idsTopToBottom.rend(); ++it)
        if (GpuLayer* l = find(*it)) sorted.push_back(*l);   // les rasters (non dessinés) sont ignorés
    if (sorted.size() == m_layers.size()) {
        m_layers = std::move(sorted);
        update();
    }
}

void MapWidget::zoomToLayer(geoback::LayerId id)
{
    if (zoomToRasterLayer(id)) return; // Raster
    const GpuLayer* l = find(id);
    if (!l || !l->data) return;

    if (!l && m_hasRaster) {
        fitView(m_rasterExtent.left(), m_rasterExtent.top(),
                m_rasterExtent.right(), m_rasterExtent.bottom(), 1.05);
        return;
    }

    const double* e = l->data->extent;
    fitView(e[0], e[1], e[2], e[3], 1.05); // marge autour de la couche
}

void MapWidget::fitView(double minX, double minY, double maxX, double maxY, double margin)
{
    double w = maxX - minX;
    double h = maxY - minY;
    if (w <= 0.0) w = 1.0; // couche d'un seul point
    if (h <= 0.0) h = 1.0;
    const double aspect = (width() > 0 && height() > 0)
                              ? static_cast<double>(width()) / height() : 1.0;
    if (w / h < aspect) w = h * aspect; else h = w / aspect;

    view.cx = (minX + maxX) / 2.0;
    view.cy = (minY + maxY) / 2.0;
    view.w = w * margin;
    view.h = h * margin;
    viewUpdated();
}

bool MapWidget::layersExtent(double& minX, double& minY, double& maxX, double& maxY) const
{
    minX = minY = HUGE_VAL;
    maxX = maxY = -HUGE_VAL;
    for (const GpuLayer& l : m_layers) {
        if (!l.data) continue;
        minX = std::min(minX, l.data->extent[0]); minY = std::min(minY, l.data->extent[1]);
        maxX = std::max(maxX, l.data->extent[2]); maxY = std::max(maxY, l.data->extent[3]);
    }
    double r[4];
    if (m_rasters->totalExtent(r)) {                       // Raster
        minX = std::min(minX, r[0]); minY = std::min(minY, r[1]);
        maxX = std::max(maxX, r[2]); maxY = std::max(maxY, r[3]);
    }
    return minX <= maxX && minY <= maxY;
}

bool MapWidget::screenToMap(const QPointF& pixel, double& x, double& y) const
{
    return screenToWorld(pixel.x(), pixel.y(), x, y);
}

void MapWidget::setCenterMap(double x, double y)
{
    if (!std::isfinite(x) || !std::isfinite(y)) return;
    view.cx = x;
    view.cy = y;
    viewUpdated();
}

// ---------------------------------------------------------------- GPU

void MapWidget::upload(GpuLayer& l)
{
    if (!l.data) return;

    uploadMesh(l.polygons, l.data->polygons, GL_TRIANGLES);
    uploadMesh(l.lines,    l.data->lines,    GL_LINES);
    uploadMesh(l.points,   l.data->points,   GL_POINTS);
    l.uploaded = true;
}

void MapWidget::uploadMesh(GpuMesh& g, const geoback::Mesh& m, GLenum mode)
{
    if (m.empty() || m.vertices.empty()) return;

    // Un identifiant d'objet par sommet ; s'il en manque on complète avec 0
    std::vector<std::uint32_t> ids = m.featureIds;
    ids.resize(m.vertices.size() / 3, 0);

    glGenVertexArrays(1, &g.vao);
    glGenBuffers(1, &g.vboPos);
    glGenBuffers(1, &g.vboId);
    glGenBuffers(1, &g.vboSel);
    glGenBuffers(1, &g.ebo);
    glBindVertexArray(g.vao);

    glBindBuffer(GL_ARRAY_BUFFER, g.vboPos);
    glBufferData(GL_ARRAY_BUFFER, m.vertices.size() * sizeof(float),
                 m.vertices.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    glEnableVertexAttribArray(0);

    glBindBuffer(GL_ARRAY_BUFFER, g.vboId);
    glBufferData(GL_ARRAY_BUFFER, ids.size() * sizeof(std::uint32_t),
                 ids.data(), GL_STATIC_DRAW);
    glVertexAttribIPointer(1, 1, GL_UNSIGNED_INT, sizeof(std::uint32_t), nullptr);
    glEnableVertexAttribArray(1);

    // Indicateur de sélection par sommet (0 = normal, 1 = en surbrillance), mis à jour par la sélection
    const std::vector<std::uint8_t> sel(m.vertices.size() / 3, 0);
    glBindBuffer(GL_ARRAY_BUFFER, g.vboSel);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(sel.size()), sel.data(), GL_DYNAMIC_DRAW);
    glVertexAttribIPointer(2, 1, GL_UNSIGNED_BYTE, sizeof(std::uint8_t), nullptr);
    glEnableVertexAttribArray(2);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, m.indices.size() * sizeof(std::uint32_t),
                 m.indices.data(), GL_STATIC_DRAW);

    glBindVertexArray(0);

    g.indexCount = static_cast<GLsizei>(m.indices.size());
    g.mode = mode;
}

void MapWidget::freeLayer(GpuLayer& l)
{
    freeMesh(l.polygons);
    freeMesh(l.lines);
    freeMesh(l.points);
    freeLayerOutline(l.id);
    l.uploaded = false;
    
}

void MapWidget::freeMesh(GpuMesh& g)
{
    if (g.vao) {
        glDeleteBuffers(1, &g.vboPos);
        glDeleteBuffers(1, &g.vboId);
        glDeleteBuffers(1, &g.vboSel);
        glDeleteBuffers(1, &g.ebo);
        glDeleteVertexArrays(1, &g.vao);
    }
    g = GpuMesh();
}

void MapWidget::drawMesh(const GpuMesh& g)
{
    if (!g.vao || g.indexCount == 0) return;
    glBindVertexArray(g.vao);
    glDrawElements(g.mode, g.indexCount, GL_UNSIGNED_INT, nullptr);
}

// ---------------------------------------------------------------- dessin

// Appel à chaque update
void MapWidget::paintGL() {
    glClearColor(0.1f, 0.1f, 0.15f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    drawBaseMap(viewMatrix());          // fond OSM : sous tout le reste, n'écrit pas la profondeur
    if (m_rasterVisible)
        m_rasterOverlay.draw(viewMatrix(), view.cx, view.cy);

    const QMatrix4x4 mvp = viewMatrix();
    bool progBound = false;
    glPointSize(6.0f);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);  // égalité acceptée : polygones plats posés sur le sol (z = 0)

    // Vecteurs et rasters dans l'ordre du panneau, du dessous vers le dessus
    for (geoback::LayerId id : m_drawOrder) {
        if (m_rasters->has(id)) {                          // Raster
            if (progBound) { glBindVertexArray(0); prog.release(); progBound = false; }
            // Le raster est le sol : il est caché par les bâtiments devant lui, mais n'écrit pas
            // dans le tampon de profondeur (sinon il masquerait les polygones plats de dessous)
            glEnable(GL_DEPTH_TEST);
            glDepthMask(GL_FALSE);
            m_rasters->drawLayer(mvp, view.cx, view.cy, id);
            glDepthMask(GL_TRUE);
            glEnable(GL_DEPTH_TEST);
            continue;
        }
        const GpuLayer* lp = find(id);
        if (!lp || !lp->visible || !lp->data || !prog.isLinked()) continue;
        const GpuLayer& l = *lp;
        if (!progBound) {
            prog.bind();
            prog.setUniformValue(uMvp, mvp);
            progBound = true;
        }

        // Décalage calculé en double puis converti : précis même en Lambert 93
        glUniform3f(uOffset,
                    static_cast<float>(l.data->origin[0] - view.cx),
                    static_cast<float>(l.data->origin[1] - view.cy),
                    static_cast<float>(l.data->origin[2]));
        glUniform3f(uColor, l.color[0], l.color[1], l.color[2]);
        glUniform1i(uSelectedId, l.id == selectedLayer ? selectedId : -1);
        glUniform1i(uIdentifiedId, l.id == m_identifiedLayer ? m_identifiedId : -1);

        glUniform1i(uShade, 1);
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(1.0f, 1.0f);
        drawMesh(l.polygons);
        glDisable(GL_POLYGON_OFFSET_FILL);
        drawLayerStyled(l);

    }
    glBindVertexArray(0);
    if (progBound) prog.release();

    glDisable(GL_DEPTH_TEST);
    drawIdentifiedOutline(); // par-dessus toutes les couches
}

void MapWidget::resizeGL(int w, int h) {
    if (h <= 0 || view.h <= 0.0) return;
    view.w = view.h * static_cast<double>(w) / static_cast<double>(h);
    placeOsmCredit();
    emit viewChanged();
}

// ---------------------------------------------------------------- souris

void MapWidget::mousePressEvent(QMouseEvent* e) {
    // Clic gauche (ou molette, pour déplacer la carte en mode sélection)
    if (e->button() == Qt::LeftButton || e->button() == Qt::MiddleButton) {
        pressPos = e->localPos();
        lastPos = pressPos;
        if (!m_identifyMode && !m_selection->isActive()) setCursor(Qt::ClosedHandCursor); // la carte est « saisie »
    }
    m_selection->onMousePress(e); // mode sélection : début du rectangle
}

void MapWidget::mouseReleaseEvent(QMouseEvent* e) {
    // Clic droit : menu d'export de la sélection
    if (e->button() == Qt::RightButton) {
        SelectionMenu::show(this, m_backend, m_selection->selectedRows(), e->globalPos());
        return;
    }
    
    // Interrogation et sélection ne doivent réagir qu'à un clic, jamais à un déplacement.
    if (e->button() != Qt::LeftButton) return;
    if (m_selection->onMouseRelease(e)) return;                 // fin du rectangle de sélection
    if (!m_identifyMode && !m_selection->isActive()) setCursor(Qt::OpenHandCursor);         // la carte est relâchée
    QPointF pos = e->localPos();
    double dx = pos.x() - pressPos.x();
    double dy = pos.y() - pressPos.y();
    if (dx * dx + dy * dy < CLICK_THRESHOLD * CLICK_THRESHOLD) {
        double wx, wy;
        if (!screenToWorld(pos.x(), pos.y(), wx, wy)) return;
        const Ray ray = screenToRay(pos.x(), pos.y());   // 3D : on tire un rayon dans la scène

        // Tolérance de 7 pixels pour cliquer sur un point ou une ligne.
        double tolerance = 0.0;
        constexpr double hitTolerancePixels = 7.0;
        const QPointF samples[] = {
            pos + QPointF(hitTolerancePixels, 0.0),
            pos - QPointF(hitTolerancePixels, 0.0),
            pos + QPointF(0.0, hitTolerancePixels),
            pos - QPointF(0.0, hitTolerancePixels)
        };
        for (const QPointF& sample : samples) {
            double sx, sy;
            if (screenToWorld(sample.x(), sample.y(), sx, sy))
                tolerance = std::max(tolerance, std::hypot(sx - wx, sy - wy));
        }

        if (m_identifyMode) {
            clearIdentified();
            for (auto it = m_layers.rbegin(); it != m_layers.rend(); ++it) {
                if (!it->visible) continue;
                const int feature = featureAt(*it, ray, tolerance);
                if (feature >= 0) {
                    setIdentified(it->id, feature);
                    emit featureIdentified(it->id, feature);
                    break;
                }
            }
            return;
        }
        if (!m_selection->selectedRows().empty())
            m_selection->clear();


        // Sélection normale de l'objet cliqué, en commençant par la couche du dessus
        selectedLayer = geoback::InvalidLayerId;
        selectedId = -1;
        for (auto it = m_layers.rbegin(); it != m_layers.rend(); ++it) {
            if (!it->visible) continue;
            const int f = featureAt(*it, ray, tolerance);
            if (f >= 0) { selectedLayer = it->id; selectedId = f; break; }
        }
        update();
    }
}

void MapWidget::mouseMoveEvent(QMouseEvent* e) {
    const QPointF pos = e->localPos();

    // Déplacement de la carte quand clic gauche + déplacé : le point saisi reste sous la souris
    // (fonctionne aussi carte tournée ou inclinée)
    const bool rectangleInProgress = m_selection->onMouseMove(e);   // rectangle de sélection en cours
    const bool dragLeft   = (e->buttons() & Qt::LeftButton) && !m_identifyMode && !m_selection->isActive();
    const bool dragMiddle = (e->buttons() & Qt::MiddleButton);                 // molette : déplacement aussi en mode sélection
    // Ctrl + glisser (clic gauche en mode Navigation, ou molette) : orientation de la vue, comme Google Maps
    // et QGIS. Horizontal = rotation, vertical = inclinaison (la barre du bas se met à jour toute seule).
    constexpr double kDegreesPerPixel = 0.3;
    const bool cameraDrag = m_mode3D && (e->modifiers() & Qt::ControlModifier) && (dragLeft || dragMiddle) && !rectangleInProgress;    
    //la caméra en mode 3D pour le ctrl+clic
    if (cameraDrag) {
        const QPointF d = pos - lastPos;
        setBearing(m_bearing + d.x() * kDegreesPerPixel);    
        setTilt(m_tilt - d.y() * kDegreesPerPixel);          
    }
    if (!cameraDrag && !rectangleInProgress && (dragLeft || dragMiddle)) {
        double x0, y0, x1, y1;
        if (screenToWorld(lastPos.x(), lastPos.y(), x0, y0) &&
            screenToWorld(pos.x(), pos.y(), x1, y1)) {
            view.cx -= x1 - x0;
            view.cy -= y1 - y0;
            viewUpdated();
        }
    }
    lastPos = pos;

    const QGeoCoordinate c = toCoordinate(pos);
    if (c.isValid()) emit mouseCoordinateChanged(c.latitude(), c.longitude());
    double mx, my;
    if (screenToWorld(pos.x(), pos.y(), mx, my)) emit mouseMapPositionChanged(mx, my);
}

void MapWidget::wheelEvent(QWheelEvent* e) {
    const double factor = std::pow(0.9985, static_cast<double>(e->angleDelta().y()));
    view.w *= factor;
    view.h *= factor;
    viewUpdated();
}

// ---------------------------------------------------------------- vue

QMatrix4x4 MapWidget::viewMatrix() const
{
    // Coordonnées relatives au centre de la vue -> NDC :
    // rotation (bearing), échelle (vue -> [-1, 1]), inclinaison, puis perspective.
    // Sans inclinaison, la caméra est placée de sorte que la vue remplisse exactement l'écran.
    const float dist = 1.0f / std::tan(qDegreesToRadians(FOV_DEG / 2.0f));
    QMatrix4x4 m;
    m.perspective(FOV_DEG, 1.0f, 0.01f, 1000.0f);
    m.translate(0.0f, 0.0f, -dist);
    m.rotate(static_cast<float>(-m_tilt), 1.0f, 0.0f, 0.0f);
    m.scale(static_cast<float>(2.0 / view.w), static_cast<float>(2.0 / view.h),
            static_cast<float>(2.0 / view.h));
    m.rotate(static_cast<float>(m_bearing), 0.0f, 0.0f, 1.0f);
    return m;
}

bool MapWidget::screenToWorld(double mx, double my, double& wx, double& wy) const {
    // Pixel écran -> coordonnées réelles : on lance un rayon et on l'intersecte avec le plan z = 0
    // (le sol de la carte)
    if (width() <= 0 || height() <= 0) return false;
    const float ndcX = static_cast<float>(2.0 * mx / width() - 1.0);
    const float ndcY = static_cast<float>(1.0 - 2.0 * my / height());

    bool invertible = false;
    const QMatrix4x4 inv = viewMatrix().inverted(&invertible);
    if (!invertible) return false;

    QVector4D n = inv * QVector4D(ndcX, ndcY, -1.0f, 1.0f);    // plan proche
    QVector4D f = inv * QVector4D(ndcX, ndcY,  1.0f, 1.0f);    // plan lointain
    if (n.w() == 0.0f || f.w() == 0.0f) return false;
    n /= n.w();
    f /= f.w();

    const double dz = static_cast<double>(n.z()) - f.z();
    if (std::abs(dz) < 1e-12) return false;
    const double t = n.z() / dz;
    if (t < 0.0) return false;                                  // au-dessus de l'horizon

    wx = view.cx + n.x() + t * (static_cast<double>(f.x()) - n.x());
    wy = view.cy + n.y() + t * (static_cast<double>(f.y()) - n.y());
    return true;
}

// Rayon passant par un pixel, exprimé par rapport au centre de la vue (comme les sommets dessinés)
Ray MapWidget::screenToRay(double mx, double my) const {
    if (width() <= 0 || height() <= 0) return {QVector3D(), QVector3D()};
    const float ndcX = static_cast<float>(2.0 * mx / width() - 1.0);
    const float ndcY = static_cast<float>(1.0 - 2.0 * my / height());

    bool ok = false;
    const QMatrix4x4 inv = viewMatrix().inverted(&ok);
    if (!ok) return {QVector3D(), QVector3D()};

    QVector4D n = inv * QVector4D(ndcX, ndcY, -1.0f, 1.0f);
    QVector4D f = inv * QVector4D(ndcX, ndcY,  1.0f, 1.0f);
    if (n.w() == 0.0f || f.w() == 0.0f) return {QVector3D(), QVector3D()};
    n /= n.w();
    f /= f.w();

    // Normalisation à la main : QVector3D::normalized() renvoie un vecteur nul pour les
    // longueurs très petites, ce qui arrive quand la carte est en degrés
    const double dx = static_cast<double>(f.x()) - n.x();
    const double dy = static_cast<double>(f.y()) - n.y();
    const double dz = static_cast<double>(f.z()) - n.z();
    const double len = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (len <= 0.0) return {QVector3D(), QVector3D()};

    Ray r;
    r.origin = QVector3D(n.x(), n.y(), n.z());
    r.dir = QVector3D(static_cast<float>(dx / len), static_cast<float>(dy / len),
                      static_cast<float>(dz / len));
    return r;
}

void MapWidget::viewUpdated()
{
    update();
    emit viewChanged();
}

void MapWidget::setBearing(double degrees)
{
    degrees = std::fmod(degrees, 360.0);
    if (degrees < 0.0) degrees += 360.0;
    if (degrees == m_bearing) return;
    m_bearing = degrees;
    viewUpdated();
}

void MapWidget::setTilt(double degrees)
{
    degrees = std::clamp(degrees, MinTilt, MaxTilt);
    if (degrees == m_tilt) return;
    m_tilt = degrees;
    viewUpdated();
}

double MapWidget::zoomLevel() const
{
    if (width() <= 0 || view.w <= 0.0) return MinZoomLevel;
    const double metersPerPixel = view.w / width() * m_metersPerUnit;
    return std::clamp(std::log2(ZOOM0_RESOLUTION / metersPerPixel), MinZoomLevel, MaxZoomLevel);
}

void MapWidget::setZoomLevel(double level)
{
    if (width() <= 0 || height() <= 0) return;
    level = std::clamp(level, MinZoomLevel, MaxZoomLevel);
    if (std::abs(level - zoomLevel()) < 1e-9) return;
    const double metersPerPixel = ZOOM0_RESOLUTION / std::pow(2.0, level);
    view.w = metersPerPixel / m_metersPerUnit * width();
    view.h = view.w * height() / width();
    viewUpdated();
}

QGeoCoordinate MapWidget::center() const
{
    double lat, lon;
    if (!mapToGeo(view.cx, view.cy, lat, lon)) return {};
    return QGeoCoordinate(lat, lon);
}

void MapWidget::setCenter(const QGeoCoordinate& c)
{
    double x, y;
    if (!c.isValid() || !geoToMap(c.latitude(), c.longitude(), x, y)) return;
    view.cx = x;
    view.cy = y;
    viewUpdated();
}

QGeoCoordinate MapWidget::toCoordinate(const QPointF& pixel) const
{
    double x, y, lat, lon;
    if (!screenToWorld(pixel.x(), pixel.y(), x, y) || !mapToGeo(x, y, lat, lon)) return {};
    return QGeoCoordinate(lat, lon);
}

// ---------------------------------------------------------------- système de coordonnées

void MapWidget::setMapCrs(const std::string& wkt)
{
    m_toWgs84.reset();
    m_fromWgs84.reset();
    m_metersPerUnit = 111319.49079327357;          // inconnu : on suppose des degrés lon/lat
    if (wkt.empty()) return;

    OGRSpatialReference src, wgs84;
    if (src.importFromWkt(wkt.c_str()) != OGRERR_NONE) {
        qWarning() << "Système de coordonnées illisible : la carte est supposée en lon/lat";
        return;
    }
    wgs84.SetWellKnownGeogCS("WGS84");
    // x = longitude, y = latitude, quel que soit l'ordre officiel des axes
    src.SetAxisMappingStrategy(OAMS_TRADITIONAL_GIS_ORDER);
    wgs84.SetAxisMappingStrategy(OAMS_TRADITIONAL_GIS_ORDER);

    m_metersPerUnit = src.IsGeographic() ? 111319.49079327357 : src.GetLinearUnits();
    m_toWgs84.reset(OGRCreateCoordinateTransformation(&src, &wgs84));
    m_fromWgs84.reset(OGRCreateCoordinateTransformation(&wgs84, &src));
}

bool MapWidget::mapToGeo(double x, double y, double& lat, double& lon) const
{
    if (m_toWgs84 && !m_toWgs84->Transform(1, &x, &y)) return false;
    lon = x;
    lat = y;
    return lat >= -90.0 && lat <= 90.0;
}

bool MapWidget::geoToMap(double lat, double lon, double& x, double& y) const
{
    x = lon;
    y = lat;
    return !m_fromWgs84 || m_fromWgs84->Transform(1, &x, &y);
}

// ---------------------------------------------------------------- recherche d'entité
// Le rayon est exprimé par rapport au centre de la vue : les sommets le sont aussi.

// Polygone (triangle) touché par le rayon : le plus proche de la caméra
int MapWidget::polygonAt(const GpuLayer& l, const Ray& ray) const {
    if (!l.data) return -1;
    const auto& verts   = l.data->polygons.vertices;
    const auto& indices = l.data->polygons.indices;
    const auto& featIds = l.data->polygons.featureIds;

    const float ox = static_cast<float>(l.data->origin[0] - view.cx);
    const float oy = static_cast<float>(l.data->origin[1] - view.cy);
    const float oz = static_cast<float>(l.data->origin[2]);

    float bestT = std::numeric_limits<float>::max();
    int bestFeature = -1;

    for (size_t i = 0; i + 2 < indices.size(); i += 3) {
        const auto i0 = indices[i], i1 = indices[i + 1], i2 = indices[i + 2];
        if (static_cast<size_t>(std::max({i0, i1, i2})) * 3 + 2 >= verts.size() ||
            i0 >= featIds.size()) continue;
        float t;
        if (rayTriangle(ray,
                        verts[i0*3] + ox, verts[i0*3+1] + oy, verts[i0*3+2] + oz,
                        verts[i1*3] + ox, verts[i1*3+1] + oy, verts[i1*3+2] + oz,
                        verts[i2*3] + ox, verts[i2*3+1] + oy, verts[i2*3+2] + oz,
                        t) && t < bestT) {
            bestT = t;
            bestFeature = static_cast<int>(featIds[i0]);
        }
    }
    return bestFeature;
}

// tolerance : en unités de la carte (calculée à partir de quelques pixels)
int MapWidget::featureAt(const GpuLayer& l, const Ray& ray, double tolerance) const {
    if (!l.data) return -1;

    const float ox = static_cast<float>(l.data->origin[0] - view.cx);
    const float oy = static_cast<float>(l.data->origin[1] - view.cy);
    const float oz = static_cast<float>(l.data->origin[2]);
    const float tol = static_cast<float>(tolerance);

    // --- Points : distance au rayon < tolérance ---
    const auto& points = l.data->points;
    float best = tol;
    int bestFeature = -1;
    for (const std::uint32_t index : points.indices) {
        const std::size_t vertex = static_cast<std::size_t>(index) * 3;
        if (vertex + 2 >= points.vertices.size() || index >= points.featureIds.size()) continue;
        const QVector3D P{points.vertices[vertex] + ox, points.vertices[vertex + 1] + oy,
                          points.vertices[vertex + 2] + oz};
        const float d = distanceRaySegment(ray, P, P);
        if (d <= best) {
            best = d;
            bestFeature = static_cast<int>(points.featureIds[index]);
        }
    }
    if (bestFeature >= 0) return bestFeature;

    // --- Lignes : distance entre le rayon et chaque segment ---
    const auto& lines = l.data->lines;
    best = tol;
    for (std::size_t i = 0; i + 1 < lines.indices.size(); i += 2) {
        const std::uint32_t first = lines.indices[i];
        const std::uint32_t second = lines.indices[i + 1];
        const std::size_t a = static_cast<std::size_t>(first) * 3;
        const std::size_t b = static_cast<std::size_t>(second) * 3;
        if (a + 2 >= lines.vertices.size() || b + 2 >= lines.vertices.size() ||
            first >= lines.featureIds.size()) continue;

        const QVector3D A{lines.vertices[a] + ox, lines.vertices[a + 1] + oy, lines.vertices[a + 2] + oz};
        const QVector3D B{lines.vertices[b] + ox, lines.vertices[b + 1] + oy, lines.vertices[b + 2] + oz};
        const float d = distanceRaySegment(ray, A, B);
        if (d <= best) {
            best = d;
            bestFeature = static_cast<int>(lines.featureIds[first]);
        }
    }
    if (bestFeature >= 0) return bestFeature;

    return polygonAt(l, ray);
}

// ---------------------------------------------------------------- sélection par localisation
// La logique est dans MapSelection ; MapWidget ne fait que relayer et mettre à jour le GPU.

void MapWidget::setSelectionMode(bool on)
{
    m_selection->setActive(on);
    setCursor(on || m_identifyMode ? Qt::CrossCursor : Qt::OpenHandCursor);
}

bool MapWidget::selectionMode() const
{
    return m_selection->isActive();
}

void MapWidget::clearSelection()
{
    m_selection->clear();
}

std::map<geoback::LayerId, std::vector<int>> MapWidget::selectedRows() const
{
    return m_selection->selectedRows();
}

void MapWidget::selectWithinRadius(double radiusMetres)
{
    const GpuLayer* layer = find(selectedLayer);
    if (!m_backend || !layer || !layer->visible || selectedId < 0) {
        throw geoback::Error("Cliquez d’abord sur une entité de référence dans une couche visible.");
    }

    const auto rows = m_backend->selectWithinRadius(
        selectedLayer, static_cast<std::size_t>(selectedId), radiusMetres);
    m_selection->replaceRows(selectedLayer, layer->data->table.rows.size(), rows);
}

void MapWidget::invertSelection()
{
    m_selection->invert();
}

// La sélection a changé : on met à jour la surbrillance
void MapWidget::onSelectionChanged()
{
    selectedLayer = geoback::InvalidLayerId;
    selectedId = -1;
    
    if (isValid()) {
        makeCurrent();
        for (const GpuLayer& l : m_layers) {
            if (!l.data) continue;
            refreshSelectionBuffer(l, l.polygons, l.data->polygons);
            refreshSelectionBuffer(l, l.lines,    l.data->lines);
            refreshSelectionBuffer(l, l.points,   l.data->points);
        }
        doneCurrent();
    }
    update();
}

// Copie la sélection (un octet par sommet) vers le GPU
void MapWidget::refreshSelectionBuffer(const GpuLayer& l, const GpuMesh& g, const geoback::Mesh& m)
{
    if (!g.vao || !g.vboSel) return;
    const std::vector<std::uint8_t> flags = m_selection->vertexFlags(l.id, m);
    glBindBuffer(GL_ARRAY_BUFFER, g.vboSel);
    glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(flags.size()), flags.data());
}

// --- Gestion du CRS ---

// Reprojection des sommets du fichier
// Reprojette les données affichées de la couche id (la logique est dans crs.cpp)
bool MapWidget::reproj_crs(int id, const char* fromCRS, const char* toCRS) {
    auto it = m_projected.find(id);
    if (it == m_projected.end()) return false;
    QString error;
    if (!crs::reprojectVectorData(it->second, QString::fromUtf8(fromCRS),
                                  QString::fromUtf8(toCRS), &error)) {
        qWarning() << "Reprojection impossible :" << error;
        return false;
    }
    return true;
}

bool MapWidget::projectLayerData(geoback::LayerId id, const QString& toCrs,
                                   geoback::VectorData& out, QString* error) const
{
    try {
        out = m_backend->getVectorData(id);        // toujours repartir des données d'origine
    } catch (const std::exception& e) {
        if (error) *error = QString::fromStdString(e.what());
        return false;
    }
    const QString source = crs::identifySupportedCrs(out.crsWkt);
    if (source.isEmpty()) {
        if (error) *error = QStringLiteral("SCR non reconnu (acceptés : %1)")
                                .arg(crs::supportedCrs().join(QStringLiteral(", ")));
        return false;
    }
    return crs::reprojectVectorData(out, source, toCrs, error);
}

bool MapWidget::setViewCrs(const QString& epsg, QString* error)
{
    if (epsg == m_viewCrs) return true;
    const std::string wkt = crs::wktFor(epsg);
    if (wkt.empty() || !crs::supportedCrs().contains(epsg)) {
        if (error) *error = QStringLiteral("SCR non reconnu : %1").arg(epsg);
        return false;
    }

    // Toutes les couches sont reprojetées à part : si une seule échoue, rien ne change
    // 3D : les Z repartent des données d'origine (en mètres) et sont convertis dans l'unité
    // du nouveau système (mètres -> degrés si on passe en lon/lat)
    const double zFactor = 1.0 / prep::metresParUnite(wkt);
    std::map<int, geoback::VectorData> projected, extruded;
    for (const GpuLayer& l : m_layers) {
        QString layerError;
        if (!projectLayerData(l.id, epsg, projected[l.id], &layerError)) {
            if (error) *error = QStringLiteral("Couche %1 : %2").arg(l.id).arg(layerError);
            return false;
        }
        const bool extrudable = m_extruded.count(l.id) > 0;    // même règle que addLayer
        prep::rebaserZ(projected[l.id], extrudable ? 0.0 : m_zRef, zFactor);
        if (extrudable)
            extruded[l.id] = prep::extruder(projected[l.id], zFactor, m_extrusionColumn[l.id]);
    }

    // Repères de la vue actuelle, en lat / lon : le centre et les milieux des bords gauche
    // et droit. On garde ainsi le même endroit et la même largeur au sol ; les coins ne sont
    // pas utilisés car la courbure du bord ferait dézoomer un peu plus à chaque changement.
    const QGeoCoordinate oldCenter = center();
    const double oldZoom = zoomLevel();
    // Vue d'ensemble (toutes les couches visibles en entier) : on recadrera sur les couches
    double ex0, ey0, ex1, ey1;
    const bool overview = layersExtent(ex0, ey0, ex1, ey1)
        && ex0 >= view.cx - view.w / 2.0 && ex1 <= view.cx + view.w / 2.0
        && ey0 >= view.cy - view.h / 2.0 && ey1 <= view.cy + view.h / 2.0;
    QGeoCoordinate leftMid, rightMid;
    if (width() > 0 && height() > 0) {
        leftMid  = toCoordinate(QPointF(0.0, height() / 2.0));
        rightMid = toCoordinate(QPointF(width(), height() / 2.0));
    }

    // Raster : reprojetés en dernier ; en cas d'échec, rien n'a encore changé
    QString rasterError;
    if (!m_rasters->setTargetCrs(wkt, &rasterError)) {
        if (error) *error = rasterError;
        return false;
    }
    m_baseMap->setTargetCrs(wkt);       // fond OSM : tuiles reprojetées dans le nouveau SCR

    // Bascule : nouveau SCR, nouvelles données, renvoi au GPU
    m_viewCrs = epsg;
    setMapCrs(wkt);
    for (auto& entry : projected) m_projected[entry.first] = std::move(entry.second);
    for (auto& entry : extruded)  m_extruded[entry.first]  = std::move(entry.second);
    if (isValid()) {
        makeCurrent();
        for (GpuLayer& l : m_layers) {
            freeLayer(l);
            upload(l);
        }
        doneCurrent();
    }
    if (m_identifiedLayer != geoback::InvalidLayerId) buildIdentifiedOutline();

    // Vue d'ensemble : cadrage sur toutes les couches. Sinon même centre et même largeur
    // qu'avant, même centre et même niveau de zoom
    double cx, cy, lx, ly, rx, ry;
    const bool ok = oldCenter.isValid() && leftMid.isValid() && rightMid.isValid()
        && geoToMap(oldCenter.latitude(), oldCenter.longitude(), cx, cy)
        && geoToMap(leftMid.latitude(), leftMid.longitude(), lx, ly)
        && geoToMap(rightMid.latitude(), rightMid.longitude(), rx, ry)
        && std::isfinite(cx) && std::isfinite(cy) && std::isfinite(lx) && std::isfinite(ly)
        && std::isfinite(rx) && std::isfinite(ry);
    const double newWidth = ok ? std::hypot(rx - lx, ry - ly) : 0.0;
    if (overview && layersExtent(ex0, ey0, ex1, ey1)) {
        fitView(ex0, ey0, ex1, ey1, 1.05);      // même marge que « Zoomer sur la couche »
    } else if (ok && newWidth > 0.0 && width() > 0 && height() > 0) {
        view.cx = cx;
        view.cy = cy;
        view.w = newWidth;
        view.h = newWidth * height() / width();
    } else {
        setZoomLevel(oldZoom);
        setCenter(oldCenter);
    }
    emit viewCrsChanged(m_viewCrs);
    viewUpdated();
    return true;
}

// ---------------------------------------------------------------- entité interrogée

void MapWidget::setIdentified(geoback::LayerId layer, int featureId)
{
    m_identifiedLayer = layer;
    m_identifiedId = featureId;
    buildIdentifiedOutline();
    update();
}

void MapWidget::clearIdentified()
{
    if (m_identifiedLayer == geoback::InvalidLayerId && m_outlineVertices.empty()) return;
    m_identifiedLayer = geoback::InvalidLayerId;
    m_identifiedId = -1;
    m_outlineVertices.clear();
    m_outlineDirty = true;      // le tampon GPU sera vidé au prochain dessin
    update();
}

// Le backend ne fournit que des triangles. Le contour d'une entité est formé :
//  - des arêtes qui n'appartiennent qu'à un seul triangle (bord d'un polygone plat),
//  - des arêtes vives entre deux faces d'orientation différente (arêtes d'un bâtiment).
// Les arêtes internes d'une face plane (diagonales des triangles) ne sont pas dessinées.
void MapWidget::buildIdentifiedOutline()
{
    m_outlineVertices.clear();
    m_outlineDirty = true;

    const GpuLayer* layer = find(m_identifiedLayer);
    if (!layer || !layer->data) return;
    const geoback::Mesh& m = layer->data->polygons;
    const auto& v = m.vertices;
    const auto& idx = m.indices;
    const auto& ids = m.featureIds;

    struct EdgeInfo { int count = 0; bool sharp = false; std::array<double, 3> n{}; };
    // Arête repérée par ses deux extrémités (x, y, z), rangées dans un ordre fixe
    std::map<std::array<float, 6>, EdgeInfo> edges;

    for (size_t i = 0; i + 2 < idx.size(); i += 3) {
        const std::uint32_t first = idx[i];
        if (first >= ids.size() || static_cast<int>(ids[first]) != m_identifiedId) continue;
        if (3 * static_cast<size_t>(std::max({idx[i], idx[i+1], idx[i+2]})) + 2 >= v.size()) continue;

        // Normale de la face, calculée en double (valable aussi pour des coordonnées en degrés)
        const std::uint32_t a0 = idx[i], a1 = idx[i + 1], a2 = idx[i + 2];
        const double ux = double(v[3*a1])   - v[3*a0];
        const double uy = double(v[3*a1+1]) - v[3*a0+1];
        const double uz = double(v[3*a1+2]) - v[3*a0+2];
        const double wx = double(v[3*a2])   - v[3*a0];
        const double wy = double(v[3*a2+1]) - v[3*a0+1];
        const double wz = double(v[3*a2+2]) - v[3*a0+2];
        std::array<double, 3> n = {uy * wz - uz * wy, uz * wx - ux * wz, ux * wy - uy * wx};
        const double len = std::sqrt(n[0]*n[0] + n[1]*n[1] + n[2]*n[2]);
        if (len <= 0.0) continue;                       // triangle dégénéré
        for (double& c : n) c /= len;

        for (int k = 0; k < 3; ++k) {
            const std::uint32_t a = idx[i + k], b = idx[i + (k + 1) % 3];
            std::array<float, 6> key = {v[3*a], v[3*a+1], v[3*a+2], v[3*b], v[3*b+1], v[3*b+2]};
            // Ordre canonique pour que (A,B) == (B,A)
            if (std::tie(key[3], key[4], key[5]) < std::tie(key[0], key[1], key[2]))
                std::swap_ranges(key.begin(), key.begin() + 3, key.begin() + 3);
            EdgeInfo& e = edges[key];
            if (e.count == 0) e.n = n;
            else if (std::abs(e.n[0]*n[0] + e.n[1]*n[1] + e.n[2]*n[2]) < 0.94) e.sharp = true;   // > ~20°
            ++e.count;
        }
    }
    for (const auto& e : edges) {
        if (e.second.count == 2 && !e.second.sharp) continue;   // arête interne d'une face plane
        const auto& k = e.first;
        m_outlineVertices.insert(m_outlineVertices.end(), {k[0], k[1], k[2], k[3], k[4], k[5]});
    }
}

void MapWidget::drawIdentifiedOutline()
{
    // on recrée le tampon du contour s'il a changé
    if (m_outlineDirty) {
        freeMesh(m_outline);
        if (!m_outlineVertices.empty()) {
            glGenVertexArrays(1, &m_outline.vao);
            glGenBuffers(1, &m_outline.vboPos);
            glBindVertexArray(m_outline.vao);
            glBindBuffer(GL_ARRAY_BUFFER, m_outline.vboPos);
            glBufferData(GL_ARRAY_BUFFER, m_outlineVertices.size() * sizeof(float),
                         m_outlineVertices.data(), GL_STATIC_DRAW);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
            glEnableVertexAttribArray(0);
            glBindVertexArray(0);
            m_outline.indexCount = static_cast<GLsizei>(m_outlineVertices.size() / 3);
            m_outline.mode = GL_LINES;
        }
        m_outlineDirty = false;
    }

    const GpuLayer* layer = find(m_identifiedLayer);
    if (!m_outline.vao || !layer || !layer->visible || !layer->data || !outlineProg.isLinked())
        return;

    const float dpr = static_cast<float>(devicePixelRatioF());
    outlineProg.bind();
    outlineProg.setUniformValue(uOlMvp, viewMatrix());
    glUniform3f(uOlOffset,
                static_cast<float>(layer->data->origin[0] - view.cx),
                static_cast<float>(layer->data->origin[1] - view.cy),
                static_cast<float>(layer->data->origin[2]));
    glUniform2f(uOlViewport, width() * dpr, height() * dpr);
    glUniform3f(uOlColor, 0.75f, 0.05f, 0.05f);        // rouge plus foncé
    glBindVertexArray(m_outline.vao);
    glLineWidth(2.0f);       // ignoré si le pilote ne gère que 1 px
    glDrawArrays(GL_LINES, 0, m_outline.indexCount);
    glLineWidth(1.0f);
    glBindVertexArray(0);
    outlineProg.release();
}

void MapWidget::setRasterImage(const RasterImage& r)
{
    if (!isValid()) return;
    makeCurrent();
    m_rasterOverlay.setImage(r);
    m_rasterExtent = r.extent;
    m_hasRaster = true;
    doneCurrent();
    fitView(r.extent.left(), r.extent.top(), r.extent.right(), r.extent.bottom(), 1.05);
}

void MapWidget::clearRaster()
{
    if (!isValid()) return;
    makeCurrent();
    doneCurrent();
    update();
}

void MapWidget::setRasterVisible(bool v)
{
    m_rasterVisible = v;
    update();
}


// ---------------------------------------------------------------- extrusion GeoJSON (vue 3D)

void MapWidget::setExtrusion(geoback::LayerId id, const Extrusion& extrusion)
{
    m_extrusionChoice[id] = extrusion;
}

bool MapWidget::extrusion(geoback::LayerId id, Extrusion* extrusion) const
{
    auto it = m_extrusionChoice.find(id);
    if (it == m_extrusionChoice.end()) return false;
    *extrusion = it->second;
    return true;
}

bool MapWidget::isExtrudable(geoback::LayerId id, const geoback::VectorData& d, int* column) const
{
    *column = -1;
    if (!m_backend || d.polygons.empty()) return false;

    // Choix fait à l'import : il prime sur la détection
    auto choice = m_extrusionChoice.find(id);
    if (choice != m_extrusionChoice.end()) {
        const Extrusion& e = choice->second;
        if (e.mode == Extrusion::None) return false;
        if (e.mode == Extrusion::Z) return true;
        const std::string field = e.field.toStdString();
        for (std::size_t j = 0; j < d.table.fields.size(); ++j)
            if (d.table.fields[j] == field) { *column = static_cast<int>(j); return true; }
        qWarning() << "Champ de hauteur introuvable :" << e.field;
        return false;
    }

    try {
        const geoback::LayerInfo info = m_backend->getLayerInfo(id);
        if (info.source.type != geoback::SourceType::File) return false;
        const QString e = QFileInfo(QString::fromStdString(info.source.location)).suffix().toLower();
        if (e != QLatin1String("geojson") && e != QLatin1String("json")) return false;
    } catch (const std::exception&) {
        return false;
    }
    // Sans choix : extrudable si les sommets ont un Z ou si une colonne « hauteur » / « height » existe
    *column = prep::colonneHauteur(d.table);
    return prep::polygonesOntZ(d) || *column >= 0;
}

const geoback::VectorData* MapWidget::displayedData(geoback::LayerId id) const
{
    if (m_mode3D) {
        auto e = m_extruded.find(id);
        if (e != m_extruded.end()) return &e->second;
    }
    auto p = m_projected.find(id);
    return p != m_projected.end() ? &p->second : nullptr;
}

void MapWidget::set3DMode(bool on)
{
    if (on == m_mode3D) return;
    m_mode3D = on;
    if (m_extruded.empty()) return;          // aucune couche à extruder : rien ne change

    // Les couches extrudables changent de maillage : renvoi au GPU
    if (isValid()) makeCurrent();
    for (GpuLayer& l : m_layers) {
        if (!m_extruded.count(l.id)) continue;
        if (isValid()) freeLayer(l);
        l.data = displayedData(l.id);
        if (isValid()) upload(l);
    }
    if (isValid()) doneCurrent();

    if (m_identifiedLayer != geoback::InvalidLayerId) buildIdentifiedOutline();
    onSelectionChanged();                    // surbrillance renvoyée dans les nouveaux tampons (+ update)
}

// ---------------------------------------------------------------- fond de carte OSM

void MapWidget::setBaseMapVisible(bool visible)
{
    m_baseMap->setVisible(visible);
    m_osmCredit->setVisible(visible);
    update();
}

bool MapWidget::baseMapVisible() const
{
    return m_baseMap->isVisible();
}

void MapWidget::placeOsmCredit()
{
    if (!m_osmCredit) return;
    m_osmCredit->adjustSize();
    m_osmCredit->move(width() - m_osmCredit->width() - 2, height() - m_osmCredit->height() - 2);
}

// Sol visible (points du SCR de la vue) : grille de pixels projetés sur le plan z = 0.
// Carte inclinée : les points trop lointains (vers l'horizon) sont ramenés à une distance
// maximale, pour ne pas demander des tuiles jusqu'au bout du monde.
void MapWidget::drawBaseMap(const QMatrix4x4& mvp)
{
    if (!m_baseMap->isVisible() || width() <= 0 || height() <= 0) return;

    const std::vector<std::array<double, 2>> footprint = visibleFootprint();
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    m_baseMap->draw(mvp, view.cx, view.cy, footprint, view.w / width());
    glDepthMask(GL_TRUE);
}

std::vector<std::array<double, 2>> MapWidget::visibleFootprint() const
{
    const double maxDist = 3.0 * std::max(view.w, view.h);
    std::vector<std::array<double, 2>> footprint{{view.cx, view.cy}};
    constexpr int N = 8;
    for (int j = 0; j <= N; ++j) {
        for (int i = 0; i <= N; ++i) {
            double x, y;
            if (!screenToWorld(width() * i / double(N), height() * j / double(N), x, y)) continue;
            const double d = std::hypot(x - view.cx, y - view.cy);
            if (d > maxDist) {
                x = view.cx + (x - view.cx) * maxDist / d;
                y = view.cy + (y - view.cy) * maxDist / d;
            }
            footprint.push_back({x, y});
        }
    }
    return footprint;
}

bool MapWidget::visibleExtent(double out[4], QSize* pixels) const
{
    if (width() <= 0 || height() <= 0) return false;
    const auto footprint = visibleFootprint();
    out[0] = out[2] = footprint.front()[0];
    out[1] = out[3] = footprint.front()[1];
    for (const auto& p : footprint) {
        out[0] = std::min(out[0], p[0]);  out[2] = std::max(out[2], p[0]);
        out[1] = std::min(out[1], p[1]);  out[3] = std::max(out[3], p[1]);
    }
    if (pixels) *pixels = QSize(width(), height()) * devicePixelRatioF();
    return out[2] > out[0] && out[3] > out[1];
}
