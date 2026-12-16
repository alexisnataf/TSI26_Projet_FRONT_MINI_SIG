#include "mapwidget.h"
#include "layerstyle.h"
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

namespace {

struct Outline {
    GLuint vao = 0, vbo = 0, ebo = 0;
    GLsizei indexCount = 0;
};

struct StyleData {
    LayerStyle style;
    Outline outline;
    bool built = false;
    bool userStyle = false;   // false : style par défaut (contour noir 1 px des polygones seulement)
};

// Style d'une couche qui vient d'être ajoutée : couleur de la couche, contour noir 1 px
LayerStyle defaultStyle()
{
    LayerStyle s;
    s.fillEnabled   = false;
    s.strokeEnabled = true;
    s.stroke        = Qt::black;
    s.strokeWidth   = 1.0;
    return s;
}

// Clé = widget + identifiant de couche (plusieurs cartes pourraient coexister)
std::map<std::pair<const MapWidget*, geoback::LayerId>, StyleData> g_styles;

// Arêtes de bord d'un maillage de triangles : celles qui n'appartiennent qu'à un seul triangle
// (contour extérieur + trous). Le backend ne fournit pas le contour des polygones, on le déduit.
std::vector<std::uint32_t> boundaryEdges(const std::vector<std::uint32_t>& tri)
{
    std::map<std::pair<std::uint32_t, std::uint32_t>, int> count;
    for (std::size_t i = 0; i + 2 < tri.size(); i += 3) {
        for (int k = 0; k < 3; ++k) {
            std::uint32_t a = tri[i + k];
            std::uint32_t b = tri[i + (k + 1) % 3];
            if (a > b) std::swap(a, b);
            std::pair<std::uint32_t, std::uint32_t> edge(a, b);
            ++count[edge];
        }
    }
    std::vector<std::uint32_t> out;
    for (const auto& entry : count) {
        if (entry.second != 1) continue; // arête interne, partagée par 2 triangles
        out.push_back(entry.first.first);
        out.push_back(entry.first.second);
    }
    return out;
}

}

// Called by the symbology panel
void MapWidget::setLayerStyle(geoback::LayerId id, const LayerStyle& style)
{
    StyleData& sd = g_styles[{this, id}];
    sd.style = style;
    sd.userStyle = true;
    update();
}

bool MapWidget::layerStyle(geoback::LayerId id, LayerStyle* style) const
{
    auto it = g_styles.find({this, id});
    if (it == g_styles.end() || !it->second.userStyle) return false;
    *style = it->second.style;
    return true;
}

void MapWidget::resetLayerStyle(geoback::LayerId id)
{
    auto it = g_styles.find({this, id});
    if (it == g_styles.end()) return;
    it->second.style = defaultStyle();     // le contour déjà construit sur le GPU est gardé
    it->second.userStyle = false;
    update();
}

// Called by freeLayer() : le contour est lié aux sommets affichés, il doit être refait
// quand la couche est rechargée sur le GPU (changement de SCR...). Le style, lui, est gardé.
void MapWidget::freeLayerOutline(geoback::LayerId id)
{
    auto it = g_styles.find({this, id});
    if (it == g_styles.end()) return;
    Outline& o = it->second.outline;
    if (o.vao) {
        glDeleteBuffers(1, &o.vbo);
        glDeleteBuffers(1, &o.ebo);
        glDeleteVertexArrays(1, &o.vao);
    }
    o = Outline();
    it->second.built = false;
}

// Dessine une couche (appelée par paintGL à la place des trois drawMesh).
// Sans style choisi : couleur de la couche et contour noir 1 px autour des polygones.
void MapWidget::drawLayerStyled(const GpuLayer& l)
{
    auto it = g_styles.find({this, l.id});
    if (it == g_styles.end()) {
        StyleData sd;
        sd.style = defaultStyle();
        it = g_styles.emplace(std::make_pair(this, l.id), sd).first;
    }

    StyleData& sd = it->second;
    const LayerStyle& s = sd.style;
    const bool fill = s.fillEnabled;
    const bool stroke = s.strokeEnabled && s.strokeWidth > 0.0;

    // Le contour est construit au premier dessin (le contexte OpenGL est alors courant)
    if (stroke && !sd.built && l.data) {
        const std::vector<std::uint32_t> edges = boundaryEdges(l.data->polygons.indices);
        if (!edges.empty()) {
            glGenVertexArrays(1, &sd.outline.vao);
            glGenBuffers(1, &sd.outline.vbo);
            glGenBuffers(1, &sd.outline.ebo);
            glBindVertexArray(sd.outline.vao);
            glBindBuffer(GL_ARRAY_BUFFER, sd.outline.vbo);
            glBufferData(GL_ARRAY_BUFFER, l.data->polygons.vertices.size() * sizeof(float),
                         l.data->polygons.vertices.data(), GL_STATIC_DRAW);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
            glEnableVertexAttribArray(0);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sd.outline.ebo);
            glBufferData(GL_ELEMENT_ARRAY_BUFFER, edges.size() * sizeof(std::uint32_t),
                         edges.data(), GL_STATIC_DRAW);
            glBindVertexArray(0);
            sd.outline.indexCount = static_cast<GLsizei>(edges.size());
        }
        sd.built = true;
    }

    // nullptr = couleur par défaut de la couche
    auto setColor = [&](const QColor* c) {
        if (c) glUniform3f(uColor, c->redF(), c->greenF(), c->blueF());
        else glUniform3f(uColor, l.color[0], l.color[1], l.color[2]);
    };
    const int selId = l.id == selectedLayer ? selectedId : -1;
    const int idfId = l.id == m_identifiedLayer ? m_identifiedId : -1;

    // polygon filling
    setColor(fill ? &s.fill : nullptr);
    drawMesh(l.polygons);

    // polygon stroke
    if (stroke && sd.outline.vao && sd.outline.indexCount > 0) {
        glLineWidth(static_cast<float>(s.strokeWidth)); // ignoré si le pilote ne gère que 1 px
        glUniform1i(uSelectedId, -1);
        glUniform1i(uIdentifiedId, -1);
        setColor(&s.stroke);
        glBindVertexArray(sd.outline.vao);
        glDrawElements(GL_LINES, sd.outline.indexCount, GL_UNSIGNED_INT, nullptr);
        glUniform1i(uSelectedId, selId);
        glUniform1i(uIdentifiedId, idfId);
    }

    // defined of the lines stroke (le contour par défaut ne recolore pas les couches de lignes)
    setColor(stroke && sd.userStyle ? &s.stroke : nullptr);
    drawMesh(l.lines);
    glLineWidth(1.0f);

    // points part
    setColor(fill ? &s.fill : nullptr);
    drawMesh(l.points);
}
