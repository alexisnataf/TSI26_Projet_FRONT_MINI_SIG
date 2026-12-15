#include "zoomtolayer.h"
#include "layerpanel.h"
#include "mapwidget3D.h"

LayerZoomController::LayerZoomController(LayerPanel* panel, MapWidget3D* map, QObject* parent)
    : QObject(parent), m_map(map)
{
    connect(panel, &LayerPanel::zoomToLayerRequested,
            this, &LayerZoomController::zoomToLayer);
}

void LayerZoomController::zoomToLayer(const QString& id)
{
    bool ok = false;
    const auto layerId = static_cast<geoback::LayerId>(id.toUInt(&ok));
    if (!ok || !m_map) return;
    m_map->zoomToLayer(layerId);   // la BottomBar se met à jour via viewChanged()
}
