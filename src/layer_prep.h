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

}  // namespace prep
