import QtQuick 2.15
import QtLocation 5.15
import QtPositioning 5.15

Map {
    id: map
    anchors.fill: parent
    plugin: Plugin { name: "osm" }

    // GeoTIFF géoréférencé (QQuickImageProvider)
    MapQuickItem {
        id: geotiffLayer
        coordinate: geoTiffController.topLeft
        anchorPoint: Qt.point(0, 0)

        sourceItem: Image {
            source: "" // source geotiff
            // Recalcul niv zoom
            property point tlScreen: map.fromCoordinate(geoTiffController.topLeft, false)
            property point brScreen: map.fromCoordinate(geoTiffController.bottomRight, false)
            width: Math.abs(brScreen.x - tlScreen.x)
            height: Math.abs(brScreen.y - tlScreen.y)
            opacity: 0.85
        }
    }

    // Shapefile
    MapItemView {
        model: shpModel
        delegate: MapPolygon {
            path: model.featurePath
            color: "#33ff5500"
            border.color: "#ff5500"
            border.width: 2
        }
    }
}
