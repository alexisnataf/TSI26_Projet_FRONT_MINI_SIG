#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "geoback/raster_data.h"

// Calculs sur les rasters qui ne dépendent PAS d'OpenGL : on peut les tester sans ouvrir de fenêtre.
namespace rasterutils {

// Les 4 coins d'une image, dans l'ordre : haut-gauche, haut-droite, bas-gauche, bas-droite.
struct Corners {
    double x[4];
    double y[4];
};

// Emprise du raster dans SON système de coordonnées : {minX, minY, maxX, maxY}.
// Utilise `extent` s'il est renseigné, sinon la calcule avec le géotransform (coin haut-gauche + résolutions).
// Le résultat est normalisé : min <= max sur chaque axe, quel que soit l'ordre fourni par le backend.
std::array<double, 4> rasterExtent(const geoback::RasterData& r);

// Système de coordonnées Lambert 93 (EPSG:2154), au format WKT.
std::string lambert93Wkt();

// Convertit les 4 coins de l'emprise en Lambert 93.
// crsWkt vide => on suppose que l'image est déjà en Lambert 93 (cas du WMS / WMTS).
// Retourne false si la conversion est impossible.
bool toLambert93(const std::array<double, 4>& extent, const std::string& crsWkt, Corners& out);

// Convertit les bandes (float) en pixels RGBA 8 bits : 4 octets par pixel, ligne par ligne en partant du haut.
//   3 bandes ou plus : bandes 1, 2, 3 = rouge, vert, bleu ; bande 4 = transparence (si elle existe).
//                      Si les valeurs dépassent 255 (image 16 bits), elles sont remises à l'échelle.
//   1 ou 2 bandes (MNT) : niveaux de gris, étirés entre le minimum et le maximum.
// Les valeurs « sans donnée » (non finies ou <= -9999) sont transparentes.
// Retourne false si les données sont vides ou incohérentes.
bool toRgba8(const geoback::RasterData& r, std::vector<std::uint8_t>& rgba);

}  // namespace rasterutils
