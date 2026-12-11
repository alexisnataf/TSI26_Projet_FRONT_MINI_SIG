#include "rasterutils.h"

#include <cpl_conv.h>
#include <ogr_spatialref.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>

namespace rasterutils {

namespace {

constexpr float kNoData = -9999.f;   // valeur « pas de donnée » courante des MNT

bool isValid(float v) { return std::isfinite(v) && v > kNoData; }

// float -> octet 0..255 (arrondi, borné)
std::uint8_t toByte(float v)
{
    return static_cast<std::uint8_t>(std::clamp(v, 0.f, 255.f) + 0.5f);
}

struct CtDeleter {
    void operator()(OGRCoordinateTransformation* ct) const { OGRCoordinateTransformation::DestroyCT(ct); }
};

}  // namespace

std::array<double, 4> rasterExtent(const geoback::RasterData& r)
{
    double x0 = r.extent[0], y0 = r.extent[1], x1 = r.extent[2], y1 = r.extent[3];

    // extent non renseigné (tout à zéro, cas du chargeur GeoTIFF) : on le recalcule.
    // Comme ns_resolution est négative, y1 < y0 ici : d'où la normalisation min / max plus bas.
    if (x0 == x1 || y0 == y1) {
        x0 = r.x_upper_left;
        y0 = r.y_upper_left;
        x1 = x0 + r.width  * r.we_resolution;
        y1 = y0 + r.height * r.ns_resolution;
    }
    return {std::min(x0, x1), std::min(y0, y1), std::max(x0, x1), std::max(y0, y1)};
}

std::string lambert93Wkt()
{
    OGRSpatialReference srs;
    srs.importFromEPSG(2154);
    char* wkt = nullptr;
    srs.exportToWkt(&wkt);
    std::string out = wkt ? wkt : "";
    CPLFree(wkt);
    return out;
}

bool toLambert93(const std::array<double, 4>& e, const std::string& crsWkt, Corners& out)
{
    // haut-gauche, haut-droite, bas-gauche, bas-droite
    const double xs[4] = {e[0], e[2], e[0], e[2]};
    const double ys[4] = {e[3], e[3], e[1], e[1]};
    std::copy(xs, xs + 4, out.x);
    std::copy(ys, ys + 4, out.y);

    if (crsWkt.empty()) return true;           // supposé déjà en Lambert 93 (WMS / WMTS)

    OGRSpatialReference src, dst;
    if (src.importFromWkt(crsWkt.c_str()) != OGRERR_NONE) return false;
    if (dst.importFromEPSG(2154) != OGRERR_NONE) return false;
    // x = est / longitude, y = nord / latitude, quel que soit l'ordre officiel des axes
    src.SetAxisMappingStrategy(OAMS_TRADITIONAL_GIS_ORDER);
    dst.SetAxisMappingStrategy(OAMS_TRADITIONAL_GIS_ORDER);
    if (src.IsSame(&dst)) return true;         // déjà en Lambert 93

    std::unique_ptr<OGRCoordinateTransformation, CtDeleter> ct(
        OGRCreateCoordinateTransformation(&src, &dst));
    if (!ct) return false;
    return ct->Transform(4, out.x, out.y) != 0;
}

bool toRgba8(const geoback::RasterData& r, std::vector<std::uint8_t>& rgba)
{
    const std::size_t n = static_cast<std::size_t>(std::max(r.width, 0)) *
                          static_cast<std::size_t>(std::max(r.height, 0));
    const int bands = static_cast<int>(r.pixels.size());
    if (n == 0 || bands == 0) return false;

    const int used = bands >= 3 ? 3 : 1;      // bandes de couleur utilisées
    const int needed = bands >= 4 ? 4 : used; // + la bande de transparence éventuelle
    for (int b = 0; b < needed; ++b)
        if (r.pixels[b].size() < n) return false;

    rgba.assign(n * 4, 0);                     // tout transparent au départ

    if (used == 1) {
        // Niveaux de gris : gris = (valeur - min) / (max - min) * 255
        const std::vector<float>& band = r.pixels[0];
        float lo = std::numeric_limits<float>::infinity();
        float hi = -std::numeric_limits<float>::infinity();
        for (std::size_t i = 0; i < n; ++i)
            if (isValid(band[i])) { lo = std::min(lo, band[i]); hi = std::max(hi, band[i]); }
        if (!(hi >= lo)) return true;          // aucune valeur valide : image entièrement transparente

        const float range = (hi > lo) ? (hi - lo) : 1.f;
        for (std::size_t i = 0; i < n; ++i) {
            if (!isValid(band[i])) continue;
            const std::uint8_t g = toByte((band[i] - lo) / range * 255.f);
            std::uint8_t* px = &rgba[i * 4];
            px[0] = px[1] = px[2] = g;
            px[3] = 255;
        }
        return true;
    }

    // Couleur : bandes 1, 2, 3 = R, V, B ; bande 4 = transparence. Valeurs 16 bits remises à l'échelle.
    float hi = 0.f;
    for (int b = 0; b < 3; ++b)
        for (std::size_t i = 0; i < n; ++i)
            if (isValid(r.pixels[b][i])) hi = std::max(hi, r.pixels[b][i]);
    const float scale = hi > 255.f ? 255.f / hi : 1.f;

    for (std::size_t i = 0; i < n; ++i) {
        const float v0 = r.pixels[0][i], v1 = r.pixels[1][i], v2 = r.pixels[2][i];
        if (!isValid(v0) || !isValid(v1) || !isValid(v2)) continue;   // pixel sans donnée : transparent

        std::uint8_t alpha = 255;
        if (bands >= 4) {
            const float a = r.pixels[3][i];
            alpha = isValid(a) ? toByte(a * scale) : 0;
        }
        std::uint8_t* px = &rgba[i * 4];
        px[0] = toByte(v0 * scale);
        px[1] = toByte(v1 * scale);
        px[2] = toByte(v2 * scale);
        px[3] = alpha;
    }
    return true;
}

}  // namespace rasterutils
