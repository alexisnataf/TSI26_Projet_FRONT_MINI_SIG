#pragma once
#include <QImage>
#include <QRectF>
#include "geoback/raster_data.h"

struct RasterImage {
    QImage image;
    QRectF extent;
};

RasterImage rasterToImage(const geoback::RasterData& r);
