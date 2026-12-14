#pragma once

#include <QString>

// Vérifications avant d'envoyer un fichier raster au backend.
// Le chargeur GeoTIFF du backend ne contrôle pas que GDAL a pu ouvrir le fichier : avec un fichier
// illisible, le programme plante au lieu de lever une erreur. On filtre donc avant l'import.
namespace rasterimport {

// true si le fichier est un GeoTIFF (.tif / .tiff) que GDAL sait ouvrir et qui a au moins une bande.
// Sinon false, et *error (si fourni) contient un message à afficher à l'utilisateur.
bool check(const QString& path, QString* error = nullptr);

}  // namespace rasterimport
