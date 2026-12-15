#include "rasterimage.h"
#include <cstddef>

static uchar toByte(float v) {
    return static_cast<uchar>(v < 0.f ? 0.f : (v > 255.f ? 255.f : v));
}

RasterImage rasterToImage(const geoback::RasterData& r) {
    RasterImage out;
    const int w = r.width, h = r.height, n = r.layer_count;
    QImage img(w, h, QImage::Format_RGBA8888);
    for (int y = 0; y < h; ++y) {
        uchar* line = img.scanLine(y);
        for (int x = 0; x < w; ++x) {
            const std::size_t i = static_cast<std::size_t>(y) * w + x;
            uchar R, G, B, A = 255;
            if (n >= 3) {
                R = toByte(r.pixels[0][i]);
                G = toByte(r.pixels[1][i]);
                B = toByte(r.pixels[2][i]);
                if (n >= 4) A = toByte(r.pixels[3][i]);
            } else {
                R = G = B = toByte(r.pixels[0][i]);
                if (n == 2) A = toByte(r.pixels[1][i]);
            }
            line[4 * x]     = R;
            line[4 * x + 1] = G;
            line[4 * x + 2] = B;
            line[4 * x + 3] = A;
        }
    }
    out.image = img;
    out.extent = QRectF(r.extent[0], r.extent[1],
                        r.extent[2] - r.extent[0], r.extent[3] - r.extent[1]);
    return out;
}
