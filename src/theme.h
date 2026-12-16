#pragma once

#include <QString>

class QMainWindow;

// Thème de l'interface : clair ou sombre (feuilles de style styles/clair.qss et styles/sombre.qss).
// Le choix de l'utilisateur est mémorisé d'un lancement à l'autre (QSettings).
namespace theme {

// À appeler une fois au démarrage, avant de créer la fenêtre principale : applique le dernier
// thème choisi (clair la première fois). La variable d'environnement TSI26_THEME = clair | sombre
// est prioritaire si elle est définie, sans modifier le choix mémorisé.
void init();

bool isDark();

// Change le thème de toute l'application (fenêtres ouvertes comprises) et mémorise le choix
void setDark(bool dark);

// Ajoute le bouton clair / sombre à droite des boutons 2D / 3D
void addToggleButton(QMainWindow* window);

}  // namespace theme
