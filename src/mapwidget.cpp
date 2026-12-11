#include "mapwidget.h"

#include <QDebug>
#include <QOpenGLShader>
#include "mapselection.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

// --- Shaders ---
// Les sommets du backend sont recentrés sur l'origine de leur couche : le décalage
// (origine de la couche - centre de la vue) est calculé en double côté CPU (uOffset).
static const char* vs_src = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in uint aFeatureId;
layout(location = 2) in uint aSel;
uniform vec2 uOffset;
uniform vec2 uScale;
flat out uint vFeatureId;
flat out uint vSel;
void main() {
    vFeatureId = aFeatureId;
    vSel = aSel;
    gl_Position = vec4((aPos.xy + uOffset) * uScale, 0.0, 1.0);
}
)";

static const char* fs_src = R"(
#version 330 core
flat in uint vFeatureId;
flat in uint vSel;
out vec4 FragColor;
uniform int uSelectedId;
uniform vec3 uColor;
void main() {
    if (vSel != 0u || int(vFeatureId) == uSelectedId)
        FragColor = vec4(1.0, 0.85, 0.2, 1.0);
    else
        FragColor = vec4(uColor, 1.0);
}
)";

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


MapWidget::MapWidget(QWidget* parent) : QOpenGLWidget(parent) {
    // La sélection par rectangle est entièrement gérée par MapSelection
    m_selection = new MapSelection(this);
    m_selection->setScreenToWorld([this](double mx, double my, double& wx, double& wy) {
        screenToWorld(mx, my, wx, wy);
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

MapWidget::~MapWidget() {
    if (!isValid()) return;           // contexte jamais créé : rien à libérer
    makeCurrent();
    for (GpuLayer& l : m_layers) freeLayer(l);
    doneCurrent();
}

void MapWidget::initializeGL()
{
    initializeOpenGLFunctions();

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
    uScale      = prog.uniformLocation("uScale");
    uSelectedId = prog.uniformLocation("uSelectedId");
    uColor      = prog.uniformLocation("uColor");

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

void MapWidget::addLayer(geoback::LayerId id)
{
    if (!m_backend || find(id)) return;

    GpuLayer layer;
    layer.id = id;
    try {
        layer.data = &m_backend->getVectorData(id);
    } catch (const geoback::Error& e) {
        qWarning() << "Couche non affichable :" << e.what();
        return;
    }

    // Une couleur par couche, pour les distinguer (la symbologie pourra la remplacer)
    static const float palette[][3] = {
        {0.30f, 0.30f, 0.80f}, {0.20f, 0.65f, 0.35f}, {0.85f, 0.40f, 0.20f},
        {0.60f, 0.30f, 0.70f}, {0.80f, 0.70f, 0.20f}};
    const float* c = palette[id % 5];
    std::copy(c, c + 3, layer.color);

    m_layers.push_back(layer);                    // la nouvelle couche est au-dessus des autres
    if (isValid()) {
        makeCurrent();
        upload(m_layers.back());
        doneCurrent();
    }
    if (m_layers.size() == 1) zoomToLayer(id);    // première couche : on cadre dessus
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
        m_selection->removeLayer(id);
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
    update();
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
    glClear(GL_COLOR_BUFFER_BIT);

    if (m_layers.empty() || !prog.isLinked()) return;

    prog.bind();
    glUniform2f(uScale, static_cast<float>(2.0 / view.w), static_cast<float>(2.0 / view.h));
    glPointSize(6.0f);

    for (const GpuLayer& l : m_layers) {               // du dessous vers le dessus
        if (!l.visible || !l.data) continue;

        // Décalage calculé en double puis converti : précis même en Lambert 93
        glUniform2f(uOffset,
                    static_cast<float>(l.data->origin[0] - view.cx),
                    static_cast<float>(l.data->origin[1] - view.cy));
        glUniform3f(uColor, l.color[0], l.color[1], l.color[2]);
        glUniform1i(uSelectedId, l.id == selectedLayer ? selectedId : -1);

        drawMesh(l.polygons);
        drawMesh(l.lines);
        drawMesh(l.points);
    }
    glBindVertexArray(0);
    prog.release();
}

void MapWidget::resizeGL(int w, int h) {
    if (h <= 0 || view.h <= 0.0) return;
    view.w = view.h * static_cast<double>(w) / static_cast<double>(h);
}

// ---------------------------------------------------------------- souris

void MapWidget::mousePressEvent(QMouseEvent* e) {
    // Clic gauche (ou molette, pour déplacer la carte en mode sélection)
    if (e->button() == Qt::LeftButton || e->button() == Qt::MiddleButton) {
        pressPos = e->localPos();
        lastPos = pressPos;
    }
    m_selection->onMousePress(e);       // mode sélection : début du rectangle
}

void MapWidget::mouseReleaseEvent(QMouseEvent* e) {
    if (e->button() != Qt::LeftButton) return;
    if (m_selection->onMouseRelease(e)) return;   // fin du rectangle de sélection

    // Sélection de l'objet cliqué, en commençant par la couche du dessus
    QPointF pos = e->localPos();
    double dx = pos.x() - pressPos.x();
    double dy = pos.y() - pressPos.y();
    if (dx * dx + dy * dy < CLICK_THRESHOLD * CLICK_THRESHOLD) {
        double wx, wy;
        screenToWorld(pos.x(), pos.y(), wx, wy);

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
    if (!m_selection->onMouseMove(e)) {       // rectangle de sélection en cours : pas de déplacement
        // Déplacement : clic gauche (hors mode sélection) ou clic molette
        const bool pan = (e->buttons() & Qt::MiddleButton)
                      || ((e->buttons() & Qt::LeftButton) && !m_selection->isActive());
        if (pan) {
            QPointF pos = e->localPos();
            view.cx -= (pos.x() - lastPos.x()) * view.w / width();
            view.cy += (pos.y() - lastPos.y()) * view.h / height();
            update();
        }
    }
    lastPos = e->localPos();
}

void MapWidget::wheelEvent(QWheelEvent* e) {
    const double factor = std::pow(0.9985, static_cast<double>(e->angleDelta().y()));
    view.w *= factor;
    view.h *= factor;
    update();
}

void MapWidget::screenToWorld(double mx, double my, double& wx, double& wy) const {
    // Pixel écran -> coordonnées réelles
    const double ndcX = 2.0 * mx / width() - 1.0;
    const double ndcY = 1.0 - 2.0 * my / height();
    wx = view.cx + ndcX * (view.w * 0.5);
    wy = view.cy + ndcY * (view.h * 0.5);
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


// ---------------------------------------------------------------- sélection par localisation
// La logique est dans MapSelection ; MapWidget ne fait que relayer et mettre à jour le GPU.

void MapWidget::setSelectionMode(bool on)
{
    m_selection->setActive(on);
    setCursor(on ? Qt::CrossCursor : Qt::ArrowCursor);
}

bool MapWidget::selectionMode() const
{
    return m_selection->isActive();
}

void MapWidget::clearSelection()
{
    m_selection->clear();
}

// La sélection a changé : on met à jour la surbrillance
void MapWidget::onSelectionChanged()
{
    selectedLayer = geoback::InvalidLayerId;   // la surbrillance du clic simple est remplacée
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