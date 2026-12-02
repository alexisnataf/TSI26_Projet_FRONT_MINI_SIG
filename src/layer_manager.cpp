#include "layer_manager.h"

bool LayerManager::addLayer(const Layer& layer) {
    for (const Layer& existing : layers) {
        if (existing.id == layer.id) {
            return false;
        }
    }

    layers.push_back(layer);
    return true;
}

const std::vector<Layer>& LayerManager::getLayers() const {
    return layers;
}
