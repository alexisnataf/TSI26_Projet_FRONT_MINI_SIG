#pragma once

// Formats de couches acceptés par le SIG : une seule liste, utilisée par toutes les façons
// d'ajouter une couche (icône « Importer une couche », menu Couche > Importer une couche...).

#include <QFileInfo>
#include <QString>
#include <QStringList>

namespace layerformats {

// Catégories proposées à l'import
enum class Kind { Vector, City3D, Raster };

// Motifs de fichiers par catégorie
inline QString patterns(Kind kind)
{
    switch (kind) {
    case Kind::Vector: return QStringLiteral("*.shp *.gpkg *.geojson *.json");
    // GML / CityGML : le backend reconnaît un CityGML à son contenu (bâtiments 3D),
    // un GML simple passe par le pilote GML de GDAL
    case Kind::City3D: return QStringLiteral("*.gml *.citygml *.xml");
    case Kind::Raster: return QStringLiteral("*.tif *.tiff");
    }
    return {};
}

// Filtre de QFileDialog pour une catégorie : le groupe complet puis chaque format
inline QString filter(Kind kind)
{
    switch (kind) {
    case Kind::Vector:
        return QStringLiteral("Couches vecteur (%1);;Shapefile (*.shp);;GeoPackage (*.gpkg);;"
                              "GeoJSON (*.geojson *.json)").arg(patterns(kind));
    case Kind::City3D:
        return QStringLiteral("Couches 3D (%1);;GML (*.gml *.xml);;CityGML (*.gml *.citygml *.xml)")
            .arg(patterns(kind));
    case Kind::Raster:
        return QStringLiteral("Raster GeoTIFF (%1)").arg(patterns(kind));
    }
    return {};
}

// Filtre « tous les formats acceptés », suivi d'un filtre par catégorie
inline QString allFilter()
{
    return QStringLiteral("Toutes les couches (%1 %2 %3);;Vecteur (%1);;3D — GML, CityGML (%2);;"
                          "Raster GeoTIFF (%3)")
        .arg(patterns(Kind::Vector), patterns(Kind::City3D), patterns(Kind::Raster));
}

// Un fichier raster s'importe autrement (GeoTIFF) : on le reconnaît à son extension
inline bool isRaster(const QString& path)
{
    const QString ext = QFileInfo(path).suffix().toLower();
    return ext == QLatin1String("tif") || ext == QLatin1String("tiff");
}

}  // namespace layerformats
