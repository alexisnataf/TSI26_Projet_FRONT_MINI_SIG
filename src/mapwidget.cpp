#include "mapwidget.h"
#include "rasterutils.h"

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

#include <algorithm>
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
uniform vec3 uColor;
void main() {
    if (int(vFeatureId) == uSelectedId)
        FragColor = vec4(1.0, 0.85, 0.2, 1.0);
    else
        FragColor = vec4(uColor, 1.0);
}
)";

// Shaders des rasters : un quadrilatère texturé, placé avec la même matrice de vue que les vecteurs
static const char* rvs_src = R"(
#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aUV;
uniform vec2 uOffset;
uniform mat4 uMvp;
out vec2 vUV;
void main() {
    vUV = aUV;
    gl_Position = uMvp * vec4(aPos + uOffset, 0.0, 1.0);
}
)";

static const char* rfs_src = R"(
#version 330 core
in vec2 vUV;
out vec4 FragColor;
uniform sampler2D uTex;
void main() {
    FragColor = texture(uTex, vUV);
}
)";

static bool buildProgram(QOpenGLShaderProgram& p, const char* vs, const char* fs)
{
    if (!p.addShaderFromSourceCode(QOpenGLShader::Vertex, vs)) {
        qWarning() << "VS ERROR:" << p.log();
        return false;
    }
    if (!p.addShaderFromSourceCode(QOpenGLShader::Fragment, fs)) {
        qWarning() << "FS ERROR:" << p.log();
        return false;
    }
    if (!p.link()) {
        qWarning() << "LINK ERROR:" << p.log();
        return false;
    }
    return true;
}

// Pour savoir si le point cliqué est dedans ou en dehors
static bool pointInTriangle(float px, float py,
                            float ax, float ay,
                            float bx, float by,
                            float cx, float cy) {
    float d1 = (px - bx) * (ay - by) - (ax - bx) * (py - by);
    float d2 = (px - cx) * (by - cy) - (bx - cx) * (py - cy);
    float d3 = (px - ax) * (cy - ay) - (cx - ax) * (py - ay);
    bool hasNeg = (d1 < 0.0f) || (d2 < 0.0f) || (d3 < 0.0f);
    bool hasPos = (d1 > 0.0f) || (d2 > 0.0f) || (d3 > 0.0f);
    return !(hasNeg && hasPos);
}

// Champ de vue vertical de la caméra (visible seulement quand la carte est inclinée)
static constexpr float FOV_DEG = 45.0f;
// Mètres par pixel au niveau de zoom 0 (convention des tuiles web 256 px)
static constexpr double ZOOM0_RESOLUTION = 156543.03392804097;

MapWidget::MapWidget(QWidget* parent) : QOpenGLWidget(parent)
{
    setMouseTracking(true);     // coordonnées de la souris même sans clic
}

void MapWidget::CtDeleter::operator()(OGRCoordinateTransformation* ct) const
{
    OGRCoordinateTransformation::DestroyCT(ct);
}

MapWidget::~MapWidget() {
    if (!isValid()) return;           // contexte jamais créé : rien à libérer
    makeCurrent();
    for (GpuLayer& l : m_layers) freeLayer(l);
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

    if (!buildProgram(prog, vs_src, fs_src)) return;

    uOffset     = prog.uniformLocation("uOffset");
    uMvp        = prog.uniformLocation("uMvp");
    uSelectedId = prog.uniformLocation("uSelectedId");
    uColor      = prog.uniformLocation("uColor");

    if (buildProgram(rprog, rvs_src, rfs_src)) {
        rOffset = rprog.uniformLocation("uOffset");
        rMvp    = rprog.uniformLocation("uMvp");
        rTex    = rprog.uniformLocation("uTex");
    }

    // Couches arrivées avant la création du contexte OpenGL (ex. couche de départ)
    for (GpuLayer& l : m_layers)
        if (!l.uploaded) upload(l);
}

// ---------------------------------------------------------------- couches

MapWidget::GpuLayer* MapWidget::find(geoback::LayerId id)
{
    for (GpuLayer& l : m_layers)
        if (l.id == id) return &l;
    return nullptr;
}

void MapWidget::addLayer(geoback::LayerId id){
    if (!m_backend || find(id)) return;

    GpuLayer layer;
    layer.id = id;

    try {
        const geoback::LayerInfo info = m_backend->getLayerInfo(id);

        if (info.kind == geoback::LayerKind::Raster) {
            // Image : on calcule où la poser (4 coins en Lambert 93) ; la texture est créée à l'envoi au GPU
            if (!prepareRaster(layer, m_backend->getRasterData(id))) return;
        } else {
            m_projected[id] = m_backend->getVectorData(id); // on récup les data

            OGRSpatialReference srs;
            srs.importFromWkt(m_projected[id].crsWkt.c_str());
            int epsg = srs.GetEPSGGeogCS();
            if (epsg == 0) throw geoback::Error("EPSG inconnu");
            // on reprojette
            reproj_crs(id, ("EPSG:" + std::to_string(epsg)).c_str(), "EPSG:2154");

            layer.data = &m_projected[id];
            std::copy(layer.data->extent, layer.data->extent + 4, layer.extent);
        }
    } catch (const geoback::Error& e) {
        qWarning() << "Couche non affichable :" << e.what();
        return;
    }

    // couleur (utilisée par les vecteurs)
    static const float palette[][3] = {
        {0.30f, 0.30f, 0.80f}, {0.20f, 0.65f, 0.35f}, {0.85f, 0.40f, 0.20f},
        {0.60f, 0.30f, 0.70f}, {0.80f, 0.70f, 0.20f}};
    const float* c = palette[id % 5];
    std::copy(c, c + 3, layer.color);

    // la première couche fixe le système de la carte (un raster est toujours converti en Lambert 93)
    if (m_layers.empty())
        setMapCrs(layer.isRaster ? rasterutils::lambert93Wkt() : layer.data->crsWkt);
    m_layers.push_back(layer);                    // la nouvelle couche est au-dessus des autres
    if (isValid()) {
        makeCurrent();
        upload(m_layers.back());
        doneCurrent();
    }
    if (m_layers.size() == 1) zoomToLayer(id);
    update();
}

void MapWidget::removeLayer(geoback::LayerId id)
{
    for (auto it = m_layers.begin(); it != m_layers.end(); ++it) {
        if (it->id != id) continue;
        if (isValid()) {
            makeCurrent();
            freeLayer(*it);
            doneCurrent();
        }
        m_layers.erase(it);
        if (selectedLayer == id) { selectedLayer = geoback::InvalidLayerId; selectedId = -1; }
        update();
        return;
    }
}

void MapWidget::setLayerVisible(geoback::LayerId id, bool visible)
{
    if (GpuLayer* l = find(id)) {
        l->visible = visible;
        update();
    }
}

void MapWidget::setLayerOrder(const std::vector<geoback::LayerId>& idsTopToBottom)
{
    // Le panneau va du dessus vers le dessous ; m_layers va du dessous vers le dessus.
    // Une couche affichée mais absente du panneau reste en bas, dans son ordre actuel.
    std::vector<GpuLayer> sorted;
    for (const GpuLayer& l : m_layers)
        if (std::find(idsTopToBottom.begin(), idsTopToBottom.end(), l.id) == idsTopToBottom.end())
            sorted.push_back(l);
    for (auto it = idsTopToBottom.rbegin(); it != idsTopToBottom.rend(); ++it)
        if (GpuLayer* l = find(*it)) sorted.push_back(*l);

    m_layers = std::move(sorted);
    update();
}

void MapWidget::zoomToLayer(geoback::LayerId id)
{
    const GpuLayer* l = find(id);
    if (!l) return;

    const double* e = l->extent;     // emprise en Lambert 93, vecteur ou raster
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

void MapWidget::upload(GpuLayer& l)
{
    if (l.isRaster) {
        uploadRaster(l);
    } else if (l.data) {
        uploadMesh(l.polygons, l.data->polygons, GL_TRIANGLES);
        uploadMesh(l.lines,    l.data->lines,    GL_LINES);
        uploadMesh(l.points,   l.data->points,   GL_POINTS);
    } else {
        return;
    }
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

void MapWidget::freeLayer(GpuLayer& l)
{
    freeMesh(l.polygons);
    freeMesh(l.lines);
    freeMesh(l.points);
    freeRaster(l);
    l.uploaded = false;
}

void MapWidget::freeMesh(GpuMesh& g)
{
    if (g.vao) {
        glDeleteBuffers(1, &g.vboPos);
        glDeleteBuffers(1, &g.vboId);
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

// ---------------------------------------------------------------- rasters

// Où poser l'image : on lit son emprise, puis on convertit ses 4 coins en Lambert 93.
// (On reprojette les coins, pas les pixels : un raster en degrés devient un trapèze.)
bool MapWidget::prepareRaster(GpuLayer& l, const geoback::RasterData& r)
{
    if (std::abs(r.row_rotation) > 1e-12 || std::abs(r.column_rotation) > 1e-12)
        qWarning() << "Raster avec rotation : la rotation est ignorée, l'image sera mal placée";

    rasterutils::Corners c;
    if (!rasterutils::toLambert93(rasterutils::rasterExtent(r), r.crsWkt, c)) {
        qWarning() << "Raster non affichable : conversion de ses coordonnées en Lambert 93 impossible";
        return false;
    }

    double minX = c.x[0], maxX = c.x[0], minY = c.y[0], maxY = c.y[0];
    for (int i = 0; i < 4; ++i) {
        l.corners[i][0] = c.x[i];
        l.corners[i][1] = c.y[i];
        minX = std::min(minX, c.x[i]);  maxX = std::max(maxX, c.x[i]);
        minY = std::min(minY, c.y[i]);  maxY = std::max(maxY, c.y[i]);
    }
    l.extent[0] = minX; l.extent[1] = minY; l.extent[2] = maxX; l.extent[3] = maxY;
    l.origin[0] = (minX + maxX) / 2.0;
    l.origin[1] = (minY + maxY) / 2.0;

    l.isRaster = true;
    l.raster = &r;
    return true;
}

// Envoi de l'image à la carte graphique : une texture (les pixels) + un quadrilatère (l'emplacement).
void MapWidget::uploadRaster(GpuLayer& l)
{
    if (!l.raster) return;
    const geoback::RasterData& r = *l.raster;

    GLint maxTex = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTex);
    if (r.width > maxTex || r.height > maxTex) {
        qWarning() << "Raster trop grand pour la carte graphique :" << r.width << "x" << r.height
                   << "(maximum" << maxTex << ")";
        return;
    }

    std::vector<std::uint8_t> rgba;                  // float du backend -> 4 octets par pixel
    if (!rasterutils::toRgba8(r, rgba)) {
        qWarning() << "Raster vide ou incohérent :" << r.width << "x" << r.height;
        return;
    }

    glGenTextures(1, &l.texture);
    glBindTexture(GL_TEXTURE_2D, l.texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, r.width, r.height, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    glGenerateMipmap(GL_TEXTURE_2D);                 // copies réduites : pas de scintillement au dézoom
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);   // interpolé, pas de gros carrés
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);

    // Positions relatives au centre de l'emprise (précision des float), avec les coordonnées de texture :
    // le haut-gauche de l'image vaut (0, 0) car la 1re ligne de pixels est le haut.
    auto rel = [&](int corner, int axis) {
        return static_cast<float>(l.corners[corner][axis] - l.origin[axis]);
    };
    const float quad[16] = {
        rel(0, 0), rel(0, 1), 0.f, 0.f,     // haut-gauche
        rel(2, 0), rel(2, 1), 0.f, 1.f,     // bas-gauche
        rel(1, 0), rel(1, 1), 1.f, 0.f,     // haut-droite
        rel(3, 0), rel(3, 1), 1.f, 1.f};    // bas-droite

    glGenVertexArrays(1, &l.rvao);
    glGenBuffers(1, &l.rvbo);
    glBindVertexArray(l.rvao);
    glBindBuffer(GL_ARRAY_BUFFER, l.rvbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                          reinterpret_cast<void*>(2 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
}

void MapWidget::drawRaster(const GpuLayer& l, const QMatrix4x4& mvp)
{
    if (!l.texture || !l.rvao || !rprog.isLinked()) return;

    rprog.bind();
    rprog.setUniformValue(rMvp, mvp);
    // Décalage calculé en double puis converti : précis même en Lambert 93
    glUniform2f(rOffset,
                static_cast<float>(l.origin[0] - view.cx),
                static_cast<float>(l.origin[1] - view.cy));
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, l.texture);
    glUniform1i(rTex, 0);
    glBindVertexArray(l.rvao);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);           // deux triangles = le quadrilatère
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    rprog.release();
}

void MapWidget::freeRaster(GpuLayer& l)
{
    if (l.texture) { glDeleteTextures(1, &l.texture); l.texture = 0; }
    if (l.rvao) {
        glDeleteBuffers(1, &l.rvbo);
        glDeleteVertexArrays(1, &l.rvao);
        l.rvao = l.rvbo = 0;
    }
}

// ---------------------------------------------------------------- dessin

// Appel à chaque update
void MapWidget::paintGL() {
    glClearColor(0.1f, 0.1f, 0.15f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT);

    if (m_layers.empty()) return;

    glEnable(GL_BLEND);                              // un pixel transparent laisse voir la couche du dessous
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glPointSize(6.0f);

    const QMatrix4x4 mvp = viewMatrix();

    for (const GpuLayer& l : m_layers) {               // du dessous vers le dessus
        if (!l.visible) continue;

        if (l.isRaster) {
            drawRaster(l, mvp);
            continue;
        }
        if (!l.data || !prog.isLinked()) continue;

        prog.bind();
        prog.setUniformValue(uMvp, mvp);
        // Décalage calculé en double puis converti : précis même en Lambert 93
        glUniform2f(uOffset,
                    static_cast<float>(l.data->origin[0] - view.cx),
                    static_cast<float>(l.data->origin[1] - view.cy));
        glUniform3f(uColor, l.color[0], l.color[1], l.color[2]);
        glUniform1i(uSelectedId, l.id == selectedLayer ? selectedId : -1);

        drawMesh(l.polygons);
        drawMesh(l.lines);
        drawMesh(l.points);
        glBindVertexArray(0);
        prog.release();
    }
}

void MapWidget::resizeGL(int w, int h) {
    if (h <= 0 || view.h <= 0.0) return;
    view.w = view.h * static_cast<double>(w) / static_cast<double>(h);
    emit viewChanged();
}

// ---------------------------------------------------------------- souris

void MapWidget::mousePressEvent(QMouseEvent* e) {
    // Gestion du clique gauche de la souris
    if (e->button() == Qt::LeftButton) {
        pressPos = e->localPos();
        lastPos = pressPos;
    }
}

void MapWidget::mouseReleaseEvent(QMouseEvent* e) {
    // Sélection de l'objet cliqué, en commençant par la couche du dessus
    if (e->button() != Qt::LeftButton) return;
    QPointF pos = e->localPos();
    double dx = pos.x() - pressPos.x();
    double dy = pos.y() - pressPos.y();
    if (dx * dx + dy * dy < CLICK_THRESHOLD * CLICK_THRESHOLD) {
        double wx, wy;
        if (!screenToWorld(pos.x(), pos.y(), wx, wy)) return;

        selectedLayer = geoback::InvalidLayerId;
        selectedId = -1;
        for (auto it = m_layers.rbegin(); it != m_layers.rend(); ++it) {
            if (!it->visible) continue;
            const int f = polygonAt(*it, wx, wy);
            if (f >= 0) { selectedLayer = it->id; selectedId = f; break; }
        }
        update();
    }
}

void MapWidget::mouseMoveEvent(QMouseEvent* e) {
    const QPointF pos = e->localPos();

    // Déplacement de la carte quand clic gauche + déplacé : le point saisi reste sous la souris
    // (fonctionne aussi carte tournée ou inclinée)
    if (e->buttons() & Qt::LeftButton) {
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

int MapWidget::polygonAt(const GpuLayer& l, double wx, double wy) const {
    // Numéro de l'objet de la couche sous le point (coordonnées réelles), -1 si aucun
    if (!l.data) return -1;
    const auto& verts   = l.data->polygons.vertices;
    const auto& indices = l.data->polygons.indices;
    const auto& featIds = l.data->polygons.featureIds;

    // Les sommets de la couche sont relatifs à son origine
    const float px = static_cast<float>(wx - l.data->origin[0]);
    const float py = static_cast<float>(wy - l.data->origin[1]);

    for (size_t i = 0; i + 2 < indices.size(); i += 3) {
        auto i0 = indices[i], i1 = indices[i+1], i2 = indices[i+2];
        float ax = verts[i0*3], ay = verts[i0*3+1];
        float bx = verts[i1*3], by = verts[i1*3+1];
        float cx = verts[i2*3], cy = verts[i2*3+1];
        if (pointInTriangle(px, py, ax, ay, bx, by, cx, cy))
            return i0 < featIds.size() ? static_cast<int>(featIds[i0]) : 0;
    }
    return -1;
}   

// --- Gestion du CRS ---

// Reprojection des sommets du fichier
void MapWidget::reproj_crs(int id, const char* fromCRS, const char* toCRS) {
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

        int epsgCode = atoi(toCRS + 5);  // on garde que les chiffres
        OGRSpatialReference outSrs;
        outSrs.importFromEPSG(epsgCode);
        char* wkt = nullptr;
        outSrs.exportToWkt(&wkt);
        d.crsWkt = wkt ? std::string(wkt) : ""; // crsWkt ne prend que sous la forme wkt donc on convertit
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

        // Met à jour origin, halfWidth, halfHeight, extent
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
