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
    } else {
        std::cout << "[ERREUR] addLayer ne fonctionne pas\n";
        return 1;
    }

    LayerManager manager2;
    Layer a;
    a.id = "routes";
    a.name = "Routes";
    manager2.addLayer(a);

    bool addedTwice = manager2.addLayer(a);

    if (!addedTwice && manager2.getLayers().size() == 1) {
        std::cout << "[OK] le doublon est refusé\n";
    } else {
        std::cout << "[ERREUR] le doublon n'est pas refusé\n";
        return 1;
    }
    // Test suppression
    LayerManager manager3;
    Layer l1;
    l1.id = "routes";
    l1.name = "Routes";
    Layer l2;
    l2.id = "batiments";
    l2.name = "Batiments";
    Layer l3;
    l3.id = "eau";
    l3.name = "Eau";
    manager3.addLayer(l1);
    manager3.addLayer(l2);
    manager3.addLayer(l3);

    bool removed = manager3.removeLayer("batiments");
    bool removedUnknown = manager3.removeLayer("inconnu");

    if (removed && !removedUnknown && manager3.getLayers().size() == 2) {
        std::cout << "[OK] removeLayer fonctionne\n";
    } else {
        std::cout << "[ERREUR] removeLayer ne fonctionne pas\n";
        return 1;
    }

    // Test reordonnancement : eau passe en premiere position
    bool moved = manager3.moveLayer("eau", 0);

    if (moved && manager3.getLayers()[0].id == "eau"
        && manager3.getLayers()[1].id == "routes") {
        std::cout << "[OK] moveLayer fonctionne\n";
    } else {
        std::cout << "[ERREUR] moveLayer ne fonctionne pas\n";
        return 1;
    }
        LayerManager m;
        m.addLayer({"1", "Couche 1"});

        bool ok = m.setVisible("1", false);
        if (ok && !m.getLayers()[0].visible) {
            std::cout << "[OK] setVisible fonctionne" << std::endl;
        } else {
            std::cout << "[ECHEC] setVisible" << std::endl;
        }

        if (!m.setVisible("inconnu", true)) {
            std::cout << "[OK] setVisible refuse un id inconnu" << std::endl;
        } else {
            std::cout << "[ECHEC] setVisible id inconnu" << std::endl;
        }

        return 0;
}


