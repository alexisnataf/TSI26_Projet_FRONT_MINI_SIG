#pragma once

// Flux OGC (WMS, WMTS, WFS) : lecture des URL et du GetCapabilities.
// Logique pure (pas d'interface) : utilisée par la fenêtre d'import des flux.

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QUrl>

#include <vector>

namespace flux {

enum class Type { Wms, Wmts, Wfs };

QString typeName(Type type);   // « WMS », « WMTS », « WFS »

// Une couche annoncée par le GetCapabilities
struct Layer {
    QString name;          // identifiant à envoyer au serveur (Name / ows:Identifier)
    QString title;         // titre lisible
    QString abstract;      // résumé
    QStringList crs;       // SCR annoncés (WMS : CRS / SRS, hérités ; WFS : DefaultCRS + OtherCRS)
    QStringList styles;
    QStringList formats;
    double wgs84[4] = {0, 0, 0, 0};   // emprise lon/lat : minLon, minLat, maxLon, maxLat
    bool hasBox = false;

    bool supportsCrs(const QString& epsg) const;   // « EPSG:2154 », aussi sous forme d'URN
};

// Type deviné à partir de l'URL : paramètre SERVICE=, sinon le chemin (…/wmts, …/wfs, …/wms).
// false si rien ne permet de le deviner.
bool detectType(const QUrl& url, Type* type);

// URL du service sans les paramètres de requête OGC (SERVICE, REQUEST, VERSION…) ni « ? » final :
// https://data.geopf.fr/wms-r/wms?  ->  https://data.geopf.fr/wms-r/wms
QUrl baseUrl(const QUrl& url);

// URL du GetCapabilities du service
QUrl capabilitiesUrl(const QUrl& url, Type type);

// Couches du document GetCapabilities. Liste vide + *error si le document est une erreur du serveur
// (ServiceExceptionReport, ows:ExceptionReport) ou n'est pas lisible.
std::vector<Layer> parseCapabilities(const QByteArray& xml, Type type, QString* error);

}  // namespace flux
