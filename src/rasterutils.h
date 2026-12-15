#pragma once

// Fonctions utilitaires pour les couches raster (geoback::RasterData).
// Elles ne dépendent ni d'OpenGL ni de Qt : elles prennent des données et en rendent d'autres,
// ce qui permet de les tester sans ouvrir de fenêtre. Le dessin lui-même est dans MapWidget.

#include <cstdint>
#include <string>
#include <vector>

#include "geoback/raster_data.h"

namespace rasterutils {

// Emprise du raster dans SON système de coordonnées : out = {minX, minY, maxX, maxY}.
// Le backend remplit `extent` pour un WMS/WMTS ; pour un GeoTIFF les ordonnées peuvent être
// inversées (haut avant bas) : on normalise avec min/max. Si `extent` est vide, l'emprise est
// recalculée à partir du coin haut-gauche et des résolutions. Renvoie false si elle est inutilisable.
bool rasterExtent(const geoback::RasterData& r, double out[4]);

// Convertit n points (x[i], y[i]) du système `srcWkt` vers le système `dstWkt`, sur place.
// x = est / longitude, y = nord / latitude (même convention que la carte, cf. crs.h).
// Un srcWkt vide est supposé en Lambert 93 (cas des flux WMS/WMTS). Renvoie false en cas d'échec.
bool toCrs(const std::string& srcWkt, const std::string& dstWkt, double* x, double* y, int n);

// Comme toCrs, vers le Lambert 93 (EPSG:2154)
bool toLambert93(const std::string& wkt, double* x, double* y, int n);

// Définition (WKT) du Lambert 93, pour fixer le système de la carte.
std::string lambert93Wkt();

// Bandes du backend (float, une par bande, ligne du haut en premier) -> RGBA 8 bits entrelacé,
// prêt à devenir une texture :
//  - 3 bandes ou plus : rouge, vert, bleu (+ transparence si 4 bandes) ; remise à l'échelle si > 255 ;
//  - 1 ou 2 bandes (ex. MNT) : niveaux de gris étirés entre le min et le max, les valeurs
//    "sans donnée" (non finies ou <= -9999) sont transparentes.
// Renvoie un tableau vide si les données sont incohérentes.
std::vector<std::uint8_t> toRgba8(const geoback::RasterData& r);

}  // namespace rasterutils
