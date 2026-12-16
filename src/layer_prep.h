#pragma once
// Préparation d'une couche avant envoi au GPU : reprojection en double, puis recentrage.
#include "geoback/layer_manager.h"

#include <string>

namespace prep {

// reprojection de la couche avant 
bool reprojeter(geoback::VectorData& d, const std::string& mapWkt);

// Altitude la plus basse de la couche (0 si la couche est vide)
double altitudeMin(const geoback::VectorData& d);

// Exprime les z par rapport au sol de la carte (altitudeMin)
void rebaserZ(geoback::VectorData& d, double zRef, double facteur = 1.0);

// Taille d'une unité du système donné, en mètres (degré : 111319,49 ; système inconnu : 1)
double metresParUnite(const std::string& wkt);

// Vrai si au moins un sommet de polygone a un Z non nul (ex. GeoJSON en [x, y, z])
bool polygonesOntZ(const geoback::VectorData& d);

// Colonne de hauteur (« hauteur » ou « height ») ; -1 si absente
int colonneHauteur(const geoback::AttributeTable& t);

// Valeur de colHauteur pour extruder() : colonne « hauteur » / « height » trouvée d'après son nom
constexpr int kColonneHauteurAuto = -2;

// Extrusion (à appeler après rebaserZ) : chaque polygone devient un volume.
// - Haut du volume : colonne colHauteur (altitude du haut, en mètres) si elle est renseignée,
//   sinon le Z des sommets. colHauteur = -1 : Z des sommets seulement ;
//   kColonneHauteurAuto : colonne « hauteur » / « height ».
// - Bas du volume : colonne « base » / « min_height » (en mètres) si elle est renseignée,
//   sinon le sol de la carte (z = 0). Un volume suspendu (base > 0) reçoit une face du dessous.
// - Haut <= bas (ex. hauteur 0) ou ni hauteur ni Z : le polygone reste à plat.
// facteur : mètres -> unité de la carte (le même que pour rebaserZ).
// Points et lignes sont gardés tels quels ; les identifiants d'objets sont conservés.
geoback::VectorData extruder(const geoback::VectorData& d, double facteur,
                             int colHauteur = kColonneHauteurAuto);

}  // namespace prep
