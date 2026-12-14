#include "rasterimport.h"

#include <QFileInfo>

#include <cpl_error.h>
#include <gdal.h>

namespace rasterimport {

bool check(const QString& path, QString* error)
{
    const auto fail = [&](const QString& message) {
        if (error) *error = message;
        return false;
    };

    const QString ext = QFileInfo(path).suffix().toLower();
    if (ext != "tif" && ext != "tiff")
        return fail(QStringLiteral("Seuls les fichiers GeoTIFF (.tif, .tiff) sont acceptés pour les rasters."));

    GDALAllRegister();                       // sans effet si déjà fait
    CPLErrorReset();
    GDALDatasetH ds = GDALOpenEx(path.toUtf8().constData(), GDAL_OF_RASTER | GDAL_OF_READONLY,
                                 nullptr, nullptr, nullptr);
    if (!ds) {
        const QString detail = QString::fromUtf8(CPLGetLastErrorMsg()).trimmed();
        return fail(detail.isEmpty() ? QStringLiteral("Fichier raster illisible ou corrompu.")
                                     : QStringLiteral("Fichier raster illisible : %1").arg(detail));
    }

    const int bands = GDALGetRasterCount(ds);
    GDALClose(ds);
    if (bands < 1)
        return fail(QStringLiteral("Le fichier ne contient aucune bande raster."));
    return true;
}

}  // namespace rasterimport
