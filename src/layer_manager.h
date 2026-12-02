#ifndef LAYER_MANAGER_H
#define LAYER_MANAGER_H

#include <vector>
#include "layer.h"

class LayerManager {
public:
    bool addLayer(const Layer& layer);
    const std::vector<Layer>& getLayers() const;
    bool removeLayer(const std::string& id);
    bool moveLayer(const std::string& id, size_t newIndex);

private:
    std::vector<Layer> layers;
};

#endif
