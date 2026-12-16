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
    bool setVisible(const std::string& id, bool visible);
    bool renameLayer(const std::string& id, const std::string& name);

private:
    std::vector<Layer> layers;
};

#endif
