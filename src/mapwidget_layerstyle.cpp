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
};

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
    g_styles[{this, id}].style = style;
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
// Sans style choisi : dessin habituel, rien ne change.
void MapWidget::drawLayerStyled(const GpuLayer& l)
{
    auto it = g_styles.find({this, l.id});
    if (it == g_styles.end()) {
        glUniform3f(uColor, l.color[0], l.color[1], l.color[2]);
        drawMesh(l.polygons);
        drawMesh(l.lines);
        drawMesh(l.points);
        return;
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

    // 2) contour des polygones (sans surbrillance : la sélection colore le remplissage).
    // Attention : notre VAO maison n'a que l'attribut 0 (position) ; les attributs 1/2
    // (id d'objet, sélection) restent à leur valeur par défaut (0), d'où uSelectedId/
    // uIdentifiedId forcés à -1 pendant ce tracé pour ne jamais les faire correspondre.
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

    // 3) lignes : couleur du contour si activé, sinon couleur par défaut
    setColor(stroke ? &s.stroke : nullptr);
    drawMesh(l.lines);
    glLineWidth(1.0f);

    // 4) points
    setColor(fill ? &s.fill : nullptr);
    drawMesh(l.points);
}

