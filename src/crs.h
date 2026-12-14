#ifndef CRS_H
#define CRS_H

#include <QString>
#include <QStringList>
#include <string>

namespace geoback { struct VectorData; }

// Systèmes de coordonnées de référence (SCR) gérés par le SIG.
// Logique pure (GDAL / PROJ), sans interface : testable seule (voir tests/crs_check.cpp).
namespace crs {

// SCR par défaut du projet : Lambert-93
inline const QString kDefaultCrs = QStringLiteral("EPSG:2154");

// SCR acceptés : Lambert-93, Pseudo-Mercator, WGS 84
QStringList supportedCrs();

// Nom lisible, ex. « EPSG:2154 - RGF93 v1 / Lambert-93 »
QString displayName(const QString& epsg);

// true si le SCR est en degrés (lat / lon), false s'il est en mètres
bool isGeographic(const QString& epsg);

// WKT d'un SCR « EPSG:xxxx » (vide si inconnu)
std::string wktFor(const QString& epsg);

// « EPSG:xxxx » si le WKT correspond à un des SCR acceptés, sinon chaîne vide.
// Gère les .prj au format ESRI (ex. GEOGCS["GCS_WGS_1984", ...]).
QString identifySupportedCrs(const std::string& wkt);

// Reprojette les sommets de d (coordonnées relatives à d.origin) de fromCrs vers toCrs,
// puis met à jour origin, extent, halfWidth / halfHeight et crsWkt.
// Renvoie false (d inchangé) si la transformation est impossible.
bool reprojectVectorData(geoback::VectorData& d, const QString& fromCrs,
                         const QString& toCrs, QString* error = nullptr);

}  // namespace crs

#endif // CRS_H
