#include "rasterlayers.h"

#include <QDebug>
#include <QOpenGLShader>

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "rasterutils.h"

namespace {
// Grille de reprojection d'un raster : kGrid x kGrid cases, 2 triangles chacune (x, y, u, v par sommet)
constexpr int kGrid = 32;
constexpr int kMeshFloats = kGrid * kGrid * 6 * 4;
}

// Un quadrilatère texturé. Même principe que les vecteurs : les sommets sont relatifs à un point
// proche (uOffset est calculé en double côté processeur), puis la matrice de la carte est appliquée,
// donc rotation, inclinaison et zoom s'appliquent aux rasters comme au reste.
static const char* vs_src = R"(
#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aUv;
uniform vec2 uOffset;
uniform mat4 uMvp;
out vec2 vUv;
void main() {
    vUv = aUv;
    gl_Position = uMvp * vec4(aPos + uOffset, 0.0, 1.0);
}
)";

static const char* fs_src = R"(
#version 330 core
in vec2 vUv;
out vec4 FragColor;
uniform sampler2D uTex;
void main() {
    FragColor = texture(uTex, vUv);
}
)";

RasterLayers::RasterLayers(QOpenGLWidget* owner)
    : m_owner(owner), m_targetWkt(rasterutils::lambert93Wkt()) {}

bool RasterLayers::contextReady() const
{
    return m_glReady && m_owner && m_owner->isValid();
}

RasterLayers::Entry* RasterLayers::find(geoback::LayerId id)
{
    for (Entry& e : m_entries)
        if (e.id == id) return &e;
    return nullptr;
}

const RasterLayers::Entry* RasterLayers::find(geoback::LayerId id) const
{
    for (const Entry& e : m_entries)
        if (e.id == id) return &e;
    return nullptr;
}

bool RasterLayers::has(geoback::LayerId id) const { return find(id) != nullptr; }

bool RasterLayers::extent(geoback::LayerId id, double out[4]) const
{
    const Entry* e = find(id);
    if (!e) return false;
    std::copy(e->extent, e->extent + 4, out);
    return true;
}

bool RasterLayers::totalExtent(double out[4]) const
{
    if (m_entries.empty()) return false;
    std::copy(m_entries.front().extent, m_entries.front().extent + 4, out);
    for (const Entry& e : m_entries) {
        out[0] = std::min(out[0], e.extent[0]);  out[1] = std::min(out[1], e.extent[1]);
        out[2] = std::max(out[2], e.extent[2]);  out[3] = std::max(out[3], e.extent[3]);
    }
    return true;
}

bool RasterLayers::setTargetCrs(const std::string& wkt, QString* error)
{
    // 1) Tous les rasters sont recalculés à part : si un seul échoue, rien ne change
    std::vector<Entry> prepared = m_entries;
    for (Entry& e : prepared) {
        if (!prepare(e, wkt)) {
            if (error) *error = QStringLiteral("Raster %1 : reprojection impossible").arg(e.id);
            return false;
        }
    }

    // 2) Bascule : nouvelles positions ; les textures ne changent pas, seuls les sommets sont renvoyés
    m_targetWkt = wkt;
    for (std::size_t i = 0; i < m_entries.size(); ++i) {
        Entry& e = m_entries[i];
        e.grid = prepared[i].grid;
        std::copy(prepared[i].extent, prepared[i].extent + 4, e.extent);
        e.origin[0] = prepared[i].origin[0];
        e.origin[1] = prepared[i].origin[1];
    }
    if (contextReady()) {
        m_owner->makeCurrent();
        for (const Entry& e : m_entries) {
            if (!e.uploaded || !e.vbo) continue;
            const std::vector<float> mesh = fillMesh(e);
            glBindBuffer(GL_ARRAY_BUFFER, e.vbo);
            glBufferSubData(GL_ARRAY_BUFFER, 0, mesh.size() * sizeof(float), mesh.data());
        }
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        m_owner->doneCurrent();
    }
    return true;
}

// ---------------------------------------------------------------- cycle de vie OpenGL

void RasterLayers::initializeGL()
{
    if (!initializeOpenGLFunctions()) {
        qWarning() << "Rasters : OpenGL 3.3 core indisponible";
        return;
    }
    if (!m_prog.addShaderFromSourceCode(QOpenGLShader::Vertex, vs_src) ||
        !m_prog.addShaderFromSourceCode(QOpenGLShader::Fragment, fs_src) ||
        !m_prog.link()) {
        qWarning() << "Rasters : shader invalide :" << m_prog.log();
        return;
    }
    m_uMvp    = m_prog.uniformLocation("uMvp");
    m_uOffset = m_prog.uniformLocation("uOffset");
    m_uTex    = m_prog.uniformLocation("uTex");
    m_glReady = true;

    // Rasters arrivés avant la création du contexte OpenGL
    for (Entry& e : m_entries)
        if (!e.uploaded) upload(e);
}

void RasterLayers::releaseGL()
{
    if (!m_glReady) return;
    for (Entry& e : m_entries) freeEntry(e);
    m_prog.removeAllShaders();
    m_glReady = false;
}

// ---------------------------------------------------------------- couches

bool RasterLayers::add(geoback::LayerId id, const geoback::RasterData& data)
{
    if (find(id)) return true;

    Entry e;
    e.id = id;
    e.data = &data;
    if (!prepare(e, m_targetWkt)) return false;

    m_entries.push_back(e);                      // le nouveau raster est au-dessus des autres rasters
    if (contextReady()) {
        m_owner->makeCurrent();
        upload(m_entries.back());
        m_owner->doneCurrent();
    }
    return true;
}

bool RasterLayers::remove(geoback::LayerId id)
{
    for (auto it = m_entries.begin(); it != m_entries.end(); ++it) {
        if (it->id != id) continue;
        if (contextReady()) {
            m_owner->makeCurrent();
            freeEntry(*it);
            m_owner->doneCurrent();
        }
        m_entries.erase(it);
        return true;
    }
    return false;
}

bool RasterLayers::replaceData(geoback::LayerId id, const geoback::RasterData& data)
{
    Entry* e = find(id);
    if (!e) return false;

    Entry next = *e;                             // emprise calculée à part : l'ancienne reste si échec
    next.data = &data;
    next.vao = next.vbo = next.tex = 0;
    next.uploaded = false;
    if (!prepare(next, m_targetWkt)) return false;

    if (contextReady()) {
        m_owner->makeCurrent();
        freeEntry(*e);
        *e = next;
        upload(*e);
        m_owner->doneCurrent();
    } else {
        *e = next;                               // envoyé au GPU à l'initialisation du contexte
    }
    return true;
}

bool RasterLayers::setVisible(geoback::LayerId id, bool visible)
{
    Entry* e = find(id);
    if (!e) return false;
    e->visible = visible;
    return true;
}

void RasterLayers::setOrder(const std::vector<geoback::LayerId>& idsTopToBottom)
{
    if (m_entries.size() < 2) return;

    // Le panneau va du dessus vers le dessous ; m_entries va du dessous vers le dessus
    std::vector<Entry> sorted;
    for (auto it = idsTopToBottom.rbegin(); it != idsTopToBottom.rend(); ++it) {
        const Entry* e = find(*it);
        if (!e) continue;
        const bool already = std::any_of(sorted.begin(), sorted.end(),
                                         [&](const Entry& s) { return s.id == e->id; });
        if (!already) sorted.push_back(*e);
    }
    // Un raster absent de la liste reste tout en bas plutôt que de perdre le changement d'ordre
    for (const Entry& e : m_entries) {
        const bool listed = std::any_of(sorted.begin(), sorted.end(),
                                        [&](const Entry& s) { return s.id == e.id; });
        if (!listed) sorted.insert(sorted.begin(), e);
    }
    m_entries = std::move(sorted);
}

// Emprise du raster dans le système de la carte : on reprojette une grille de points de l'image
// (comme le fond OSM). L'image est posée sur cette grille : un raster en degrés, par exemple,
// devient en Lambert 93 une surface légèrement courbée, et l'intérieur reste bien calé.
bool RasterLayers::prepare(Entry& e, const std::string& targetWkt) const
{
    const geoback::RasterData& r = *e.data;

    double ext[4];
    if (!rasterutils::rasterExtent(r, ext)) {
        qWarning() << "Raster sans emprise exploitable, couche" << e.id;
        return false;
    }

    constexpr int n = kGrid + 1;
    std::vector<double> xs(n * n), ys(n * n);
    for (int j = 0; j < n; ++j) {                       // j = 0 : haut de l'image
        for (int i = 0; i < n; ++i) {
            xs[j * n + i] = ext[0] + (ext[2] - ext[0]) * i / kGrid;
            ys[j * n + i] = ext[3] - (ext[3] - ext[1]) * j / kGrid;
        }
    }
    if (!rasterutils::toCrs(r.crsWkt, targetWkt, xs.data(), ys.data(), n * n)) {
        qWarning() << "Raster impossible à reprojeter dans le système de la carte, couche" << e.id;
        return false;
    }

    double minX = xs[0], maxX = xs[0], minY = ys[0], maxY = ys[0];
    e.grid.resize(2 * n * n);
    for (int k = 0; k < n * n; ++k) {
        if (!std::isfinite(xs[k]) || !std::isfinite(ys[k])) {
            qWarning() << "Raster hors du domaine de validité du système de la carte, couche" << e.id;
            return false;
        }
        e.grid[2 * k] = xs[k];
        e.grid[2 * k + 1] = ys[k];
        minX = std::min(minX, xs[k]);  maxX = std::max(maxX, xs[k]);
        minY = std::min(minY, ys[k]);  maxY = std::max(maxY, ys[k]);
    }
    e.extent[0] = minX;  e.extent[1] = minY;
    e.extent[2] = maxX;  e.extent[3] = maxY;
    e.origin[0] = (minX + maxX) / 2.0;
    e.origin[1] = (minY + maxY) / 2.0;
    return true;
}

// ---------------------------------------------------------------- GPU

void RasterLayers::upload(Entry& e)
{
    const geoback::RasterData& r = *e.data;
    if (r.width <= 0 || r.height <= 0) return;

    GLint maxTex = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTex);
    if (r.width > maxTex || r.height > maxTex) {
        qWarning() << "Raster trop grand pour cette carte graphique :" << r.width << "x" << r.height
                   << "(max" << maxTex << "), couche" << e.id;
        return;
    }

    const std::vector<std::uint8_t> rgba = rasterutils::toRgba8(r);
    if (rgba.empty()) {
        qWarning() << "Raster illisible (bandes manquantes ou incohérentes), couche" << e.id;
        return;
    }

    glGenTextures(1, &e.tex);
    glBindTexture(GL_TEXTURE_2D, e.tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, r.width, r.height, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    glGenerateMipmap(GL_TEXTURE_2D);                    // évite le scintillement quand on dézoome
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);

    const std::vector<float> mesh = fillMesh(e);

    glGenVertexArrays(1, &e.vao);
    glGenBuffers(1, &e.vbo);
    glBindVertexArray(e.vao);
    glBindBuffer(GL_ARRAY_BUFFER, e.vbo);
    glBufferData(GL_ARRAY_BUFFER, mesh.size() * sizeof(float), mesh.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                          reinterpret_cast<void*>(2 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);

    e.uploaded = true;
}

// Sommets relatifs au centre de l'emprise (précis même avec des coordonnées en Lambert 93).
// La première ligne de pixels est le HAUT de l'image : v = 0 en haut.
std::vector<float> RasterLayers::fillMesh(const Entry& e) const
{
    constexpr int n = kGrid + 1;
    std::vector<float> out;
    out.reserve(kMeshFloats);
    auto vertex = [&](int i, int j) {
        const int k = j * n + i;
        out.push_back(static_cast<float>(e.grid[2 * k] - e.origin[0]));
        out.push_back(static_cast<float>(e.grid[2 * k + 1] - e.origin[1]));
        out.push_back(static_cast<float>(i) / kGrid);   // u
        out.push_back(static_cast<float>(j) / kGrid);   // v (0 en haut)
    };
    for (int j = 0; j < kGrid; ++j) {
        for (int i = 0; i < kGrid; ++i) {               // deux triangles par case
            vertex(i, j);     vertex(i + 1, j);     vertex(i, j + 1);
            vertex(i + 1, j); vertex(i + 1, j + 1); vertex(i, j + 1);
        }
    }
    return out;
}

void RasterLayers::freeEntry(Entry& e)
{
    if (e.tex) glDeleteTextures(1, &e.tex);
    if (e.vbo) glDeleteBuffers(1, &e.vbo);
    if (e.vao) glDeleteVertexArrays(1, &e.vao);
    e.tex = e.vbo = e.vao = 0;
    e.uploaded = false;
}

void RasterLayers::draw(const QMatrix4x4& mvp, double viewCx, double viewCy)
{
    drawEntries(mvp, viewCx, viewCy, geoback::InvalidLayerId);
}

void RasterLayers::drawLayer(const QMatrix4x4& mvp, double viewCx, double viewCy, geoback::LayerId id)
{
    if (id == geoback::InvalidLayerId) return;
    drawEntries(mvp, viewCx, viewCy, id);
}

void RasterLayers::drawEntries(const QMatrix4x4& mvp, double viewCx, double viewCy, geoback::LayerId onlyId)
{
    if (!m_glReady || m_entries.empty() || !m_prog.isLinked()) return;
    if (onlyId != geoback::InvalidLayerId) {
        const Entry* e = find(onlyId);
        if (!e || !e->visible || !e->uploaded) return;
    }

    // On rétablit l'état OpenGL d'origine à la fin : la suite du dessin (vecteurs) n'attend pas de transparence
    const GLboolean wasBlend = glIsEnabled(GL_BLEND);
    glEnable(GL_BLEND);                                  // pixels transparents (alpha, sans-donnée)
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    m_prog.bind();
    m_prog.setUniformValue(m_uMvp, mvp);
    glActiveTexture(GL_TEXTURE0);
    glUniform1i(m_uTex, 0);

    for (const Entry& e : m_entries) {                   // du dessous vers le dessus
        if (!e.visible || !e.uploaded) continue;
        if (onlyId != geoback::InvalidLayerId && e.id != onlyId) continue;
        glUniform2f(m_uOffset,
                    static_cast<float>(e.origin[0] - viewCx),
                    static_cast<float>(e.origin[1] - viewCy));
        glBindTexture(GL_TEXTURE_2D, e.tex);
        glBindVertexArray(e.vao);
        glDrawArrays(GL_TRIANGLES, 0, kMeshFloats / 4);
    }

    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    m_prog.release();
    if (!wasBlend) glDisable(GL_BLEND);
}
