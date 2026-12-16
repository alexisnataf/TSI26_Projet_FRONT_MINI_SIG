#include "fluxfetch.h"

#include <cpl_conv.h>
#include <cpl_error.h>
#include <cpl_string.h>
#include <gdal_priv.h>
#include <gdal_utils.h>
#include <ogr_spatialref.h>

#include <cpl_http.h>
#include <cpl_vsi.h>

#include <atomic>
#include <cstddef>
#include <cstdio>
#include <mutex>
#include <vector>

namespace fluxfetch {

namespace {

void ensureGdal()
{
    static std::once_flag once;
    std::call_once(once, [] { GDALAllRegister(); });
}

std::string lastError(const char* fallback)
{
    const char* m = CPLGetLastErrorMsg();
    return (m && *m) ? std::string(m) : std::string(fallback);
}

std::string number(double v)
{
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.3f", v);
    return buf;
}

// Réglages réseau propres au thread appelant (GDAL les lit à chaque requête)
void configureHttp()
{
    CPLSetThreadLocalConfigOption("GDAL_HTTP_TIMEOUT", "30");
    CPLSetThreadLocalConfigOption("GDAL_HTTP_USERAGENT", "TSI26-MiniSIG/1.0 (GDAL)");
}

// Lit toutes les bandes de ds (déjà à la taille voulue) en float, comme le backend
bool readBands(GDALDataset& ds, int width, int height, geoback::RasterData* out, std::string* error)
{
    const int bands = ds.GetRasterCount();
    if (bands == 0) { if (error) *error = "Image vide"; return false; }

    out->width = width;
    out->height = height;
    out->layer_count = bands;
    out->pixels.clear();
    const std::size_t size = static_cast<std::size_t>(width) * height;
    for (int b = 1; b <= bands; ++b) {
        out->pixels.emplace_back(size, 0.0f);
        const CPLErr err = ds.GetRasterBand(b)->RasterIO(
            GF_Read, 0, 0, ds.GetRasterXSize(), ds.GetRasterYSize(),
            out->pixels.back().data(), width, height, GDT_Float32, 0, 0);
        if (err != CE_None) {
            if (error) *error = lastError("Lecture de l'image impossible");
            return false;
        }
    }
    // Gris + alpha : étendu en R = V = B pour avoir toujours du RGBA
    if (bands == 2) {
        std::vector<float> grey = out->pixels[0];
        std::vector<float> alpha = std::move(out->pixels[1]);
        out->pixels = {grey, grey, grey, std::move(alpha)};
        out->layer_count = 4;
    }
    return true;
}

void georeference(const Request& r, geoback::RasterData* out)
{
    for (int i = 0; i < 4; ++i) out->extent[i] = r.bbox[i];
    out->x_upper_left = r.bbox[0];
    out->y_upper_left = r.bbox[3];
    out->we_resolution = (r.bbox[2] - r.bbox[0]) / r.width;
    out->ns_resolution = -(r.bbox[3] - r.bbox[1]) / r.height;
    out->row_rotation = 0.0;
    out->column_rotation = 0.0;
    OGRSpatialReference lambert93;
    lambert93.importFromEPSG(2154);
    char* wkt = nullptr;
    lambert93.exportToWkt(&wkt);
    if (wkt) { out->crsWkt = wkt; CPLFree(wkt); }
}

}  // namespace

std::string wmsGetMapUrl(const Request& r)
{
    // En WMS 1.3.0, EPSG:2154 s'écrit X puis Y (comme le backend, testé sur la Géoplateforme)
    std::string url = r.url;
    while (!url.empty() && (url.back() == '?' || url.back() == '&')) url.pop_back();
    url += url.find('?') == std::string::npos ? '?' : '&';
    return url + "SERVICE=WMS&VERSION=1.3.0&REQUEST=GetMap&LAYERS=" + r.layer +
           "&STYLES=&CRS=EPSG:2154&FORMAT=image/png&TRANSPARENT=TRUE" +
           "&WIDTH=" + std::to_string(r.width) + "&HEIGHT=" + std::to_string(r.height) +
           "&BBOX=" + number(r.bbox[0]) + "," + number(r.bbox[1]) + "," +
                      number(r.bbox[2]) + "," + number(r.bbox[3]);
}

bool fetch(const Request& r, geoback::RasterData* out, std::string* error)
{
    if (r.width <= 0 || r.height <= 0 || !(r.bbox[2] > r.bbox[0]) || !(r.bbox[3] > r.bbox[1])) {
        if (error) *error = "Emprise ou taille d'image invalide";
        return false;
    }
    ensureGdal();
    configureHttp();
    CPLErrorReset();

    if (!r.wmts) {
        // Une seule requête GetMap à la taille exacte (le pilote WMS de GDAL redécoupe en blocs
        // de 1024 px et ignore WIDTH / HEIGHT), image décodée en mémoire
        const char* httpOptions[] = {"TIMEOUT=30", "USERAGENT=TSI26-MiniSIG/1.0 (GDAL)", nullptr};
        CPLHTTPResult* http = CPLHTTPFetch(wmsGetMapUrl(r).c_str(), const_cast<char**>(httpOptions));
        if (!http) { if (error) *error = "Serveur WMS injoignable"; return false; }
        const std::string type = http->pszContentType ? http->pszContentType : "";
        const std::string body(reinterpret_cast<const char*>(http->pabyData), http->nDataLen);
        if (http->nStatus != 0 || http->pszErrBuf || body.empty() ||
            type.find("xml") != std::string::npos || body.rfind("<?xml", 0) == 0) {
            // Réponse d'erreur : le texte du ServiceException est plus parlant que le code HTTP
            std::string msg = http->pszErrBuf ? http->pszErrBuf : "";
            const auto open = body.find("<ServiceException");
            if (open != std::string::npos) {
                const auto start = body.find('>', open);
                const auto end = body.find("</ServiceException", start);
                if (start != std::string::npos && end != std::string::npos)
                    msg = body.substr(start + 1, end - start - 1);
            }
            if (error) *error = msg.empty() ? "Réponse WMS invalide" : msg;
            CPLHTTPDestroyResult(http);
            return false;
        }
        CPLHTTPDestroyResult(http);

        static std::atomic<int> counter{0};
        const std::string mem = "/vsimem/fluxfetch_" + std::to_string(++counter) + ".img";
        VSILFILE* f = VSIFileFromMemBuffer(mem.c_str(),
                                           reinterpret_cast<GByte*>(const_cast<char*>(body.data())),
                                           static_cast<vsi_l_offset>(body.size()), FALSE);
        if (f) VSIFCloseL(f);
        bool ok = false;
        {
            GDALDatasetUniquePtr ds(GDALDataset::Open(mem.c_str(), GDAL_OF_RASTER | GDAL_OF_READONLY));
            if (!ds) { if (error) *error = lastError("Image WMS illisible"); }
            else ok = readBands(*ds, r.width, r.height, out, error);
        }
        VSIUnlink(mem.c_str());
        if (!ok) return false;
        georeference(r, out);
        return true;
    }

    // WMTS : connexion à la couche, puis reprojection en Lambert-93 sur l'emprise exacte (comme gdalwarp)
    std::string connection = "WMTS:" + r.url;
    if (!r.layer.empty()) connection += ",layer=" + r.layer;
    GDALDatasetUniquePtr server(GDALDataset::Open(connection.c_str(), GDAL_OF_RASTER | GDAL_OF_READONLY));
    if (!server || server->GetRasterCount() == 0) {
        if (error) *error = lastError("Serveur WMTS ou couche introuvable");
        return false;
    }

    CPLStringList args;
    args.AddString("-of");    args.AddString("MEM");
    args.AddString("-t_srs"); args.AddString("EPSG:2154");
    args.AddString("-te");
    for (int i = 0; i < 4; ++i) args.AddString(number(r.bbox[i]).c_str());
    args.AddString("-ts");
    args.AddString(std::to_string(r.width).c_str());
    args.AddString(std::to_string(r.height).c_str());
    args.AddString("-r");     args.AddString("bilinear");
    args.AddString("-dstalpha");

    GDALWarpAppOptions* options = GDALWarpAppOptionsNew(args.List(), nullptr);
    if (!options) { if (error) *error = "Options de reprojection invalides"; return false; }
    GDALDatasetH input = GDALDataset::ToHandle(server.get());
    GDALDatasetH warped = GDALWarp("", nullptr, 1, &input, options, nullptr);
    GDALWarpAppOptionsFree(options);
    GDALDatasetUniquePtr result(GDALDataset::FromHandle(warped));
    if (!result) {
        if (error) *error = lastError("Téléchargement des tuiles WMTS impossible");
        return false;
    }
    if (!readBands(*result, r.width, r.height, out, error)) return false;
    georeference(r, out);
    return true;
}

}  // namespace fluxfetch
