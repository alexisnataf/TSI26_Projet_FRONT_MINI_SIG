#include "fluxrefresher.h"

#include "crs.h"
#include "mapwidget.h"
#include "rasterutils.h"

#include <QDebug>
#include <QFutureWatcher>
#include <QSize>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>
#include <cmath>

namespace {
constexpr int kDelayMs = 400;      // pause après le dernier mouvement avant de recharger
constexpr int kMaxSide = 4096;     // taille maximale de l'image demandée (côté le plus long)
}

FluxRefresher::FluxRefresher(MapWidget* map, QObject* parent)
    : QObject(parent), m_map(map)
{
    m_timer.setSingleShot(true);
    m_timer.setInterval(kDelayMs);
    connect(&m_timer, &QTimer::timeout, this, &FluxRefresher::refreshAll);
    connect(m_map, &MapWidget::viewChanged, this, &FluxRefresher::scheduleRefresh);
    connect(m_map, &MapWidget::viewCrsChanged, this, &FluxRefresher::scheduleRefresh);
}

FluxRefresher::~FluxRefresher()
{
    // Les téléchargements en cours finissent seuls : leur résultat est simplement ignoré
    for (auto& entry : m_layers)
        if (entry.second.watcher) entry.second.watcher->disconnect(this);
}

void FluxRefresher::addLayer(geoback::LayerId id, bool wmts, const std::string& url,
                             const std::string& layer)
{
    Entry& e = m_layers[id];
    e.base.wmts = wmts;
    e.base.url = url;
    e.base.layer = layer;
    start(id);                       // image nette tout de suite (l'import a demandé une petite image)
}

void FluxRefresher::removeLayer(geoback::LayerId id)
{
    auto it = m_layers.find(id);
    if (it == m_layers.end()) return;
    if (it->second.watcher) it->second.watcher->disconnect(this);
    m_layers.erase(it);              // la carte a déjà oublié la couche : l'image peut partir
}

void FluxRefresher::setLayerVisible(geoback::LayerId id, bool visible)
{
    auto it = m_layers.find(id);
    if (it == m_layers.end()) return;
    it->second.visible = visible;
    if (visible) start(id);          // la vue a pu changer pendant qu'elle était masquée
}

void FluxRefresher::scheduleRefresh()
{
    if (!m_layers.empty()) m_timer.start();
}

void FluxRefresher::refreshAll()
{
    for (auto& entry : m_layers)
        if (entry.second.visible) start(entry.first);
}

bool FluxRefresher::viewRequest(fluxfetch::Request* r) const
{
    double ext[4];
    QSize pixels;
    if (!m_map->visibleExtent(ext, &pixels)) return false;

    // Emprise visible (SCR de la vue) -> Lambert-93 : on convertit le contour, pas seulement les coins
    constexpr int N = 4;
    double xs[4 * N], ys[4 * N];
    for (int i = 0; i < N; ++i) {
        const double t = static_cast<double>(i) / N;
        xs[i]         = ext[0] + t * (ext[2] - ext[0]);  ys[i]         = ext[1];
        xs[N + i]     = ext[2];                          ys[N + i]     = ext[1] + t * (ext[3] - ext[1]);
        xs[2 * N + i] = ext[2] - t * (ext[2] - ext[0]);  ys[2 * N + i] = ext[3];
        xs[3 * N + i] = ext[0];                          ys[3 * N + i] = ext[3] - t * (ext[3] - ext[1]);
    }
    if (!rasterutils::toCrs(crs::wktFor(m_map->viewCrs()), rasterutils::lambert93Wkt(), xs, ys, 4 * N))
        return false;
    r->bbox[0] = *std::min_element(xs, xs + 4 * N);
    r->bbox[1] = *std::min_element(ys, ys + 4 * N);
    r->bbox[2] = *std::max_element(xs, xs + 4 * N);
    r->bbox[3] = *std::max_element(ys, ys + 4 * N);
    for (double v : r->bbox) if (!std::isfinite(v)) return false;
    const double w = r->bbox[2] - r->bbox[0], h = r->bbox[3] - r->bbox[1];
    if (!(w > 0) || !(h > 0)) return false;

    // Pixels carrés, autant que l'écran en affiche, sans dépasser kMaxSide
    double outW = std::max(pixels.width(), pixels.height());
    double outH = outW * h / w;
    const double scale = std::min(1.0, kMaxSide / std::max(outW, outH));
    r->width  = std::max(16, static_cast<int>(std::lround(outW * scale)));
    r->height = std::max(16, static_cast<int>(std::lround(outH * scale)));
    return true;
}

void FluxRefresher::start(geoback::LayerId id)
{
    auto it = m_layers.find(id);
    if (it == m_layers.end() || !it->second.visible) return;
    Entry& e = it->second;
    if (e.busy) { e.pending = true; return; }     // relancé avec la dernière vue à la fin

    fluxfetch::Request request = e.base;
    if (!viewRequest(&request)) return;

    e.busy = true;
    e.pending = false;
    e.watcher = std::make_unique<QFutureWatcher<Result>>();
    connect(e.watcher.get(), &QFutureWatcherBase::finished, this, [this, id] { finished(id); });
    e.watcher->setFuture(QtConcurrent::run([request]() {
        Result result;
        auto data = std::make_shared<geoback::RasterData>();
        result.ok = fluxfetch::fetch(request, data.get(), &result.error);
        if (result.ok) result.data = std::move(data);
        return result;
    }));
}

void FluxRefresher::finished(geoback::LayerId id)
{
    auto it = m_layers.find(id);
    if (it == m_layers.end()) return;
    Entry& e = it->second;
    const Result result = e.watcher->result();
    e.watcher.release()->deleteLater();          // on est dans son signal : pas de delete immédiat
    e.busy = false;

    if (result.ok) {
        // La carte référence la nouvelle image ; l'ancienne peut alors être libérée
        if (m_map->replaceRasterData(id, *result.data)) e.data = result.data;
    } else {
        qWarning() << "Rechargement du flux impossible :" << QString::fromStdString(result.error);
        emit refreshFailed(QStringLiteral("Flux « %1 » : %2")
                               .arg(QString::fromStdString(e.base.layer),
                                    QString::fromStdString(result.error)));
    }
    if (e.pending) start(id);
}
