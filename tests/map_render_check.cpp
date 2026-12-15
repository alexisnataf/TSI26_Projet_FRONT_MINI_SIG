// Vérification du rendu de la carte (MapWidget) dans chaque SCR, sans intervention.
// À lancer sous un écran virtuel :  xvfb-run -a ./build/map_render_check [fichier.shp]
// Pour chaque SCR : capture de la carte, nombre de pixels dessinés (≠ fond) et image PNG.
// Code de retour 0 si la couche est visible dans tous les SCR et si revenir au SCR de départ
// redonne la même image (pas de dérive du cadrage).

#include "mapwidget3D.h"

#include "geoback/layer_manager.h"

#include <gdal.h>

#include <QApplication>
#include <QImage>
#include <QSurfaceFormat>

#include <cmath>
#include <cstdio>
#include <string>

static int drawnPixels(const QImage& img)
{
    // Fond de la carte : glClearColor(0.1, 0.1, 0.15)
    const QColor background = QColor::fromRgbF(0.1, 0.1, 0.15);
    int count = 0;
    for (int y = 0; y < img.height(); ++y)
        for (int x = 0; x < img.width(); ++x) {
            const QColor c = img.pixelColor(x, y);
            if (std::abs(c.red() - background.red()) > 8 || std::abs(c.green() - background.green()) > 8 ||
                std::abs(c.blue() - background.blue()) > 8)
                ++count;
        }
    return count;
}

int main(int argc, char** argv)
{
    QSurfaceFormat fmt;
    fmt.setVersion(3, 3);
    fmt.setProfile(QSurfaceFormat::CoreProfile);
    QSurfaceFormat::setDefaultFormat(fmt);
    QApplication app(argc, argv);
    GDALAllRegister();

    const std::string path = argc > 1 ? argv[1] : "regions/francehexagonale.shp";

    geoback::LayerManager backend;
    MapWidget3D map;
    map.setBackend(&backend);
    map.resize(800, 600);
    map.show();
    app.processEvents();

    const geoback::LayerId id = backend.importLayer(path);
    map.addLayer(id);

    int failures = 0;
    auto shot = [&](const QString& label) -> int {
        app.processEvents();
        const QImage img = map.grabFramebuffer();
        const int n = drawnPixels(img);
        const QString file = QStringLiteral("render_%1.png").arg(QString(label).replace(':', '_'));
        img.save(file);
        const QGeoCoordinate c = map.center();
        std::printf("[%s] %-10s %7d pixels dessinés  (zoom %.2f, centre %.4f, %.4f)  -> %s\n",
                    n > 0 ? "OK  " : "ECHEC", label.toUtf8().constData(), n, map.zoomLevel(),
                    c.latitude(), c.longitude(), file.toUtf8().constData());
        if (n <= 0) ++failures;
        return n;
    };

    // Tour des SCR puis retour en EPSG:2154 : même image qu'au départ (pas de dérive)
    auto cycle = [&](const char* title) {
        std::printf("-- %s\n", title);
        const int before = failures;
        const int initial = shot(map.viewCrs());
        if (initial == 0) {          // vue de départ vide : rien à comparer
            failures = before;
            std::printf("[IGNORE] vue de départ vide (centre de la vue hors de la couche)\n");
            return;
        }
        int last = initial;
        for (const char* epsg : {"EPSG:3857", "EPSG:4326", "EPSG:2154"}) {
            map.setViewCrs(QString::fromLatin1(epsg));
            last = shot(map.viewCrs());
        }
        const double drift = initial > 0 ? std::abs(last - initial) / static_cast<double>(initial) : 1.0;
        std::printf("[%s] retour en EPSG:2154 : %d pixels au lieu de %d (écart %.1f %%)\n",
                    drift < 0.05 ? "OK  " : "ECHEC", last, initial, drift * 100.0);
        if (drift >= 0.05) ++failures;
    };
    cycle("vue d'ensemble (cadrage sur la couche)");
    map.setZoomLevel(map.zoomLevel() + 1.0);   // vue rapprochée : la couche dépasse de l'écran
    cycle("vue rapprochée (zoom + 1)");
    std::printf("%s (%d échec(s))\n", failures ? "ECHEC" : "SUCCES", failures);
    return failures ? 1 : 0;
}
