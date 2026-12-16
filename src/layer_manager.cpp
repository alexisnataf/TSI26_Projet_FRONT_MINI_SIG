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

bool LayerManager::removeLayer(const std::string& id) {
    for (size_t i = 0; i < layers.size(); i++) {
        if (layers[i].id == id) {
            layers.erase(layers.begin() + i);
            return true;
        }
    }
    return false;
}

bool LayerManager::moveLayer(const std::string& id, size_t newIndex) {
    if (newIndex >= layers.size()) {
        return false;
    }

    for (size_t i = 0; i < layers.size(); i++) {
        if (layers[i].id == id) {
            Layer layer = layers[i];
            layers.erase(layers.begin() + i);
            layers.insert(layers.begin() + newIndex, layer);
            return true;
        }
    }
    return false;
}

bool LayerManager::setVisible(const std::string& id, bool visible) {
    for (Layer& l : layers) {
        if (l.id == id) {
            l.visible = visible;
            return true;
        }
    }
    return false;
}

bool LayerManager::renameLayer(const std::string& id, const std::string& name) {
    for (Layer& l : layers) {
        if (l.id == id) {
            l.name = name;
            return true;
        }
    }
    return false;
}
