#include "mapwidget3D.h"

#include <QDebug>
#include <QOpenGLShader>
#include <QOpenGLShaderProgram>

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

#include <algorithm>
#include <array>
#include <map>
#include <cmath>

// --- Shaders ---
// Les sommets du backend sont recentrés sur l'origine de leur couche : le décalage
// (origine de la couche - centre de la vue) est calculé en double côté CPU (uOffset).
static const char* vs_src = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in uint aFeatureId;
uniform vec2 uOffset;
uniform mat4 uMvp;      // rotation + échelle + inclinaison (perspective), relatif au centre de la vue
flat out uint vFeatureId;
void main() {
    vFeatureId = aFeatureId;
    gl_Position = uMvp * vec4(aPos.xy + uOffset, 0.0, 1.0);
}
)";

static const char* fs_src = R"(
#version 330 core
flat in uint vFeatureId;
out vec4 FragColor;
uniform int uSelectedId;
uniform int uIdentifiedId;
uniform vec3 uColor;
void main() {
    if (int(vFeatureId) == uIdentifiedId)
        FragColor = vec4(1.0, 0.72, 0.72, 1.0);     // entité interrogée : rouge pâle
    else if (int(vFeatureId) == uSelectedId)
        FragColor = vec4(1.0, 0.85, 0.2, 1.0);
    else
        FragColor = vec4(uColor, 1.0);
}
)";

// Contour pointillé : chaque fragment mesure sa distance (en pixels) à l'extrémité du segment
// et on supprime un tiret sur deux
static const char* outline_vs_src = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in uint aFeatureId;
uniform vec3 uOffset;
uniform mat4 uMvp;
flat out uint vFeatureId;
void main() {
    vFeatureId = aFeatureId;
    gl_Position = uMvp * vec4(aPos + uOffset, 1.0);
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


// Möller–Trumbore
static bool rayTriangle(const Ray& ray,
                        float ax,float ay,float az,
                        float bx,float by,float bz,
                        float cx,float cy,float cz,
                        float& t) {
    const QVector3D e1{bx-ax, by-ay, bz-az};
    const QVector3D e2{cx-ax, cy-ay, cz-az};
    const QVector3D p = QVector3D::crossProduct(ray.dir, e2);
    float det = QVector3D::dotProduct(e1, p);
    if (std::abs(det) < 1e-8f) return false;
    float invDet = 1.0f / det;

    const QVector3D s = ray.origin - QVector3D(ax, ay, az);
    float u = QVector3D::dotProduct(s, p) * invDet;
    if (u < 0.0f || u > 1.0f) return false;

    const QVector3D q = QVector3D::crossProduct(s, e1);
    float v = QVector3D::dotProduct(ray.dir, q) * invDet;
    if (v < 0.0f || u + v > 1.0f) return false;

    t = QVector3D::dotProduct(e2, q) * invDet;
    return t > 0.0f;
}

// Pour savoir si le point cliqué est dedans ou en dehors
static bool pointInTriangle(float px, float py, float pz,
                            float ax, float ay, float az,
                            float bx, float by, float bz,
                            float cx, float cy, float cz) {
    // Projection sur le plan (comme ci-dessus)
    float abx = bx - ax, aby = by - ay, abz = bz - az;
    float acx = cx - ax, acy = cy - ay, acz = cz - az;
    float nx = aby * acz - abz * acy;
    float ny = abz * acx - abx * acz;
    float nz = abx * acy - aby * acx;
    float apx = px - ax, apy = py - ay, apz = pz - az;
    float len2 = nx * nx + ny * ny + nz * nz;
    if (len2 < 1e-12f) return false;
    float t = (apx * nx + apy * ny + apz * nz) / len2;
    float ppx = px - t * nx;
    float ppy = py - t * ny;
    float ppz = pz - t * nz;

    // Coordonnées barycentriques (robuste à l'orientation)
    float v0x = cx - ax, v0y = cy - ay, v0z = cz - az;
    float v1x = bx - ax, v1y = by - ay, v1z = bz - az;
    float v2x = ppx - ax, v2y = ppy - ay, v2z = ppz - az;

    float d00 = v0x*v0x + v0y*v0y + v0z*v0z;
    float d01 = v0x*v1x + v0y*v1y + v0z*v1z;
    float d11 = v1x*v1x + v1y*v1y + v1z*v1z;
    float d20 = v2x*v0x + v2y*v0y + v2z*v0z;
    float d21 = v2x*v1x + v2y*v1y + v2z*v1z;

    float denom = d00 * d11 - d01 * d01;
    float u = (d11 * d20 - d01 * d21) / denom;
    float v = (d00 * d21 - d01 * d20) / denom;

    return u >= 0.0f && v >= 0.0f && (u + v) <= 1.0f;
}

// Volume signé du tétraèdre (p1, p2, p3, p4)
static float tetraVol(float x1,float y1,float z1,
                      float x2,float y2,float z2,
                      float x3,float y3,float z3,
                      float x4,float y4,float z4) {
    float a = x2-x1, b = y2-y1, c = z2-z1;
    float d = x3-x1, e = y3-y1, f = z3-z1;
    float g = x4-x1, h = y4-y1, i = z4-z1;
    return a*(e*i - f*h) - b*(d*i - f*g) + c*(d*h - e*g);
}

static bool pointInTetrahedron(float px, float py, float pz,
                               float ax, float ay, float az,
                               float bx, float by, float bz,
                               float cx, float cy, float cz,
                               float dx, float dy, float dz) {
    float vol = tetraVol(ax,ay,az, bx,by,bz, cx,cy,cz, dx,dy,dz);
    if (vol == 0.0f) return false; // dégénéré

    float v0 = tetraVol(px,py,pz, bx,by,bz, cx,cy,cz, dx,dy,dz); // face BCD
    float v1 = tetraVol(ax,ay,az, px,py,pz, cx,cy,cz, dx,dy,dz); // face ACD
    float v2 = tetraVol(ax,ay,az, bx,by,bz, px,py,pz, dx,dy,dz); // face ABD
    float v3 = tetraVol(ax,ay,az, bx,by,bz, cx,cy,cz, px,py,pz); // face ABC

    // P est à l'intérieur si tous les sous-volumes ont le même signe que vol
    // (équivalent : toutes les coordonnées barycentriques >= 0)
    if (vol > 0.0f)
        return v0 >= 0.0f && v1 >= 0.0f && v2 >= 0.0f && v3 >= 0.0f;
    else
        return v0 <= 0.0f && v1 <= 0.0f && v2 <= 0.0f && v3 <= 0.0f;
} 



// Champ de vue vertical de la caméra (visible seulement quand la carte est inclinée)
static constexpr float FOV_DEG = 45.0f;
// Mètres par pixel au niveau de zoom 0 (convention des tuiles web 256 px)
static constexpr double ZOOM0_RESOLUTION = 156543.03392804097;

MapWidget3D::MapWidget3D(QWidget* parent) : QOpenGLWidget(parent) {
    setMouseTracking(true);     // coordonnées de la souris même sans clic
    setCursor(Qt::OpenHandCursor);   // mode navigation par défaut

    // Sélection par rectangle : toute la logique est dans MapSelection (mapselection.cpp)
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
    connect(m_selection, &MapSelection::changed, this, &MapWidget3D::onSelectionChanged);
    connect(m_selection, &MapSelection::selectionChanged, this, &MapWidget3D::selectionChanged);

}

void MapWidget3D::CtDeleter::operator()(OGRCoordinateTransformation* ct) const
{
    OGRCoordinateTransformation::DestroyCT(ct);
}

MapWidget3D::~MapWidget3D() {
    if (!isValid()) return;           // contexte jamais créé : rien à libérer
    makeCurrent();
    for (GpuLayer& l : m_layers) freeLayer(l);
    freeMesh(m_outline);
    doneCurrent();
}

void MapWidget3D::initializeGL()
{
    if (!initializeOpenGLFunctions()) {
        qWarning() << "OpenGL 3.3 core indisponible :" << context()->format();
        return;
    }
    // glGetString peut renvoyer nullptr : l'envoyer tel quel dans std::cout bloque toute sortie suivante
    const auto* version = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    qDebug() << "GL:" << (version ? version : "inconnue");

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

    // Couches arrivées avant la création du contexte OpenGL (ex. couche de départ)
    for (GpuLayer& l : m_layers)
        if (!l.uploaded) upload(l);
}

// ---------------------------------------------------------------- couches

MapWidget3D::GpuLayer* MapWidget3D::find(geoback::LayerId id)
{
    for (GpuLayer& l : m_layers)
        if (l.id == id) return &l;
    return nullptr;
}

void MapWidget3D::addLayer(geoback::LayerId id){
    if (!m_backend || find(id)) return;

    GpuLayer layer;
    layer.id = id;

    try {
        m_projected[id] = m_backend->getVectorData(id); // on récup les data

        OGRSpatialReference srs;
        srs.importFromWkt(m_projected[id].crsWkt.c_str());
        int epsg = srs.GetEPSGGeogCS();
        if (epsg == 0) throw geoback::Error("EPSG inconnu");
        // on reprojette
        reproj_crs(id, ("EPSG:" + std::to_string(epsg)).c_str(), "EPSG:2154");

    } catch (const geoback::Error& e) {
        qWarning() << "Couche non affichable :" << e.what();
        return;
    }

    layer.data = &m_projected[id]; 

    // couleur
    static const float palette[][3] = {
        {0.30f, 0.30f, 0.80f}, {0.20f, 0.65f, 0.35f}, {0.85f, 0.40f, 0.20f},
        {0.60f, 0.30f, 0.70f}, {0.80f, 0.70f, 0.20f}};
    const float* c = palette[id % 5];
    std::copy(c, c + 3, layer.color);

    if (m_layers.empty()) setMapCrs(layer.data->crsWkt);   // la première couche fixe le système
    m_layers.push_back(layer);                    // la nouvelle couche est au-dessus des autres
    if (isValid()) {
        makeCurrent();
        upload(m_layers.back());
        doneCurrent();
    }
    if (m_layers.size() == 1) zoomToLayer(id);
    update();
}

void MapWidget3D::removeLayer(geoback::LayerId id)
{
    for (auto it = m_layers.begin(); it != m_layers.end(); ++it) {
        if (it->id != id) continue;
        if (isValid()) {
            makeCurrent();
            freeLayer(*it);
            doneCurrent();
        }
        m_layers.erase(it);
        m_selection->removeLayer(id);
        if (selectedLayer == id) { selectedLayer = geoback::InvalidLayerId; selectedId = -1; }
        if (m_identifiedLayer == id) clearIdentified();
        update();
        return;
    }
}

void MapWidget3D::setLayerVisible(geoback::LayerId id, bool visible)
{
    if (GpuLayer* l = find(id)) {
        l->visible = visible;
        update();
    }
}

void MapWidget3D::setIdentifyMode(bool enabled)
{
    m_identifyMode = enabled;
    // Interrogation : réticule ; sinon mode navigation : main ouverte
    setCursor(enabled || m_selection->isActive() ? Qt::CrossCursor : Qt::OpenHandCursor);
    // En quittant l'interrogation, la dernière entité interrogée n'est plus mise en évidence
    if (!enabled) clearIdentified();
}

void MapWidget3D::setLayerOrder(const std::vector<geoback::LayerId>& idsTopToBottom)
{
    // Le panneau va du dessus vers le dessous ; m_layers va du dessous vers le dessus
    std::vector<GpuLayer> sorted;
    for (auto it = idsTopToBottom.rbegin(); it != idsTopToBottom.rend(); ++it)
        if (GpuLayer* l = find(*it)) sorted.push_back(*l);   // les rasters (non dessinés) sont ignorés
    if (sorted.size() == m_layers.size()) {
        m_layers = std::move(sorted);
        update();
    }
}

void MapWidget3D::zoomToLayer(geoback::LayerId id)
{
    const GpuLayer* l = find(id);
    if (!l || !l->data) return;

    const double* e = l->data->extent;
    double w = e[2] - e[0];
    double h = e[3] - e[1];
    if (w <= 0.0) w = 1.0;           // couche d'un seul point
    if (h <= 0.0) h = 1.0;
    const double aspect = (width() > 0 && height() > 0)
                              ? static_cast<double>(width()) / height() : 1.0;
    if (w / h < aspect) w = h * aspect; else h = w / aspect;

    view.cx = (e[0] + e[2]) / 2.0;
    view.cy = (e[1] + e[3]) / 2.0;
    view.w = w * 1.05;               // petite marge autour de la couche
    view.h = h * 1.05;
    viewUpdated();
}

// ---------------------------------------------------------------- GPU

void MapWidget3D::upload(GpuLayer& l)
{
    if (!l.data) return;

    uploadMesh(l.polygons, l.data->polygons, GL_TRIANGLES);
    uploadMesh(l.lines,    l.data->lines,    GL_LINES);
    uploadMesh(l.points,   l.data->points,   GL_POINTS);
    l.uploaded = true;
}

void MapWidget3D::uploadMesh(GpuMesh& g, const geoback::Mesh& m, GLenum mode)
{
    if (m.empty() || m.vertices.empty()) return;

    // Un identifiant d'objet par sommet ; s'il en manque on complète avec 0
    std::vector<std::uint32_t> ids = m.featureIds;
    ids.resize(m.vertices.size() / 3, 0);

    glGenVertexArrays(1, &g.vao);
    glGenBuffers(1, &g.vboPos);
    glGenBuffers(1, &g.vboId);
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

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, m.indices.size() * sizeof(std::uint32_t),
                 m.indices.data(), GL_STATIC_DRAW);

    glBindVertexArray(0);

    g.indexCount = static_cast<GLsizei>(m.indices.size());
    g.mode = mode;
}

void MapWidget3D::freeLayer(GpuLayer& l)
{
    freeMesh(l.polygons);
    freeMesh(l.lines);
    freeMesh(l.points);
    l.uploaded = false;
}

void MapWidget3D::freeMesh(GpuMesh& g)
{
    if (g.vao) {
        glDeleteBuffers(1, &g.vboPos);
        glDeleteBuffers(1, &g.vboId);
        glDeleteBuffers(1, &g.ebo);
        glDeleteVertexArrays(1, &g.vao);
    }
    g = GpuMesh();
}

void MapWidget3D::drawMesh(const GpuMesh& g)
{
    if (!g.vao || g.indexCount == 0) return;
    glBindVertexArray(g.vao);
    glDrawElements(g.mode, g.indexCount, GL_UNSIGNED_INT, nullptr);
}

// ---------------------------------------------------------------- dessin

// Appel à chaque update
void MapWidget3D::paintGL() {
    glClearColor(0.1f, 0.1f, 0.15f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT);

    if (m_layers.empty() || !prog.isLinked()) return;

    prog.bind();
    prog.setUniformValue(uMvp, viewMatrix());
    glPointSize(6.0f);

    for (const GpuLayer& l : m_layers) {               // du dessous vers le dessus
        if (!l.visible || !l.data) continue;

        // Décalage calculé en double puis converti : précis même en Lambert 93
        glUniform3f(uOffset,
            static_cast<float>(l.data->origin[0] - view.cx),
            static_cast<float>(l.data->origin[1] - view.cy),
            static_cast<float>(l.data->origin[2]));
        glUniform3f(uColor, l.color[0], l.color[1], l.color[2]);
        glUniform1i(uSelectedId, l.id == selectedLayer ? selectedId : -1);
        glUniform1i(uIdentifiedId, l.id == m_identifiedLayer ? m_identifiedId : -1);

        drawMesh(l.polygons);
        drawMesh(l.lines);
        drawMesh(l.points);
    }
    glBindVertexArray(0);
    prog.release();

    drawIdentifiedOutline();     // par-dessus toutes les couches
}

void MapWidget3D::resizeGL(int w, int h) {
    if (h <= 0 || view.h <= 0.0) return;
    view.w = view.h * static_cast<double>(w) / static_cast<double>(h);
    emit viewChanged();
}

// ---------------------------------------------------------------- souris

void MapWidget3D::mousePressEvent(QMouseEvent* e) {
    // Gestion du clique gauche de la souris
    if (e->button() == Qt::LeftButton || e->button() == Qt::MiddleButton) {
        pressPos = e->localPos();
        lastPos = pressPos;
        if (!m_identifyMode && !m_selection->isActive()) setCursor(Qt::ClosedHandCursor);   // la carte est « saisie »
    }
    m_selection->onMousePress(e); 
}

void MapWidget3D::mouseReleaseEvent(QMouseEvent* e) {
    if (e->button() != Qt::LeftButton) return;
    if (m_selection->onMouseRelease(e)) return;                 // fin du rectangle de sélection
    if (!m_identifyMode && !m_selection->isActive()) setCursor(Qt::OpenHandCursor);         // la carte est relâchée
    QPointF pos = e->localPos();
    double dx = pos.x() - pressPos.x();
    double dy = pos.y() - pressPos.y();
    if (dx * dx + dy * dy < CLICK_THRESHOLD * CLICK_THRESHOLD) {
        Ray ray = screenToRay(pos.x(), pos.y());

        if (m_identifyMode) {
            clearIdentified();
            for (auto it = m_layers.rbegin(); it != m_layers.rend(); ++it) {
                if (!it->visible) continue;
                const int feature = featureAt(*it, ray);
                if (feature >= 0) {
                    setIdentified(it->id, feature);
                    emit featureIdentified(it->id, feature);
                    break;
                }
            }
            return;
        }

        // Sélection normale : même principe, rayon + triangle le plus proche
        selectedLayer = geoback::InvalidLayerId;
        selectedId = -1;
        for (auto it = m_layers.rbegin(); it != m_layers.rend(); ++it) {
            if (!it->visible) continue;
            const int f = polygonAt(*it, ray);   // ← version 3D
            if (f >= 0) { selectedLayer = it->id; selectedId = f; break; }
        }
        update();
    }
}

void MapWidget3D::mouseMoveEvent(QMouseEvent* e) {
    const QPointF pos = e->localPos();

    // Déplacement de la carte quand clic gauche + déplacé : le point saisi reste sous la souris
    // (fonctionne aussi carte tournée ou inclinée)
    const bool rectangleInProgress = m_selection->onMouseMove(e);   // rectangle de sélection en cours
    const bool dragLeft   = (e->buttons() & Qt::LeftButton) && !m_identifyMode && !m_selection->isActive();
    const bool dragMiddle = (e->buttons() & Qt::MiddleButton);                 // molette : déplacement aussi en mode sélection
    if (!rectangleInProgress && (dragLeft || dragMiddle)) {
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
}

void MapWidget3D::wheelEvent(QWheelEvent* e) {
    const double factor = std::pow(0.9985, static_cast<double>(e->angleDelta().y()));
    view.w *= factor;
    view.h *= factor;
    viewUpdated();
}

// ---------------------------------------------------------------- vue

QMatrix4x4 MapWidget3D::viewMatrix() const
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

bool MapWidget3D::screenToWorld(double mx, double my, double& wx, double& wy) const {
    // Pixel écran -> coordonnées réelles : on lance un rayon et on l'intersecte avec le plan z = 0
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
    if (t < 0.0) return false; // au-dessus de l'horizon

    wx = view.cx + n.x() + t * (static_cast<double>(f.x()) - n.x());
    wy = view.cy + n.y() + t * (static_cast<double>(f.y()) - n.y());
    return true;
}

void MapWidget3D::viewUpdated()
{
    update();
    emit viewChanged();
}

void MapWidget3D::setBearing(double degrees)
{
    degrees = std::fmod(degrees, 360.0);
    if (degrees < 0.0) degrees += 360.0;
    if (degrees == m_bearing) return;
    m_bearing = degrees;
    viewUpdated();
}

void MapWidget3D::setTilt(double degrees)
{
    degrees = std::clamp(degrees, MinTilt, MaxTilt);
    if (degrees == m_tilt) return;
    m_tilt = degrees;
    viewUpdated();
}

double MapWidget3D::zoomLevel() const
{
    if (width() <= 0 || view.w <= 0.0) return MinZoomLevel;
    const double metersPerPixel = view.w / width() * m_metersPerUnit;
    return std::clamp(std::log2(ZOOM0_RESOLUTION / metersPerPixel), MinZoomLevel, MaxZoomLevel);
}

void MapWidget3D::setZoomLevel(double level)
{
    if (width() <= 0 || height() <= 0) return;
    level = std::clamp(level, MinZoomLevel, MaxZoomLevel);
    if (std::abs(level - zoomLevel()) < 1e-9) return;
    const double metersPerPixel = ZOOM0_RESOLUTION / std::pow(2.0, level);
    view.w = metersPerPixel / m_metersPerUnit * width();
    view.h = view.w * height() / width();
    viewUpdated();
}

QGeoCoordinate MapWidget3D::center() const
{
    double lat, lon;
    if (!mapToGeo(view.cx, view.cy, lat, lon)) return {};
    return QGeoCoordinate(lat, lon);
}

void MapWidget3D::setCenter(const QGeoCoordinate& c)
{
    double x, y;
    if (!c.isValid() || !geoToMap(c.latitude(), c.longitude(), x, y)) return;
    view.cx = x;
    view.cy = y;
    viewUpdated();
}

QGeoCoordinate MapWidget3D::toCoordinate(const QPointF& pixel) const
{
    double x, y, lat, lon;
    if (!screenToWorld(pixel.x(), pixel.y(), x, y) || !mapToGeo(x, y, lat, lon)) return {};
    return QGeoCoordinate(lat, lon);
}

// ---------------------------------------------------------------- système de coordonnées

void MapWidget3D::setMapCrs(const std::string& wkt)
{
    m_toWgs84.reset();
    m_fromWgs84.reset();
    m_metersPerUnit = 111319.49079327357; // inconnu : on suppose des degrés lon/lat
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

bool MapWidget3D::mapToGeo(double x, double y, double& lat, double& lon) const
{
    if (m_toWgs84 && !m_toWgs84->Transform(1, &x, &y)) return false;
    lon = x;
    lat = y;
    return lat >= -90.0 && lat <= 90.0;
}

bool MapWidget3D::geoToMap(double lat, double lon, double& x, double& y) const
{
    x = lon;
    y = lat;
    return !m_fromWgs84 || m_fromWgs84->Transform(1, &x, &y);
}

int MapWidget3D::polygonAt(const GpuLayer& l, const Ray& ray) const {
    if (!l.data) return -1;
    const auto& verts   = l.data->polygons.vertices;
    const auto& indices = l.data->polygons.indices;
    const auto& featIds = l.data->polygons.featureIds;
    const float ox = static_cast<float>(l.data->origin[0]);
    const float oy = static_cast<float>(l.data->origin[1]);
    const float oz = static_cast<float>(l.data->origin[2]);

    float bestT = 1e30f;
    int bestFeature = -1;

    for (size_t i = 0; i + 2 < indices.size(); i += 3) {
        const auto i0 = indices[i], i1 = indices[i+1], i2 = indices[i+2];
        if (i2 * 3 + 2 >= verts.size() || i0 >= featIds.size()) continue;
        float t;
        if (rayTriangle(ray,
                        verts[i0*3]+ox, verts[i0*3+1]+oy, verts[i0*3+2]+oz,
                        verts[i1*3]+ox, verts[i1*3+1]+oy, verts[i1*3+2]+oz,
                        verts[i2*3]+ox, verts[i2*3+1]+oy, verts[i2*3+2]+oz,
                        t)) {
            if (t < bestT) { bestT = t; bestFeature = static_cast<int>(featIds[i0]); }
        }
    }
    return bestFeature;
}   

int MapWidget3D::featureAt(const GpuLayer& l, const Ray& ray) const {
    if (!l.data) return -1;

    const float ox = static_cast<float>(l.data->origin[0]);
    const float oy = static_cast<float>(l.data->origin[1]);
    const float oz = static_cast<float>(l.data->origin[2]);

    // --- Points : distance au rayon < seuil ---
    const auto& pts = l.data->points;
    constexpr float pointRadius = 3.0f;
    float bestDist = pointRadius;
    int bestFeature = -1;

    for (const std::uint32_t idx : pts.indices) {
        if (idx * 3 + 2 >= pts.vertices.size() || idx >= pts.featureIds.size()) continue;
        const float px = pts.vertices[idx*3]   + ox;
        const float py = pts.vertices[idx*3+1] + oy;
        const float pz = pts.vertices[idx*3+2] + oz;

        // Distance point-rayon
        const QVector3D toPoint{px - ray.origin.x(), py - ray.origin.y(), pz - ray.origin.z()};
        const float t = QVector3D::dotProduct(toPoint, ray.dir);
        if (t < 0.0f) continue;
        const float dist2 = QVector3D::dotProduct(toPoint, toPoint) - t * t;
        if (dist2 < bestDist * bestDist) {
            bestDist = std::sqrt(dist2);
            bestFeature = static_cast<int>(pts.featureIds[idx]);
        }
    }
    if (bestFeature >= 0) return bestFeature;

    // --- Lignes : distance au rayon < seuil ---
    const auto& lns = l.data->lines;
    constexpr float lineRadius = 2.0f;
    bestDist = lineRadius;
    bestFeature = -1;

    for (size_t i = 0; i + 1 < lns.indices.size(); i += 2) {
        const std::uint32_t ia = lns.indices[i], ib = lns.indices[i+1];
        if (ia * 3 + 2 >= lns.vertices.size() || ib * 3 + 2 >= lns.vertices.size() ||
            ia >= lns.featureIds.size()) continue;

        const QVector3D A{lns.vertices[ia*3]+ox, lns.vertices[ia*3+1]+oy, lns.vertices[ia*3+2]+oz};
        const QVector3D B{lns.vertices[ib*3]+ox, lns.vertices[ib*3+1]+oy, lns.vertices[ib*3+2]+oz};
        const QVector3D AB = B - A;

        // Distance segment-rayon (approx : distance point-rayon au point projeté du segment)
        // Projection du point le plus proche du rayon sur le segment
        const QVector3D d = ray.dir;
        const QVector3D o = ray.origin;
        // Approximation simple : tester les extrémités + point projeté
        auto distToRay = [&](const QVector3D& p) -> float {
            const QVector3D toP = p - o;
            const float t = qMax(0.0f, QVector3D::dotProduct(toP, d));
            const QVector3D closest = o + t * d;
            return (p - closest).length();
        };

        float dMin = distToRay(A);
        float dMid = distToRay((A + B) * 0.5f);
        float dMax = distToRay(B);
        float dSeg = std::min({dMin, dMid, dMax});

        if (dSeg < bestDist) {
            bestDist = dSeg;
            bestFeature = static_cast<int>(lns.featureIds[ia]);
        }
    }
    if (bestFeature >= 0) return bestFeature;

    // --- Polygones : Möller–Trumbore, triangle le plus proche ---
    const auto& verts   = l.data->polygons.vertices;
    const auto& indices = l.data->polygons.indices;
    const auto& featIds = l.data->polygons.featureIds;

    float bestT = 1e30f;
    bestFeature = -1;

    for (size_t i = 0; i + 2 < indices.size(); i += 3) {
        const auto i0 = indices[i], i1 = indices[i+1], i2 = indices[i+2];
        if (i2 * 3 + 2 >= verts.size() || i0 >= featIds.size()) continue;

        float t;
        if (rayTriangle(ray,
                        verts[i0*3]+ox,   verts[i0*3+1]+oy,   verts[i0*3+2]+oz,
                        verts[i1*3]+ox,   verts[i1*3+1]+oy,   verts[i1*3+2]+oz,
                        verts[i2*3]+ox,   verts[i2*3+1]+oy,   verts[i2*3+2]+oz,
                        t)) {
            if (t < bestT) { bestT = t; bestFeature = static_cast<int>(featIds[i0]); }
        }
    }
    return bestFeature;
}

// --- Gestion du CRS ---

// Reprojection des sommets du fichier
void MapWidget3D::reproj_crs(int id, const char* fromCRS, const char* toCRS) {
    if (fromCRS != toCRS){
        PJ_CONTEXT *ctx = proj_context_create();
        PJ *pipe = proj_create_crs_to_crs(ctx, fromCRS, toCRS, NULL);
        if (!pipe) { proj_context_destroy(ctx); return; }
        // Pour normaliser Lon/Lat -> Lat/Lon sinon on a la carte à l'envers
        PJ *pipeXY = proj_normalize_for_visualization(ctx, pipe);

        // Les "data" projettées (on les stocke à côté)
        auto& d = m_projected[id];

        // Projette (coordonnées réelles = vertex + origin)
        auto reproj = [&](std::vector<float>& v) {
            for (size_t i = 0; i + 2 < v.size(); i += 3) {
                double x = v[i]   + d.origin[0];
                double y = v[i+1] + d.origin[1];
                double z = v[i+2] + d.origin[2];
                PJ_COORD c = proj_coord(x, y, z, 0.0);
                c = proj_trans(pipeXY, PJ_FWD, c);
                v[i]   = (float)c.xyzt.x;
                v[i+1] = (float)c.xyzt.y;
                v[i+2] = (float)c.xyzt.z;
            }
        };

        reproj(d.polygons.vertices);
        reproj(d.lines.vertices);
        reproj(d.points.vertices);

        int epsgCode = atoi(toCRS + 5);  // keep numbers
        OGRSpatialReference outSrs;
        outSrs.importFromEPSG(epsgCode);
        char* wkt = nullptr;
        outSrs.exportToWkt(&wkt);
        d.crsWkt = wkt ? std::string(wkt) : ""; // convert in wkt
        CPLFree(wkt);

        // Recalcule extent
        double minX = 1e18, minY = 1e18, maxX = -1e18, maxY = -1e18;
        auto bbox = [&](const std::vector<float>& v) {
            for (size_t i = 0; i + 1 < v.size(); i += 3) {
                minX = std::min(minX, (double)v[i]);
                maxX = std::max(maxX, (double)v[i]);
                minY = std::min(minY, (double)v[i+1]);
                maxY = std::max(maxY, (double)v[i+1]);
            }
        };
        bbox(d.polygons.vertices);
        bbox(d.lines.vertices);
        bbox(d.points.vertices);

        // update origin, halfWidth, halfHeight, extent
        d.origin[0] = (minX + maxX) / 2.0;
        d.origin[1] = (minY + maxY) / 2.0;
        d.origin[2] = 0.0;
        d.halfWidth  = (float)((maxX - minX) / 2.0);
        d.halfHeight = (float)((maxY - minY) / 2.0);
        d.extent[0] = minX; d.extent[1] = minY;
        d.extent[2] = maxX; d.extent[3] = maxY;

        // Recentre les vertices (soustrait origin)
        auto recenter = [&](std::vector<float>& v) {
            for (size_t i = 0; i + 2 < v.size(); i += 3) {
                v[i]   -= (float)d.origin[0];
                v[i+1] -= (float)d.origin[1];
                v[i+2] -= (float)d.origin[2];
            }
        };
        recenter(d.polygons.vertices);
        recenter(d.lines.vertices);
        recenter(d.points.vertices);

        proj_destroy(pipe);
        proj_destroy(pipeXY); 
        proj_context_destroy(ctx);

    }
}   

// ---------------------------------------------------------------- entité interrogée

void MapWidget3D::setIdentified(geoback::LayerId layer, int featureId)
{
    m_identifiedLayer = layer;
    m_identifiedId = featureId;
    buildIdentifiedOutline();
    update();
}

void MapWidget3D::clearIdentified()
{
    if (m_identifiedLayer == geoback::InvalidLayerId && m_outlineVertices.empty()) return;
    m_identifiedLayer = geoback::InvalidLayerId;
    m_identifiedId = -1;
    m_outlineVertices.clear();
    m_outlineDirty = true;      // le tampon GPU sera vidé au prochain dessin
    update();
}

// Le backend ne fournit que des triangles : le contour d'un polygone est formé des arêtes
// qui n'appartiennent qu'à un seul de ses triangles (les arêtes internes sont partagées).
void MapWidget3D::buildIdentifiedOutline()
{
    m_outlineVertices.clear();
    m_outlineDirty = true;

    const GpuLayer* layer = find(m_identifiedLayer);
    if (!layer || !layer->data) return;
    const geoback::Mesh& m = layer->data->polygons;
    const auto& v = m.vertices;
    const auto& idx = m.indices;
    const auto& ids = m.featureIds;

    // Arête repérée par les 6 coordonnées (x,y,z) de ses deux extrémités
    // Triées dans un ordre canonique pour que (A,B) == (B,A)
    std::map<std::array<float, 6>, int> edges;
    for (size_t i = 0; i + 2 < idx.size(); i += 3) {
        const std::uint32_t first = idx[i];
        if (first >= ids.size() || static_cast<int>(ids[first]) != m_identifiedId) continue;
        for (int k = 0; k < 3; ++k) {
            const std::uint32_t a = idx[i + k], b = idx[i + (k + 1) % 3];
            if (3 * std::max(a, b) + 2 >= v.size()) continue;

            std::array<float, 6> key = {
                v[3*a], v[3*a+1], v[3*a+2],
                v[3*b], v[3*b+1], v[3*b+2]
            };
            // Ordre canonique : trier le triplet (x,y,z) de B devant celui de A
            if (std::tie(key[3], key[4], key[5]) < std::tie(key[0], key[1], key[2]))
                std::swap_ranges(key.begin(), key.begin() + 3, key.begin() + 3);
            ++edges[key];
        }
    }

    for (const auto& e : edges) {
        if (e.second != 1) continue;   // arête interne
        const auto& k = e.first;
        m_outlineVertices.insert(m_outlineVertices.end(),
                                 {k[0], k[1], k[2],  k[3], k[4], k[5]});
    }
}

void MapWidget3D::drawIdentifiedOutline()
{
    // on (re)crée le tampon du contour s'il a changé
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
    glUniform2f(uOlOffset,
                static_cast<float>(layer->data->origin[0] - view.cx),
                static_cast<float>(layer->data->origin[1] - view.cy));
    glUniform2f(uOlViewport, width() * dpr, height() * dpr);
    glUniform3f(uOlColor, 0.75f, 0.05f, 0.05f);        // rouge plus foncé
    glBindVertexArray(m_outline.vao);
    glLineWidth(2.0f);       // ignoré si le pilote ne gère que 1 px
    glDrawArrays(GL_LINES, 0, m_outline.indexCount);
    glLineWidth(1.0f);
    glBindVertexArray(0);
    outlineProg.release();
}

Ray MapWidget3D::screenToRay(double mx, double my) const {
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

    Ray r;
    r.origin = QVector3D(n.x(), n.y(), n.z()) + QVector3D(view.cx, view.cy, 0.0);
    r.dir = QVector3D(f.x(), f.y(), f.z()) - QVector3D(n.x(), n.y(), n.z());
    r.dir.normalize();
    return r;
}

void MapWidget3D::refresh()
{
    // Relancer l'upload de toutes les couches (après rechargement des données)
    if (!isValid()) return;
    makeCurrent();
    for (GpuLayer& l : m_layers) {
        freeMesh(l.polygons);
        freeMesh(l.lines);
        freeMesh(l.points);
        upload(l);
    }
    doneCurrent();
    update();
}
// ---------------------------------------------------------------- sélection par localisation
// La logique est dans MapSelection ; MapWidget ne fait que relayer et mettre à jour le GPU.

void MapWidget3D::setSelectionMode(bool on)
{
    m_selection->setActive(on);
    setCursor(on || m_identifyMode ? Qt::CrossCursor : Qt::OpenHandCursor);
}

bool MapWidget3D::selectionMode() const
{
    return m_selection->isActive();
}

void MapWidget3D::clearSelection()
{
    m_selection->clear();
}

// La sélection a changé : on met à jour la surbrillance
void MapWidget3D::onSelectionChanged()
{
    if (!m_backend) return;
    
    std::vector<std::pair<geoback::LayerId, bool>> state;
    for (const GpuLayer& l : m_layers) state.emplace_back(l.id, l.visible);
    const ViewState savedView = view;
    const double savedBearing = m_bearing;
    const double savedTilt = m_tilt;

    // on vide puis on recharge la couche dans l'interface
    for (const auto& s : state) removeLayer(s.first);
    for (const auto& s : state) {
        addLayer(s.first);
        setLayerVisible(s.first, s.second);
    }

    // addlayer() permet de recadrer la vue sur la première couche
    view = savedView;
    m_bearing = savedBearing;
    m_tilt = savedTilt;
    viewUpdated();
}
