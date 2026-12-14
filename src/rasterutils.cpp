#include "rasterutils.h"

#include <algorithm>
#include <cmath>

#include <cpl_conv.h>
#include <ogr_spatialref.h>

namespace rasterutils {

// Emprise d'un raster dans SON système : [minX, minY, maxX, maxY].
// Le backend remplit `extent` pour un WMS/WMTS ; pour un GeoTIFF il la déduit du géotransform
// et les ordonnées peuvent être inversées (haut avant bas) : on normalise avec min/max.
// Si extent est vide, on la recalcule à partir du coin haut-gauche et des résolutions.
bool rasterExtent(const geoback::RasterData& r, double out[4])
{
    double x0 = r.extent[0], y0 = r.extent[1], x1 = r.extent[2], y1 = r.extent[3];
    if (x0 == x1 || y0 == y1) {
        if (r.width <= 0 || r.height <= 0) return false;
        x0 = r.x_upper_left;
        y0 = r.y_upper_left;
        x1 = x0 + r.width  * r.we_resolution;
        y1 = y0 + r.height * r.ns_resolution;
    }
    if (!std::isfinite(x0) || !std::isfinite(y0) || !std::isfinite(x1) || !std::isfinite(y1)) return false;
    out[0] = std::min(x0, x1);  out[1] = std::min(y0, y1);
    out[2] = std::max(x0, x1);  out[3] = std::max(y0, y1);
    return out[2] > out[0] && out[3] > out[1];
}

// Les rasters sont reprojetés dans le système de la carte, comme les vecteurs (cf. crs.h).
// Un système inconnu (WKT vide) est supposé en Lambert 93 (cas des flux WMS/WMTS).
bool toCrs(const std::string& srcWkt, const std::string& dstWkt, double* x, double* y, int n)
{
    OGRSpatialReference src, dst;
    const OGRErr srcErr = srcWkt.empty() ? src.importFromEPSG(2154) : src.importFromWkt(srcWkt.c_str());
    if (srcErr != OGRERR_NONE) return false;
    const OGRErr dstErr = dstWkt.empty() ? dst.importFromEPSG(2154) : dst.importFromWkt(dstWkt.c_str());
    if (dstErr != OGRERR_NONE) return false;
    src.SetAxisMappingStrategy(OAMS_TRADITIONAL_GIS_ORDER);   // x = est/longitude, y = nord/latitude
    dst.SetAxisMappingStrategy(OAMS_TRADITIONAL_GIS_ORDER);
    if (src.IsSame(&dst)) return true;

    OGRCoordinateTransformation* ct = OGRCreateCoordinateTransformation(&src, &dst);
    if (!ct) return false;
    const bool ok = ct->Transform(n, x, y) != 0;
    OGRCoordinateTransformation::DestroyCT(ct);
    return ok;
}

bool toLambert93(const std::string& wkt, double* x, double* y, int n)
{
    return toCrs(wkt, lambert93Wkt(), x, y, n);
}

std::string lambert93Wkt()
{
    OGRSpatialReference srs;
    srs.importFromEPSG(2154);
    char* wkt = nullptr;
    srs.exportToWkt(&wkt);
    std::string s = wkt ? wkt : "";
    CPLFree(wkt);
    return s;
}

static std::uint8_t to8(float v, float scale)
{
    if (!std::isfinite(v)) return 0;
    return static_cast<std::uint8_t>(std::clamp(v * scale, 0.0f, 255.0f) + 0.5f);
}

// Bandes du backend (float, une par bande, ligne du haut en premier) -> RGBA 8 bits entrelacé.
//  - 3 bandes ou plus : rouge, vert, bleu (+ alpha si 4 bandes). Valeurs 0..255 ; si le raster
//    est en 16 bits (valeurs > 255) on les remet à l'échelle.
//  - 1 ou 2 bandes (ex. MNT) : niveaux de gris étirés entre le min et le max ; les valeurs
//    "sans donnée" (non finies ou <= -9999) sont transparentes.
// Renvoie un tableau vide si les données sont incohérentes.
std::vector<std::uint8_t> toRgba8(const geoback::RasterData& r)
{
    const std::size_t n = static_cast<std::size_t>(r.width) * static_cast<std::size_t>(r.height);
    const int bands = std::min<int>(r.layer_count, static_cast<int>(r.pixels.size()));
    if (n == 0 || bands <= 0) return {};
    const int used = bands >= 4 ? 4 : (bands >= 3 ? 3 : 1);
    for (int b = 0; b < used; ++b)
        if (r.pixels[b].size() < n) return {};

    std::vector<std::uint8_t> out(n * 4, 255);

    if (used == 1) {
        const std::vector<float>& g = r.pixels[0];
        const auto valid = [](float v) { return std::isfinite(v) && v > -9999.0f; };
        float lo = 0.f, hi = 0.f;
        bool any = false;
        for (std::size_t i = 0; i < n; ++i) {
            if (!valid(g[i])) continue;
            if (!any) { lo = hi = g[i]; any = true; }
            else { lo = std::min(lo, g[i]); hi = std::max(hi, g[i]); }
        }
        const float range = hi - lo;
        for (std::size_t i = 0; i < n; ++i) {
            std::uint8_t v = 0, a = 0;
            if (valid(g[i])) {
                v = range > 0.f ? to8((g[i] - lo) / range, 255.0f) : 128;
                a = 255;
            }
            out[i * 4] = out[i * 4 + 1] = out[i * 4 + 2] = v;
            out[i * 4 + 3] = a;
        }
        return out;
    }

    float rgbMax = 0.f, aMax = 0.f;
    for (int b = 0; b < used; ++b)
        for (std::size_t i = 0; i < n; ++i) {
            const float v = r.pixels[b][i];
            if (!std::isfinite(v)) continue;
            if (b < 3) rgbMax = std::max(rgbMax, v); else aMax = std::max(aMax, v);
        }
    const float sRgb = rgbMax > 255.f ? 255.f / rgbMax : 1.f;
    const float sA   = aMax   > 255.f ? 255.f / aMax   : 1.f;
    for (std::size_t i = 0; i < n; ++i) {
        out[i * 4]     = to8(r.pixels[0][i], sRgb);
        out[i * 4 + 1] = to8(r.pixels[1][i], sRgb);
        out[i * 4 + 2] = to8(r.pixels[2][i], sRgb);
        out[i * 4 + 3] = used == 4 ? to8(r.pixels[3][i], sA) : 255;
    }
    return out;
}

}  // namespace rasterutils
