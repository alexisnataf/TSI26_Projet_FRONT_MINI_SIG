# Mini-GIS front-end

Qt5 application of the TSI26 2D/3D mini-GIS project: user interface, map, layer panel and processing tools.

## Link with the back-end

The application uses the geoback library (downloaded by CMake with FetchContent).

It mainly goes through the class `geoback::LayerManager`, which reads the data and sends an event when a layer is added or removed.

## Main classes

- MainWindow: creates the interface and connects all the parts.
- MapWidget: OpenGL map (drawing, navigation, identification).
- MapSelection: selection of features on the map (rectangle, invert).
- LayerPanel: list of layers.
- LayerManager: order and visibility of the layers (it's a front-end class, not the one from geoback).
- IconBar: toolbar under the menu bar.
- BottomBar: extent, coordinates, zoom, rotation, tilt and CRS at the bottom of the window.
- BV... and BR... classes: one dialog per vector or raster processing tool.
