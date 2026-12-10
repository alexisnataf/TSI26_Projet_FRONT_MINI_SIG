#include "mapwidget.h"

#include <utility>
#include <vector>

void MapWidget::refresh()
{
    if (!m_backend) return;
    
    std::vector<std::pair<geoback::LayerId, bool>> state;
    for (const GpuLayer& l : m_layers) state.emplace_back(l.id, l.visible);
    const ViewState savedView = view;
    const double savedBearing = m_bearing;
    const double savedTilt = m_tilt;

    // on vide puis on recharge la couche dans l'interface
    for (const auto& s : state) removeLayer(s.first);
    for (const auto& s : state) {
        addLayer(s.first);
        setLayerVisible(s.first, s.second);
    }

    // addlayer() permet de recadrer la vue sur la première couche
    view = savedView;
    m_bearing = savedBearing;
    m_tilt = savedTilt;
    viewUpdated();
}