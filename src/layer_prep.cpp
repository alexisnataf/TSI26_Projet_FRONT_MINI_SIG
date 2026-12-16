#include "layer_prep.h"

#include <cpl_conv.h>
#include <ogr_spatialref.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <initializer_list>
#include <string>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <utility>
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

bool polygonesOntZ(const geoback::VectorData& d)
{
    const std::vector<float>& v = d.polygons.vertices;
    for (std::size_t i = 2; i < v.size(); i += 3)
        if (v[i] + d.origin[2] != 0.0) return true;
    return false;
}

namespace {

// Colonne dont le nom (sans tenir compte de la casse) est l'un de ceux donnés ; -1 si absente
int colonne(const geoback::AttributeTable& t, std::initializer_list<const char*> noms)
{
    for (std::size_t j = 0; j < t.fields.size(); ++j) {
        std::string f = t.fields[j];
        std::transform(f.begin(), f.end(), f.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        for (const char* n : noms)
            if (f == n) return static_cast<int>(j);
    }
    return -1;
}

// Valeur numérique de la ligne row, colonne col ; NaN si absente ou illisible
double valeur(const geoback::AttributeTable& t, std::size_t row, int col)
{
    if (col < 0 || row >= t.rows.size() || col >= static_cast<int>(t.rows[row].size()))
        return std::numeric_limits<double>::quiet_NaN();
    const std::string& s = t.rows[row][col];
    try {
        std::size_t lu = 0;
        const double v = std::stod(s, &lu);
        return lu > 0 ? v : std::numeric_limits<double>::quiet_NaN();
    } catch (...) {
        return std::numeric_limits<double>::quiet_NaN();
    }
}

}  // namespace

int colonneHauteur(const geoback::AttributeTable& t)
{
    return colonne(t, {"hauteur", "height"});
}

geoback::VectorData extruder(const geoback::VectorData& d, double facteur, int colHauteur)
{
    geoback::VectorData out = d;            // table, origine, emprise, points et lignes
    const geoback::Mesh& in = d.polygons;
    geoback::Mesh& m = out.polygons;        // toit : mêmes sommets, mêmes triangles (z ajusté)
    const double zOrigine = d.origin[2];    // 0 après rebaserZ

    // Haut et bas de chaque objet, dans l'unité de la carte (NaN : pas d'attribut)
    const std::size_t n = d.table.rows.size();
    const int colH = colHauteur == kColonneHauteurAuto ? colonneHauteur(d.table) : colHauteur;
    const int colB = colonne(d.table, {"base", "min_height", "hauteur_base"});
    std::vector<float> haut(n), bas(n);
    for (std::size_t i = 0; i < n; ++i) {
        const double h = valeur(d.table, i, colH);
        const double b = valeur(d.table, i, colB);
        haut[i] = static_cast<float>(h * facteur - zOrigine);
        bas[i]  = static_cast<float>((std::isnan(b) ? 0.0 : b * facteur) - zOrigine);
    }
    auto objet = [&](std::uint32_t v) -> std::uint32_t {
        return v < in.featureIds.size() ? in.featureIds[v] : 0;
    };
    auto sol = [&](std::uint32_t v) {
        const std::uint32_t f = objet(v);
        return f < n ? bas[f] : static_cast<float>(-zOrigine);
    };
    auto toit = [&](std::uint32_t v) {
        const std::uint32_t f = objet(v);
        return f < n && !std::isnan(haut[f]) ? haut[f] : in.vertices[3 * v + 2];
    };

    // Toit à son altitude
    for (std::size_t v = 0; v < in.vertices.size() / 3; ++v)
        m.vertices[3 * v + 2] = toit(static_cast<std::uint32_t>(v));

    auto ajouter = [&m](float x, float y, float z, std::uint32_t feature) {
        const auto index = static_cast<std::uint32_t>(m.vertices.size() / 3);
        m.vertices.insert(m.vertices.end(), {x, y, z});
        m.featureIds.push_back(feature);
        return index;
    };
    auto volume = [&](std::uint32_t v) { return toit(v) > sol(v); };

    // Côtés du contour (et des trous) : arêtes qui n'appartiennent qu'à un seul triangle
    std::map<std::pair<std::uint32_t, std::uint32_t>, int> aretes;
    auto cle = [](std::uint32_t a, std::uint32_t b) {
        return a < b ? std::make_pair(a, b) : std::make_pair(b, a);
    };
    for (std::size_t t = 0; t + 2 < in.indices.size(); t += 3)
        for (int k = 0; k < 3; ++k)
            ++aretes[cle(in.indices[t + k], in.indices[t + (k + 1) % 3])];

    for (std::size_t t = 0; t + 2 < in.indices.size(); t += 3) {
        // Volume suspendu (base au-dessus du sol) : face du dessous
        const std::uint32_t t0 = in.indices[t], t1 = in.indices[t + 1], t2 = in.indices[t + 2];
        if (volume(t0) && sol(t0) > static_cast<float>(-zOrigine)) {
            std::uint32_t idx[3];
            const std::uint32_t tri[3] = {t0, t1, t2};
            for (int k = 0; k < 3; ++k)
                idx[k] = ajouter(in.vertices[3 * tri[k]], in.vertices[3 * tri[k] + 1],
                                 sol(tri[k]), objet(tri[k]));
            m.indices.insert(m.indices.end(), {idx[0], idx[1], idx[2]});
        }

        // Murs : un rectangle (2 triangles) par côté, du bas jusqu'au haut.
        // Sommets propres à chaque mur : l'ombrage les éclaire séparément du toit.
        for (int k = 0; k < 3; ++k) {
            const std::uint32_t a = in.indices[t + k];
            const std::uint32_t b = in.indices[t + (k + 1) % 3];
            if (aretes[cle(a, b)] != 1) continue;   // arête intérieure : pas de mur
            if (!volume(a) && !volume(b)) continue; // polygone plat : pas de mur

            const float ax = in.vertices[3 * a], ay = in.vertices[3 * a + 1];
            const float bx = in.vertices[3 * b], by = in.vertices[3 * b + 1];
            const std::uint32_t f = objet(a);

            const std::uint32_t a0 = ajouter(ax, ay, sol(a), f);
            const std::uint32_t b0 = ajouter(bx, by, sol(b), f);
            const std::uint32_t b1 = ajouter(bx, by, toit(b), f);
            const std::uint32_t a1 = ajouter(ax, ay, toit(a), f);
            m.indices.insert(m.indices.end(), {a0, b0, b1, a0, b1, a1});
        }
    }
    return out;
}

}  // namespace prep
