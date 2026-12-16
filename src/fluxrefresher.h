#pragma once

// Rechargement des couches de flux raster (WMS, WMTS) quand la vue de la carte change :
// après un déplacement ou un zoom (et une courte pause), l'image de chaque couche visible est
// redemandée au serveur sur la partie visible de la carte, à la résolution de l'écran.
// Le téléchargement se fait dans un thread : la carte reste utilisable, l'ancienne image reste
// affichée jusqu'à l'arrivée de la nouvelle.

#include "fluxfetch.h"
#include "geoback/types.h"

#include <QObject>
#include <QString>
#include <QTimer>

#include <map>
#include <memory>

class MapWidget;
template <typename T> class QFutureWatcher;

class FluxRefresher : public QObject
{
    Q_OBJECT

public:
    explicit FluxRefresher(MapWidget* map, QObject* parent = nullptr);
    ~FluxRefresher() override;

    // wmts : false pour un WMS ; url : service WMS ou GetCapabilities WMTS ; layer : nom sur le serveur
    void addLayer(geoback::LayerId id, bool wmts, const std::string& url, const std::string& layer);
    void removeLayer(geoback::LayerId id);
    void setLayerVisible(geoback::LayerId id, bool visible);
    bool has(geoback::LayerId id) const { return m_layers.count(id) > 0; }

    // Emprise visible de la carte en Lambert-93 et taille d'image à l'échelle de l'écran
    // (aussi utilisée pour l'import) ; false si la carte n'est pas prête.
    bool viewRequest(fluxfetch::Request* request) const;

signals:
    // Échec d'un rechargement (affiché dans la barre d'état)
    void refreshFailed(const QString& message);

private:
    struct Result {
        bool ok = false;
        std::string error;
        std::shared_ptr<geoback::RasterData> data;
    };
    struct Entry {
        fluxfetch::Request base;                      // URL, couche, type
        bool visible = true;
        bool busy = false;                            // un téléchargement est en cours
        bool pending = false;                         // la vue a encore changé pendant ce temps
        std::shared_ptr<geoback::RasterData> data;    // image affichée (référencée par la carte)
        std::unique_ptr<QFutureWatcher<Result>> watcher;
    };

    void scheduleRefresh();
    void refreshAll();
    void start(geoback::LayerId id);
    void finished(geoback::LayerId id);

    MapWidget* m_map;
    QTimer m_timer;
    std::map<geoback::LayerId, Entry> m_layers;
};
