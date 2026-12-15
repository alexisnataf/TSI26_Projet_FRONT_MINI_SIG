#include "mapselection.h"

#include <QMouseEvent>
#include <QRubberBand>
#include <QWidget>

#include <algorithm>

// ---------------------------------------------------------------- géométrie
// Tests d'intersection avec un rectangle, en coordonnées locales de la couche.
namespace {

struct Box { double x0, y0, x1, y1; };

bool inBox(double x, double y, const Box& b) {
    return x >= b.x0 && x <= b.x1 && y >= b.y0 && y <= b.y1;
}

// Le segment AB coupe le rectangle (Liang-Barsky)
bool segmentHitsBox(double ax, double ay, double bx, double by, const Box& b) {
    double t0 = 0.0, t1 = 1.0;
    const double dx = bx - ax, dy = by - ay;
    auto clip = [&](double p, double q) {
        if (p == 0.0) return q >= 0.0;
        const double t = q / p;
        if (p < 0.0) { if (t > t1) return false; if (t > t0) t0 = t; }
        else         { if (t < t0) return false; if (t < t1) t1 = t; }
        return true;
    };
    return clip(-dx, ax - b.x0) && clip(dx, b.x1 - ax)
        && clip(-dy, ay - b.y0) && clip(dy, b.y1 - ay);
}

bool inTriangle(double px, double py,
                double ax, double ay, double bx, double by, double cx, double cy) {
    auto sign = [](double x1, double y1, double x2, double y2, double x3, double y3) {
        return (x1 - x3) * (y2 - y3) - (x2 - x3) * (y1 - y3);
    };
    const double d1 = sign(px, py, ax, ay, bx, by);
    const double d2 = sign(px, py, bx, by, cx, cy);
    const double d3 = sign(px, py, cx, cy, ax, ay);
    const bool neg = (d1 < 0) || (d2 < 0) || (d3 < 0);
    const bool pos = (d1 > 0) || (d2 > 0) || (d3 > 0);
    return !(neg && pos);
}

// Le triangle ABC recouvre le rectangle
bool triangleHitsBox(double ax, double ay, double bx, double by, double cx, double cy, const Box& b) {
    if (inBox(ax, ay, b) || inBox(bx, by, b) || inBox(cx, cy, b)) return true;
    if (segmentHitsBox(ax, ay, bx, by, b) || segmentHitsBox(bx, by, cx, cy, b)
        || segmentHitsBox(cx, cy, ax, ay, b)) return true;
    // rectangle entièrement à l'intérieur du triangle
    return inTriangle(b.x0, b.y0, ax, ay, bx, by, cx, cy);
}

constexpr int kClickThresholdSq = 5 * 5;   // en dessous : simple clic, pas un rectangle

} // namespace

// ---------------------------------------------------------------- MapSelection

MapSelection::MapSelection(QWidget* canvas)
    : QObject(canvas), m_canvas(canvas)
{
    m_rubber = new QRubberBand(QRubberBand::Rectangle, canvas);
    m_rubber->hide();
}

void MapSelection::setActive(bool on)
{
    m_active = on;
    if (!on) {
        m_dragging = false;
        m_rubber->hide();
    }
}

bool MapSelection::onMousePress(QMouseEvent* e)
{
    if (!m_active || e->button() != Qt::LeftButton) return false;
    m_dragging = true;
    m_origin = e->pos();
    m_rubber->setGeometry(QRect(m_origin, QSize()));
    m_rubber->show();
    return true;
}

bool MapSelection::onMouseMove(QMouseEvent* e)
{
    if (!m_dragging) return false;
    m_rubber->setGeometry(QRect(m_origin, e->pos()).normalized());
    return true;
}

bool MapSelection::onMouseRelease(QMouseEvent* e)
{
    if (!m_dragging || e->button() != Qt::LeftButton) return false;
    m_dragging = false;
    m_rubber->hide();

    const QPoint d = e->pos() - m_origin;
    if (d.x() * d.x() + d.y() * d.y() < kClickThresholdSq) {
        clear();                                   // simple clic : on efface la sélection
        return true;
    }
    if (!m_screenToWorld || !m_layers) return true;

    const QRect r = QRect(m_origin, e->pos()).normalized();
    // Les 4 coins du rectangle écran en coordonnées réelles ; on prend leur emprise. Si la carte
    // est tournée, l'emprise englobe le rectangle (un peu plus large que ce qui est dessiné).
    const QPoint corners[4] = {r.topLeft(), r.topRight(), r.bottomLeft(), r.bottomRight()};
    double x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    for (int i = 0; i < 4; ++i) {
        double wx, wy;
        if (!m_screenToWorld(corners[i].x(), corners[i].y(), wx, wy))
            return true;                                // coin hors de la carte : on ignore
        if (i == 0) { x0 = x1 = wx; y0 = y1 = wy; }
        else { x0 = std::min(x0, wx); x1 = std::max(x1, wx); y0 = std::min(y0, wy); y1 = std::max(y1, wy); }
    }
    select(m_layers(), x0, y0, x1, y1);
    return true;
}

void MapSelection::clear()
{
    m_selected.clear();
    emit changed();
    emit selectionChanged(0);
}

void MapSelection::replaceRows(geoback::LayerId id, std::size_t rowCount,
                               const std::vector<std::size_t>& rows)
{
    std::vector<char> flags(rowCount, 0);
    for (const std::size_t row : rows) {
        if (row < flags.size()) flags[row] = 1;
    }

    const int count = static_cast<int>(std::count(flags.begin(), flags.end(), char(1)));
    m_selected.clear();
    if (count > 0) m_selected.emplace(id, std::move(flags));
    emit changed();
    emit selectionChanged(count);
}

// Inverts the selection of the visible layers : the selected features become unselected and vice versa
void MapSelection::invert()
{
    if (!m_layers) return;

    for (const LayerInput& in : m_layers()) {
        if (!in.data || !in.visible) continue;
        std::vector<char>& flags = m_selected[in.id];
        flags.resize(in.data->table.rows.size(), 0);
        for (char& f : flags) f = !f; // 0 becomes 1, 1 becomes 0
    }

    // Count the selected features in all layers
    int total = 0;
    for (const auto& entry : m_selected)
        total += static_cast<int>(std::count(entry.second.begin(), entry.second.end(), char(1)));

    emit changed();
    emit selectionChanged(total);
}

void MapSelection::removeLayer(geoback::LayerId id)
{
    m_selected.erase(id);
}

void MapSelection::select(const std::vector<LayerInput>& layers,
                          double x0, double y0, double x1, double y1)
{
    m_selected.clear();
    int total = 0;

    for (const LayerInput& in : layers) {
        if (!in.data || !in.visible) continue;
        const geoback::VectorData& d = *in.data;

        std::vector<char> flags(d.table.rows.size(), 0);
        auto mark = [&flags](std::uint32_t fid) { if (fid < flags.size()) flags[fid] = 1; };

        // Les sommets de la couche sont relatifs à son origine
        const Box box{x0 - d.origin[0], y0 - d.origin[1], x1 - d.origin[0], y1 - d.origin[1]};
        auto X = [](const geoback::Mesh& m, std::uint32_t i) { return static_cast<double>(m.vertices[3 * i]); };
        auto Y = [](const geoback::Mesh& m, std::uint32_t i) { return static_cast<double>(m.vertices[3 * i + 1]); };

        const auto& pts = d.points;
        for (std::uint32_t i : pts.indices)
            if (i < pts.featureIds.size() && inBox(X(pts, i), Y(pts, i), box))
                mark(pts.featureIds[i]);

        const auto& lines = d.lines;
        for (size_t k = 0; k + 1 < lines.indices.size(); k += 2) {
            const std::uint32_t a = lines.indices[k], b = lines.indices[k + 1];
            if (a < lines.featureIds.size()
                && segmentHitsBox(X(lines, a), Y(lines, a), X(lines, b), Y(lines, b), box))
                mark(lines.featureIds[a]);
        }

        const auto& poly = d.polygons;
        for (size_t k = 0; k + 2 < poly.indices.size(); k += 3) {
            const std::uint32_t a = poly.indices[k], b = poly.indices[k + 1], c = poly.indices[k + 2];
            if (a >= poly.featureIds.size()) continue;
            const std::uint32_t fid = poly.featureIds[a];
            if (fid < flags.size() && flags[fid]) continue;   // déjà sélectionné
            if (triangleHitsBox(X(poly, a), Y(poly, a), X(poly, b), Y(poly, b),
                                X(poly, c), Y(poly, c), box))
                mark(fid);
        }

        const int count = static_cast<int>(std::count(flags.begin(), flags.end(), char(1)));
        if (count > 0) {
            total += count;
            m_selected[in.id] = std::move(flags);
        }
    }

    emit changed();
    emit selectionChanged(total);
}

std::vector<std::uint8_t> MapSelection::vertexFlags(geoback::LayerId id, const geoback::Mesh& mesh) const
{
    std::vector<std::uint8_t> flags(mesh.vertices.size() / 3, 0);
    const auto it = m_selected.find(id);
    if (it == m_selected.end()) return flags;

    const std::vector<char>& sel = it->second;
    for (size_t v = 0; v < flags.size() && v < mesh.featureIds.size(); ++v) {
        const std::uint32_t f = mesh.featureIds[v];
        if (f < sel.size() && sel[f]) flags[v] = 1;
    }
    return flags;
}

std::map<geoback::LayerId, std::vector<int>> MapSelection::selectedRows() const
{
    std::map<geoback::LayerId, std::vector<int>> rows;
    for (const auto& [id, flags] : m_selected) {
        for (size_t i = 0; i < flags.size(); ++i)
            if (flags[i]) rows[id].push_back(static_cast<int>(i));
    }
    return rows;
}
