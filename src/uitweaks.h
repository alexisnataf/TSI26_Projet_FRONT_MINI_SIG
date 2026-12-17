#pragma once

class QMainWindow;

// Petites améliorations de l'interface, regroupées ici pour ne pas modifier le code existant.
// Elles retrouvent les widgets par leur nom d'objet (cf. mainwindow.ui) ou leur type :
// si un widget est renommé, l'amélioration correspondante est simplement ignorée.
//
// À appeler une fois, après la construction de la fenêtre principale (voir main.cpp).
namespace uitweaks {

void apply(QMainWindow* window);

}  // namespace uitweaks
