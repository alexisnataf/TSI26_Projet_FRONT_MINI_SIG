#include "crs.h"

#include "geoback/vector_data.h"

#include <cpl_conv.h>
#include <cpl_string.h>
#include <ogr_spatialref.h>
#include <proj.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace crs {

QStringList supportedCrs()
{
    return {QStringLiteral("EPSG:2154"), QStringLiteral("EPSG:3857"), QStringLiteral("EPSG:4326")};
}

QString displayName(const QString& epsg)
{
    if (epsg == QLatin1String("EPSG:2154")) return QStringLiteral("EPSG:2154 - RGF93 v1 / Lambert-93");
    if (epsg == QLatin1String("EPSG:3857")) return QStringLiteral("EPSG:3857 - Pseudo-Mercator");
    if (epsg == QLatin1String("EPSG:4326")) return QStringLiteral("EPSG:4326 - WGS 84");
    return epsg;
}

bool isGeographic(const QString& epsg)
{
    return epsg == QLatin1String("EPSG:4326");
}

std::string wktFor(const QString& epsg)
{
    OGRSpatialReference srs;
    if (srs.SetFromUserInput(epsg.toStdString().c_str()) != OGRERR_NONE) return {};
    char* wkt = nullptr;
    srs.exportToWkt(&wkt);
    std::string result = wkt ? std::string(wkt) : std::string();
    CPLFree(wkt);
    return result;
}

// « EPSG:code » s'il fait partie des SCR acceptés, sinon vide
static QString acceptedCode(const char* authority, const char* code)
{
    if (!authority || !code || !EQUAL(authority, "EPSG")) return {};
    const QString epsg = QStringLiteral("EPSG:%1").arg(QString::fromLatin1(code));
    return supportedCrs().contains(epsg) ? epsg : QString();
}

QString identifySupportedCrs(const std::string& wkt)
{
    if (wkt.empty()) return {};
    OGRSpatialReference srs;
    if (srs.importFromWkt(wkt.c_str()) != OGRERR_NONE) return {};

    // 1) Code d'autorité déjà présent (ou retrouvé par GDAL)
    {
        OGRSpatialReference copy(srs);
        if (!copy.GetAuthorityCode(nullptr)) copy.AutoIdentifyEPSG();
        const QString found = acceptedCode(copy.GetAuthorityName(nullptr), copy.GetAuthorityCode(nullptr));
        if (!found.isEmpty()) return found;
    }

    // 2) Recherche dans la base PROJ (gère les noms ESRI : GCS_WGS_1984, D_WGS_1984...)
    {
        int count = 0;
        int* confidence = nullptr;
        OGRSpatialReferenceH* matches = srs.FindMatches(nullptr, &count, &confidence);
        QString found;
        for (int i = 0; i < count && found.isEmpty(); ++i) {
            if (confidence && confidence[i] < 70) continue;
            const OGRSpatialReference* m = OGRSpatialReference::FromHandle(matches[i]);
            found = acceptedCode(m->GetAuthorityName(nullptr), m->GetAuthorityCode(nullptr));
        }
        if (matches) OSRFreeSRSArray(matches);
        CPLFree(confidence);
        if (!found.isEmpty()) return found;
    }

    // 3) Comparaison directe avec chaque SCR accepté (ordre des axes ignoré)
    const char* options[] = {"IGNORE_DATA_AXIS_TO_SRS_AXIS_MAPPING=YES",
                             "CRITERION=EQUIVALENT_EXCEPT_AXIS_ORDER_GEOGCRS", nullptr};
    for (const QString& epsg : supportedCrs()) {
        OGRSpatialReference candidate;
        if (candidate.SetFromUserInput(epsg.toStdString().c_str()) != OGRERR_NONE) continue;
        if (srs.IsSame(&candidate, options)) return epsg;
    }
    return {};
}

bool reprojectVectorData(geoback::VectorData& d, const QString& fromCrs,
                         const QString& toCrs, QString* error)
{
    auto fail = [error](const QString& message) {
        if (error) *error = message;
        return false;
    };
    if (fromCrs.isEmpty() || toCrs.isEmpty()) return fail(QStringLiteral("SCR source ou cible vide"));
    if (fromCrs == toCrs) return true;                       // rien à faire

    PJ_CONTEXT* ctx = proj_context_create();
    PJ* pipe = proj_create_crs_to_crs(ctx, fromCrs.toStdString().c_str(),
                                      toCrs.toStdString().c_str(), nullptr);
    if (!pipe) {
        proj_context_destroy(ctx);
        return fail(QStringLiteral("Aucune transformation de %1 vers %2").arg(fromCrs, toCrs));
    }
    // x = longitude / est, y = latitude / nord, quel que soit l'ordre officiel des axes
    PJ* transform = proj_normalize_for_visualization(ctx, pipe);
    proj_destroy(pipe);
    if (!transform) {
        proj_context_destroy(ctx);
        return fail(QStringLiteral("Normalisation des axes impossible (%1 vers %2)").arg(fromCrs, toCrs));
    }

    // Coordonnées réelles reprojetées, en double (le Lambert-93 dépasse la précision d'un float)
    std::vector<float>* meshes[] = {&d.polygons.vertices, &d.lines.vertices, &d.points.vertices};
    std::vector<double> projected[3];
    double minX = HUGE_VAL, minY = HUGE_VAL, maxX = -HUGE_VAL, maxY = -HUGE_VAL;
    size_t invalid = 0;
    for (int m = 0; m < 3; ++m) {
        const std::vector<float>& v = *meshes[m];
        std::vector<double>& out = projected[m];
        out.resize(v.size() / 3 * 2);
        for (size_t i = 0, k = 0; i + 2 < v.size(); i += 3, k += 2) {
            PJ_COORD c = proj_coord(v[i] + d.origin[0], v[i + 1] + d.origin[1], 0.0, HUGE_VAL);
            c = proj_trans(transform, PJ_FWD, c);
            const double x = c.xy.x, y = c.xy.y;
            if (!std::isfinite(x) || !std::isfinite(y)) { ++invalid; continue; }
            out[k] = x;
            out[k + 1] = y;
            minX = std::min(minX, x); maxX = std::max(maxX, x);
            minY = std::min(minY, y); maxY = std::max(maxY, y);
        }
    }
    proj_destroy(transform);
    proj_context_destroy(ctx);

    if (invalid > 0)
        return fail(QStringLiteral("%1 sommet(s) hors du domaine de %2").arg(invalid).arg(toCrs));
    if (minX > maxX || minY > maxY)
        return fail(QStringLiteral("Couche sans sommet"));

    // Nouvelle origine au centre de l'emprise, puis sommets recentrés (z inchangé)
    d.origin[0] = (minX + maxX) / 2.0;
    d.origin[1] = (minY + maxY) / 2.0;
    for (int m = 0; m < 3; ++m) {
        std::vector<float>& v = *meshes[m];
        const std::vector<double>& p = projected[m];
        for (size_t i = 0, k = 0; i + 2 < v.size(); i += 3, k += 2) {
            v[i]     = static_cast<float>(p[k] - d.origin[0]);
            v[i + 1] = static_cast<float>(p[k + 1] - d.origin[1]);
        }
    }
    d.extent[0] = minX; d.extent[1] = minY;
    d.extent[2] = maxX; d.extent[3] = maxY;
    d.halfWidth  = static_cast<float>((maxX - minX) / 2.0);
    d.halfHeight = static_cast<float>((maxY - minY) / 2.0);
    d.crsWkt = wktFor(toCrs);
    return true;
}

}  // namespace crs
