#include "layer_prep.h"

#include <cpl_conv.h>
#include <ogr_spatialref.h>

#include <algorithm>
#include <limits>
#include <memory>
#include <vector>

namespace prep {

namespace {

// Lit un WKT + force l'ordre x = est/lon, y = nord/lat
bool lireCrs(const std::string& wkt, OGRSpatialReference& srs)
{
    if (wkt.empty() || srs.importFromWkt(wkt.c_str()) != OGRERR_NONE) return false;
    if (srs.IsCompound()) srs.StripVertical();      // ex. Lambert 93 + NGF
    srs.SetAxisMappingStrategy(OAMS_TRADITIONAL_GIS_ORDER);
    return true;
}

}  // namespace

// reprojection avant d'envoyer la couche au système qui l'affiche (+propre)
bool reprojeter(geoback::VectorData& d, const std::string& mapWkt)
{
    OGRSpatialReference src, dst;
    if (!lireCrs(d.crsWkt, src)) return true;
    if (mapWkt.empty()) {
        if (src.IsProjected()) return true;
        if (dst.importFromEPSG(2154) != OGRERR_NONE) return false;
        dst.SetAxisMappingStrategy(OAMS_TRADITIONAL_GIS_ORDER);
    } else if (!lireCrs(mapWkt, dst)) {
        return true;
    }
    if (src.IsSame(&dst)) return true;

    std::unique_ptr<OGRCoordinateTransformation, void (*)(OGRCoordinateTransformation*)> ct(
        OGRCreateCoordinateTransformation(&src, &dst), OGRCoordinateTransformation::DestroyCT);
    if (!ct) return false;

    std::vector<float>* meshes[] = {&d.polygons.vertices, &d.lines.vertices, &d.points.vertices};
    std::vector<double> abs[3];
    const double inf = std::numeric_limits<double>::max();
    double minX = inf, minY = inf, maxX = -inf, maxY = -inf;

    // reprojection en double pour éviter le manque de précision des float
    for (int m = 0; m < 3; ++m) {
        const std::vector<float>& v = *meshes[m];
        abs[m].resize(v.size());
        for (std::size_t i = 0; i + 2 < v.size(); i += 3) {
            double x = v[i] + d.origin[0];
            double y = v[i + 1] + d.origin[1];
            if (!ct->Transform(1, &x, &y)) return false;
            abs[m][i] = x;
            abs[m][i + 1] = y;
            minX = std::min(minX, x); maxX = std::max(maxX, x);
            minY = std::min(minY, y); maxY = std::max(maxY, y);
        }
    }
    if (minX > maxX) return true;       // couche vide

    // recentrage puis conversion en float
    d.origin[0] = (minX + maxX) / 2.0;
    d.origin[1] = (minY + maxY) / 2.0;
    for (int m = 0; m < 3; ++m) {
        std::vector<float>& v = *meshes[m];
        for (std::size_t i = 0; i + 2 < v.size(); i += 3) {
            v[i] = static_cast<float>(abs[m][i] - d.origin[0]);
            v[i + 1] = static_cast<float>(abs[m][i + 1] - d.origin[1]);
        }
    }
    d.extent[0] = minX; d.extent[1] = minY;
    d.extent[2] = maxX; d.extent[3] = maxY;
    d.halfWidth = static_cast<float>((maxX - minX) / 2.0);
    d.halfHeight = static_cast<float>((maxY - minY) / 2.0);

    char* wkt = nullptr;
    dst.exportToWkt(&wkt);
    d.crsWkt = wkt ? wkt : "";
    CPLFree(wkt);
    return true;
}

double altitudeMin(const geoback::VectorData& d)
{
    double z = std::numeric_limits<double>::max();
    for (const std::vector<float>* v : {&d.polygons.vertices, &d.lines.vertices, &d.points.vertices})
        for (std::size_t i = 2; i < v->size(); i += 3)
            z = std::min(z, (*v)[i] + d.origin[2]);
    return z == std::numeric_limits<double>::max() ? 0.0 : z;
}

// on fait en fonction du + petit z pour éviter d'avoir des valeurs trop grandes
void rebaserZ(geoback::VectorData& d, double zRef, double facteur)
{
    const float dz = static_cast<float>(d.origin[2] - zRef);
    const float k = static_cast<float>(facteur);
    for (std::vector<float>* v : {&d.polygons.vertices, &d.lines.vertices, &d.points.vertices})
        for (std::size_t i = 2; i < v->size(); i += 3)
            (*v)[i] = ((*v)[i] + dz) * k;
    d.origin[2] = 0.0;
}

double metresParUnite(const std::string& wkt)
{
    OGRSpatialReference srs;
    if (!lireCrs(wkt, srs)) return 1.0;
    // 111319.49079327357 metres/degres
    return srs.IsGeographic() ? 111319.49079327357 : srs.GetLinearUnits();
}

}  // namespace prep
