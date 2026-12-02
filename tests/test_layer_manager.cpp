#include <iostream>
#include "layer_manager.h"

int main() {
    LayerManager manager;

    Layer routes;
    routes.id = "routes";
    routes.name = "Routes";

    bool added = manager.addLayer(routes);

    if (added && manager.getLayers().size() == 1) {
        std::cout << "[OK] addLayer fonctionne\n";
        return 0;
    }

    std::cout << "[ERREUR] addLayer ne fonctionne pas\n";
    return 1;
}
