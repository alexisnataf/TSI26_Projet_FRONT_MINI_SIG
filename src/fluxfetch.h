#pragma once

// Téléchargement de l'image d'un flux raster (WMS, WMTS) sur une emprise en Lambert-93.
// Même méthode que le backend (pilotes GDAL), mais appelable depuis un thread de travail :
// utilisé pour recharger les couches de flux quand la vue change (cf. FluxRefresher).

#include "geoback/raster_data.h"

#include <string>

namespace fluxfetch {

struct Request {
    bool wmts = false;         // false : WMS
    std::string url;           // WMS : URL du service ; WMTS : URL du GetCapabilities
    std::string layer;         // nom de la couche sur le serveur
    double bbox[4] = {0, 0, 0, 0};   // emprise en EPSG:2154 : minX, minY, maxX, maxY
    int width = 0, height = 0;       // taille de l'image, en pixels
};

// URL de requête WMS GetMap sur l'emprise (EPSG:2154), sans le préfixe « WMS: » de GDAL.
// Gère une URL de service qui contient déjà des paramètres (« ?map=… »).
std::string wmsGetMapUrl(const Request& request);

// Image RGB(A) géoréférencée en Lambert-93 (mêmes champs que les flux du backend).
// false (et *error) si le serveur ne répond pas ou si l'image est illisible.
bool fetch(const Request& request, geoback::RasterData* out, std::string* error);

}  // namespace fluxfetch
