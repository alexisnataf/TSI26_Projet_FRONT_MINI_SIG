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

}  

#endif 