#include "mapwidget.h"
#include <QOpenGLFunctions_3_3_Core> 

#include "geoback/layer_manager.h"
#include <gdal_priv.h>
#include <ogrsf_frmts.h> 
#include <QOpenGLShader>
#include <QOpenGLShaderProgram>

#include <QTimer>

#include <cstdint>
#include <filesystem>
#include <iostream>
#include <vector>

// --- Shaders ---
static const char* vs_src = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in uint aFeatureId;
uniform mat4 uMVP;
flat out uint vFeatureId;
void main() {
    vFeatureId = aFeatureId;
    gl_Position = uMVP * vec4(aPos.xy, 0.0, 1.0);
}
)";

static const char* fs_src = R"(
#version 330 core
flat in uint vFeatureId;
out vec4 FragColor;
uniform int uSelectedId;

void main() {
    if (int(vFeatureId) == uSelectedId)
        FragColor = vec4(1.0, 0.85, 0.2, 1.0);
    else
        FragColor = vec4(0.3, 0.3, 0.8, 1.0);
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

MapWidget::MapWidget(QWidget* parent) : QOpenGLWidget(parent) {}

MapWidget::~MapWidget() {
    makeCurrent();
    glDeleteBuffers(1, &vboPos);
    glDeleteBuffers(1, &vboId);
    glDeleteBuffers(1, &ebo);
    glDeleteVertexArrays(1, &vao);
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

    uMVP = prog.uniformLocation("uMVP");
    uSelectedId = prog.uniformLocation("uSelectedId");

    GDALAllRegister();

    if (!layerPath.empty()) {
        uploadLayer(layerPath);
    }
}

//séparation de la construction des shaders et de l'ajout des couches parce que pas possible de tout réinitialiser

bool MapWidget::uploadLayer(const std::string& path)
{
    indexCount = 0;

    const geoback::LayerId id = manager.importLayer(path);
    layer = &manager.getVectorData(id);

    const auto& verts = layer->polygons.vertices;
    const auto& idx = layer->polygons.indices;
    const auto& featureIds = layer->polygons.featureIds;

    if (verts.empty() || idx.empty() || featureIds.empty()) {
        qWarning() << "La couche ne contient pas de polygones à afficher :"
                   << QString::fromStdString(path);
        return false;
    }

    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vboPos);
    glGenBuffers(1, &vboId);
    glGenBuffers(1, &ebo);

    glBindVertexArray(vao);

    glBindBuffer(GL_ARRAY_BUFFER, vboPos);
    glBufferData(GL_ARRAY_BUFFER,
                 verts.size() * sizeof(float),
                 verts.data(),
                 GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    glEnableVertexAttribArray(0);

    glBindBuffer(GL_ARRAY_BUFFER, vboId);
    glBufferData(GL_ARRAY_BUFFER,
                 featureIds.size() * sizeof(std::uint32_t),
                 featureIds.data(),
                 GL_STATIC_DRAW);
    glVertexAttribIPointer(1, 1, GL_UNSIGNED_INT, sizeof(std::uint32_t), nullptr);
    glEnableVertexAttribArray(1);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                 idx.size() * sizeof(std::uint32_t),
                 idx.data(),
                 GL_STATIC_DRAW);

    glBindVertexArray(0);

    indexCount = static_cast<GLsizei>(idx.size());

    const float extentWidth =
        static_cast<float>(layer->extent[2] - layer->extent[0]);
    const float extentHeight =
        static_cast<float>(layer->extent[3] - layer->extent[1]);

    if (extentWidth <= 0.0f || extentHeight <= 0.0f) {
        qWarning() << "L'étendue de la couche est invalide :"
                   << QString::fromStdString(path);
        indexCount = 0;
        return false;
    }

    const float aspect =
        width() > 0 && height() > 0
            ? static_cast<float>(width()) / static_cast<float>(height())
            : 1.0f;

    float viewWidth = extentWidth;
    float viewHeight = extentHeight;

    if (viewWidth / viewHeight < aspect) {
        viewWidth = viewHeight * aspect;
    } else {
        viewHeight = viewWidth / aspect;
    }

    view.cx = static_cast<float>((layer->extent[0] + layer->extent[2]) / 2.0);
    view.cy = static_cast<float>((layer->extent[1] + layer->extent[3]) / 2.0);
    view.w = viewWidth;
    view.h = viewHeight;

    return true;
}

void MapWidget::reinitializeGL(std::string newPath)
{
    layerPath = newPath;
    selectedId = -1;

    // Si Qt n'a pas encore créé le contexte, initializeGL() chargera layerPath.
    if (!context()) {
        update();
        return;
    }

    makeCurrent();

    glDeleteBuffers(1, &vboPos);
    glDeleteBuffers(1, &vboId);
    glDeleteBuffers(1, &ebo);
    glDeleteVertexArrays(1, &vao);

    vboPos = 0;
    vboId = 0;
    ebo = 0;
    vao = 0;
    indexCount = 0;

    if (prog.isLinked()) {
        uploadLayer(layerPath);
    } else {
        qWarning() << "Impossible de charger la couche : le programme OpenGL n'est pas lié.";
    }

    doneCurrent();
    update();
}

// Appel à chaque update
void MapWidget::paintGL() {
    glClearColor(0.1f, 0.1f, 0.15f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT);

    // cas où le layer est vide
    if (indexCount == 0 || !prog.isLinked()) return;

    prog.bind();

    // Initalisation de la matrice mvp
    float mvp[16] = {
        2.f / view.w,  0.f,           0.f,    0.f,
        0.f,           2.f / view.h,  0.f,    0.f,
        0.f,           0.f,          -1.f,    0.f,
        -2.f * view.cx / view.w, -2.f * view.cy / view.h, -0.5f, 1.f
    };
    glUniformMatrix4fv(uMVP, 1, GL_FALSE, mvp);
    glUniform1i(uSelectedId, selectedId);

    glBindVertexArray(vao);
    glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, nullptr);
    prog.release();
}

void MapWidget::resizeGL(int w, int h) {
    if (h <= 0 || view.h <= 0.f) return;
    float aspect = static_cast<float>(w) / static_cast<float>(h);
    view.w = view.h * aspect;
}

void MapWidget::mousePressEvent(QMouseEvent* e) {
    // Gestion du clique gauche de la souris
    if (e->button() == Qt::LeftButton) {
        pressPos = e->localPos();
        lastPos = pressPos;
    }
}

void MapWidget::mouseReleaseEvent(QMouseEvent* e) {
    // Récupération de l'ID du polygon cliqué
    if (e->button() != Qt::LeftButton) return;
    QPointF pos = e->localPos();
    double dx = pos.x() - pressPos.x();
    double dy = pos.y() - pressPos.y();
    if (dx * dx + dy * dy < CLICK_THRESHOLD * CLICK_THRESHOLD) {
        float wx, wy;
        screenToWorld(pos.x(), pos.y(), wx, wy); // reprojection
        selectedId = getPolygonIdAt(wx, wy);
        update(); 
    }
}

void MapWidget::mouseMoveEvent(QMouseEvent* e) {
    // Déplacement de la carte quand clic gauche + déplacé
    if (e->buttons() & Qt::LeftButton) {
        QPointF pos = e->localPos();
        view.cx -= (float)(pos.x() - lastPos.x()) * view.w / width();
        view.cy += (float)(pos.y() - lastPos.y()) * view.h / height();
        update();
    }
    lastPos = e->localPos();
}

void MapWidget::wheelEvent(QWheelEvent* e) {
    float factor = std::pow(0.9985f, static_cast<float>(e->angleDelta().y()));
    view.w *= factor;
    view.h *= factor;
    update();
}

// --- Gestion pour le clique ---

void MapWidget::screenToWorld(double mx, double my, float& wx, float& wy) const {
    // Reprojection pour obtenir les vraies coordonées
    float ndcX = (float)(2.0 * mx / width() - 1.0);
    float ndcY = (float)(1.0 - 2.0 * my / height());
    wx = view.cx + ndcX * (view.w * 0.5f);
    wy = view.cy + ndcY * (view.h * 0.5f);
}

int MapWidget::getPolygonIdAt(float wx, float wy) const {
    // Récupération du polygon sélectionné
    if (!layer) return -1;
    const auto& verts   = layer->polygons.vertices;
    const auto& indices = layer->polygons.indices;
    const auto& featIds = layer->polygons.featureIds;

    for (size_t i = 0; i + 2 < indices.size(); i += 3) {
        auto i0 = indices[i], i1 = indices[i+1], i2 = indices[i+2];
        float ax = verts[i0*3], ay = verts[i0*3+1];
        float bx = verts[i1*3], by = verts[i1*3+1];
        float cx = verts[i2*3], cy = verts[i2*3+1];
        if (pointInTriangle(wx, wy, ax, ay, bx, by, cx, cy))
            return (int)featIds[i0];
    }
    return -1;
}

void MapWidget::zoomToExtent(double minX, double minY, double maxX, double maxY)
{
    if (maxX < minX || maxY < minY) return;

    float w = static_cast<float>(maxX - minX);
    float h = static_cast<float>(maxY - minY);

    // emprise nulle (un seul point, une ligne horizontale ou verticale)
    if (w <= 0.f && h <= 0.f) { w = 1.f; h = 1.f; }
    else if (w <= 0.f)        w = h;
    else if (h <= 0.f)        h = w;

    // le zoom plus petit encore de zoom
    w *= 0.2f;
    h *= 0.2f;

    // on garde le rapport largeur/hauteur de la fenêtre
    const float aspect = width() > 0 && height() > 0
                             ? static_cast<float>(width()) / static_cast<float>(height())
                             : 1.0f;
    if (w / h < aspect) w = h * aspect;
    else                h = w / aspect;

    view.cx = static_cast<float>((minX + maxX) / 2.0);
    view.cy = static_cast<float>((minY + maxY) / 2.0);
    view.w = w;
    view.h = h;
    update();   // redessine la carte
}

void MapWidget::zoomToLayer()
{
    if (!layer) return;   // aucune couche chargée
    zoomToExtent(layer->extent[0], layer->extent[1], layer->extent[2], layer->extent[3]);
}
void MapWidget::setLayerPath(const std::string& layer_path) {
    layerPath = layer_path;
}
void MapWidget::centerOnLayer()
{
    if (!layer) return;
    view.cx = static_cast<float>((layer->extent[0] + layer->extent[2]) / 2.0);
    view.cy = static_cast<float>((layer->extent[1] + layer->extent[3]) / 2.0);
    update();
}
