#ifndef SELECTIONEXPORT_H
#define SELECTIONEXPORT_H

#include <QString>

#include <cstdint>
#include <vector>

#include "geoback/source_descriptor.h"
#include <QDir>
#include <QFileInfo>
#include <QTemporaryDir>

#include <algorithm>
#include <cmath>

#include <cpl_string.h>
#include <gdal_alg.h>
#include <gdal_priv.h>
#include <ogrsf_frmts.h>


// Export de la partie sélectionnée d'une couche vecteur.
// `rows` = numéros des objets sélectionnés (ordre de lecture du fichier d'origine,
// identique aux lignes de la table du backend). Les fonctions renvoient false et remplissent
// *error en cas d'échec ; elles n'écrasent jamais le fichier d'origine.
// Header seul : l'export est utilisé par plusieurs cibles (appli + tests) sans modifier le CMakeLists.
namespace SelectionExport {

namespace {

inline void setError(QString* error, const QString& msg)
{
    if (error) *error = msg;
}

// Chemin sans extension, absolu : sert à vérifier qu'on n'écrase pas la source.
inline QString baseOf(const QString& path)
{
    QFileInfo fi(path);
    return QDir::cleanPath(fi.absoluteDir().absoluteFilePath(fi.completeBaseName()));
}

inline GDALDatasetUniquePtr openSource(const geoback::SourceDescriptor& source, OGRLayer*& layer, QString* error)
{
    layer = nullptr;
    if (source.type != geoback::SourceType::File) {
        setError(error, QObject::tr("Seules les couches issues d'un fichier peuvent être exportées."));
        return nullptr;
    }
    GDALDatasetUniquePtr ds(GDALDataset::Open(source.location.c_str(), GDAL_OF_VECTOR | GDAL_OF_READONLY));
    if (!ds) {
        setError(error, QObject::tr("Source d'origine illisible : %1").arg(QString::fromStdString(source.location)));
        return nullptr;
    }
    layer = source.layerName.empty() ? ds->GetLayer(0) : ds->GetLayerByName(source.layerName.c_str());
    if (!layer) {
        setError(error, QObject::tr("Couche introuvable dans le fichier d'origine."));
        return nullptr;
    }
    return ds;
}

}  // namespace

inline bool toShapefile(const geoback::SourceDescriptor& source, const std::vector<std::uint32_t>& rows,
                 const QString& outPath, QString* error)
{
    if (rows.empty()) { setError(error, QObject::tr("Aucun élément sélectionné.")); return false; }
    if (QFileInfo(outPath).suffix().toLower() != "shp") {
        setError(error, QObject::tr("Le fichier de sortie doit avoir l'extension .shp"));
        return false;
    }
    if (baseOf(outPath) == baseOf(QString::fromStdString(source.location))) {
        setError(error, QObject::tr("Le fichier d'origine ne peut pas être écrasé."));
        return false;
    }

    OGRLayer* srcLayer = nullptr;
    GDALDatasetUniquePtr src = openSource(source, srcLayer, error);
    if (!src) return false;

    // Indicateur par numéro d'objet
    const GIntBig count = srcLayer->GetFeatureCount(TRUE);
    std::vector<char> wanted(static_cast<size_t>(count), 0);
    for (std::uint32_t r : rows)
        if (r < wanted.size()) wanted[r] = 1;

    GDALDriver* driver = GetGDALDriverManager()->GetDriverByName("ESRI Shapefile");
    if (!driver) { setError(error, QObject::tr("Pilote GDAL « ESRI Shapefile » indisponible")); return false; }

    const std::string out = outPath.toStdString();
    if (QFileInfo::exists(outPath)) driver->Delete(out.c_str());   // l'utilisateur a confirmé l'écrasement

    GDALDatasetUniquePtr dst(driver->Create(out.c_str(), 0, 0, 0, GDT_Unknown, nullptr));
    if (!dst) { setError(error, QObject::tr("Création impossible : %1").arg(outPath)); return false; }

    char** opts = CSLSetNameValue(nullptr, "ENCODING", "UTF-8");
    const std::string name = QFileInfo(outPath).completeBaseName().toStdString();
    OGRLayer* dstLayer = dst->CreateLayer(name.c_str(), srcLayer->GetSpatialRef(), srcLayer->GetGeomType(), opts);
    CSLDestroy(opts);
    if (!dstLayer) { setError(error, QObject::tr("Création de la couche impossible.")); return false; }

    OGRFeatureDefn* sd = srcLayer->GetLayerDefn();
    for (int i = 0; i < sd->GetFieldCount(); ++i) {
        OGRFieldDefn f(sd->GetFieldDefn(i));
        if (dstLayer->CreateField(&f) != OGRERR_NONE) {
            setError(error, QObject::tr("Création de la colonne %1 impossible.").arg(f.GetNameRef()));
            return false;
        }
    }

    srcLayer->ResetReading();
    size_t row = 0;
    for (const auto& sf : srcLayer) {
        if (row < wanted.size() && wanted[row]) {
            OGRFeatureUniquePtr nf(OGRFeature::CreateFeature(dstLayer->GetLayerDefn()));
            nf->SetFrom(sf.get());
            if (dstLayer->CreateFeature(nf.get()) != OGRERR_NONE) {
                setError(error, QObject::tr("Écriture de l'objet %1 impossible.").arg(row));
                return false;
            }
        }
        ++row;
    }
    dst->FlushCache();
    return true;
}

inline bool toGeoTiff(const geoback::SourceDescriptor& source, const std::vector<std::uint32_t>& rows,
               const QString& outPath, double pixelSize, QString* error)
{
    if (!(pixelSize > 0.0)) { setError(error, QObject::tr("La taille de pixel doit être positive.")); return false; }

    // 1) la sélection est d'abord écrite dans un shapefile temporaire
    QTemporaryDir tmp;
    if (!tmp.isValid()) { setError(error, QObject::tr("Dossier temporaire indisponible.")); return false; }
    const QString tmpShp = QDir(tmp.path()).filePath("selection.shp");
    if (!toShapefile(source, rows, tmpShp, error)) return false;

    GDALDatasetUniquePtr vec(GDALDataset::Open(tmpShp.toStdString().c_str(), GDAL_OF_VECTOR | GDAL_OF_READONLY));
    OGRLayer* layer = vec ? vec->GetLayer(0) : nullptr;
    if (!layer) { setError(error, QObject::tr("Lecture de la sélection impossible.")); return false; }

    OGREnvelope env;
    if (layer->GetExtent(&env, TRUE) != OGRERR_NONE) {
        setError(error, QObject::tr("Emprise de la sélection introuvable."));
        return false;
    }

    // 2) grille couvrant l'emprise de la sélection (au moins 1 pixel)
    const double w = env.MaxX - env.MinX, h = env.MaxY - env.MinY;
    const double cols = std::max(1.0, std::ceil(w / pixelSize));
    const double rowsPx = std::max(1.0, std::ceil(h / pixelSize));
    constexpr double kMaxSide = 30000.0;
    if (cols > kMaxSide || rowsPx > kMaxSide) {
        setError(error, QObject::tr("Image trop grande (%1 × %2 pixels) : augmente la taille de pixel.")
                            .arg(cols).arg(rowsPx));
        return false;
    }

    GDALDriver* driver = GetGDALDriverManager()->GetDriverByName("GTiff");
    if (!driver) { setError(error, QObject::tr("Pilote GDAL « GTiff » indisponible")); return false; }
    const std::string out = outPath.toStdString();
    if (QFileInfo::exists(outPath)) driver->Delete(out.c_str());

    char** co = CSLSetNameValue(nullptr, "COMPRESS", "LZW");
    GDALDatasetUniquePtr ras(driver->Create(out.c_str(), static_cast<int>(cols), static_cast<int>(rowsPx),
                                            1, GDT_Byte, co));
    CSLDestroy(co);
    if (!ras) { setError(error, QObject::tr("Création du GeoTIFF impossible : %1").arg(outPath)); return false; }

    double gt[6] = {env.MinX, pixelSize, 0.0, env.MaxY, 0.0, -pixelSize};
    ras->SetGeoTransform(gt);
    if (const OGRSpatialReference* srs = layer->GetSpatialRef()) {
        char* wkt = nullptr;
        srs->exportToWkt(&wkt);
        if (wkt) { ras->SetProjection(wkt); CPLFree(wkt); }
    }
    GDALRasterBand* band = ras->GetRasterBand(1);
    band->SetNoDataValue(0.0);
    band->Fill(0.0);

    // 3) rasterisation : 1 sur tous les pixels touchés (visible aussi pour points et lignes)
    int bands[1] = {1};
    double burn[1] = {1.0};
    OGRLayerH layers[1] = {OGRLayer::ToHandle(layer)};
    char** ro = CSLSetNameValue(nullptr, "ALL_TOUCHED", "TRUE");
    const CPLErr err = GDALRasterizeLayers(GDALDataset::ToHandle(ras.get()), 1, bands, 1, layers,
                                           nullptr, nullptr, burn, ro, nullptr, nullptr);
    CSLDestroy(ro);
    if (err != CE_None) { setError(error, QObject::tr("Rasterisation impossible.")); return false; }

    ras->FlushCache();
    return true;
}

}  // namespace SelectionExport

#endif // SELECTIONEXPORT_H
