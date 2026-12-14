// Vérification en console du module SCR (src/crs.cpp), sans interface graphique.
// Usage : crs_check [fichier.shp]   (par défaut regions/francehexagonale.shp, en WGS 84)
// Code de retour 0 si toutes les vérifications passent.

#include "crs.h"

#include "geoback/layer_manager.h"
#include "geoback/vector_data.h"

#include <gdal.h>

#include <QFile>
#include <QString>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

static int g_failures = 0;

static void check(bool ok, const QString& what)
{
    std::printf("[%s] %s\n", ok ? "OK  " : "ECHEC", what.toUtf8().constData());
    if (!ok) ++g_failures;
}

static QString extentText(const geoback::VectorData& d)
{
    return QStringLiteral("x %1 .. %2, y %3 .. %4")
        .arg(d.extent[0], 0, 'f', 2).arg(d.extent[2], 0, 'f', 2)
        .arg(d.extent[1], 0, 'f', 2).arg(d.extent[3], 0, 'f', 2);
}

static bool inside(const geoback::VectorData& d, double x0, double x1, double y0, double y1)
{
    return d.extent[0] >= x0 && d.extent[2] <= x1 && d.extent[1] >= y0 && d.extent[3] <= y1;
}

int main(int argc, char** argv)
{
    GDALAllRegister();
    const std::string path = argc > 1 ? argv[1] : "regions/francehexagonale.shp";

    // --- 1. Identification des SCR ---
    for (const QString& epsg : crs::supportedCrs())
        check(crs::identifySupportedCrs(crs::wktFor(epsg)) == epsg,
              QStringLiteral("identification de %1").arg(epsg));
    check(crs::identifySupportedCrs(crs::wktFor(QStringLiteral("EPSG:27572"))).isEmpty(),
          QStringLiteral("EPSG:27572 (Lambert II) non reconnu"));

    QFile prj(QString::fromStdString(path).replace(QStringLiteral(".shp"), QStringLiteral(".prj")));
    if (prj.open(QIODevice::ReadOnly)) {
        const std::string esri = prj.readAll().toStdString();
        check(crs::identifySupportedCrs(esri) == QLatin1String("EPSG:4326"),
              QStringLiteral(".prj ESRI identifié en EPSG:4326"));
    }

    // --- 2. Chargement de la couche par le backend ---
    geoback::LayerManager manager;
    geoback::LayerId id;
    try {
        id = manager.importLayer(path);
    } catch (const std::exception& e) {
        std::printf("Import impossible : %s\n", e.what());
        return 2;
    }
    const geoback::VectorData& original = manager.getVectorData(id);
    const QString source = crs::identifySupportedCrs(original.crsWkt);
    std::printf("Couche %s\n  SCR identifié : %s\n  emprise : %s\n", path.c_str(),
                source.isEmpty() ? "(inconnu)" : source.toUtf8().constData(),
                extentText(original).toUtf8().constData());
    check(!source.isEmpty(), QStringLiteral("SCR de la couche identifié"));
    if (source.isEmpty()) return 1;

    // --- 3. Reprojection dans chaque SCR ---
    struct Expected { QString epsg; double x0, x1, y0, y1; };
    const Expected expected[] = {
        {QStringLiteral("EPSG:2154"),  0.0, 1300000.0, 6000000.0, 7200000.0},
        {QStringLiteral("EPSG:3857"), -700000.0, 1200000.0, 5000000.0, 6700000.0},
        {QStringLiteral("EPSG:4326"), -6.0, 10.0, 41.0, 52.0},
    };
    for (const Expected& e : expected) {
        geoback::VectorData d = original;
        QString error;
        const bool ok = crs::reprojectVectorData(d, source, e.epsg, &error);
        std::printf("  -> %s : %s %s\n", e.epsg.toUtf8().constData(),
                    ok ? "ok" : "échec", (ok ? extentText(d) : error).toUtf8().constData());
        check(ok && inside(d, e.x0, e.x1, e.y0, e.y1),
              QStringLiteral("reprojection vers %1 dans l'emprise attendue").arg(e.epsg));
        check(ok && crs::identifySupportedCrs(d.crsWkt) == e.epsg,
              QStringLiteral("crsWkt mis à jour en %1").arg(e.epsg));
    }

    // --- 4. Aller-retour 4326 -> 2154 -> 3857 -> 4326 : on retrouve l'emprise d'origine ---
    geoback::VectorData d = original;
    bool ok = crs::reprojectVectorData(d, source, QStringLiteral("EPSG:2154"))
           && crs::reprojectVectorData(d, QStringLiteral("EPSG:2154"), QStringLiteral("EPSG:3857"))
           && crs::reprojectVectorData(d, QStringLiteral("EPSG:3857"), source);
    double maxGap = 0.0;
    for (int i = 0; i < 4; ++i) maxGap = std::max(maxGap, std::abs(d.extent[i] - original.extent[i]));
    std::printf("  aller-retour : écart max d'emprise %.8f\n", maxGap);
    check(ok && maxGap < 1e-5, QStringLiteral("aller-retour sans dérive"));

    std::printf("%s (%d échec(s))\n", g_failures ? "ECHEC" : "SUCCES", g_failures);
    return g_failures ? 1 : 0;
}
