#ifndef LAYER_MANAGER_H
#define LAYER_MANAGER_H

#include <vector>
#include "layer.h"

class LayerManager {
public:
    bool addLayer(const Layer& layer);
    const std::vector<Layer>& getLayers() const;

private:
    std::vector<Layer> layers;
};

#endif
