#include "fluxcapabilities.h"

#include <QRegularExpression>
#include <QUrlQuery>
#include <QVector>
#include <QXmlStreamReader>

namespace flux {

namespace {

// Paramètres de requête OGC retirés de l'URL de base (comparaison insensible à la casse)
const QStringList kOgcParams = {
    "service", "request", "version", "acceptversions", "sections", "updatesequence",
    "acceptformats", "layers", "layer", "typename", "typenames", "bbox", "crs", "srs",
    "width", "height", "format", "styles", "style", "tilematrixset", "tilematrix",
    "tilerow", "tilecol", "outputformat"};

// Code EPSG d'un SCR écrit « EPSG:2154 », « urn:ogc:def:crs:EPSG::2154 »,
// « http://www.opengis.net/def/crs/EPSG/0/2154 » ; vide si ce n'est pas un code EPSG
QString epsgCode(const QString& crs)
{
    static const QRegularExpression re(QStringLiteral("EPSG[:/]+(?:[0-9.]*[:/]+)?([0-9]+)\\s*$"),
                                       QRegularExpression::CaseInsensitiveOption);
    const auto m = re.match(crs.trimmed());
    return m.hasMatch() ? m.captured(1) : QString();
}

// « lon lat » -> deux nombres
bool corner(const QString& text, double* x, double* y)
{
    const QStringList parts = text.simplified().split(' ');
    if (parts.size() < 2) return false;
    bool okX = false, okY = false;
    *x = parts[0].toDouble(&okX);
    *y = parts[1].toDouble(&okY);
    return okX && okY;
}

}  // namespace

QString typeName(Type type)
{
    switch (type) {
    case Type::Wms:  return QStringLiteral("WMS");
    case Type::Wmts: return QStringLiteral("WMTS");
    case Type::Wfs:  return QStringLiteral("WFS");
    }
    return {};
}

bool Layer::supportsCrs(const QString& epsg) const
{
    const QString wanted = epsgCode(epsg);
    for (const QString& c : crs)
        if (epsgCode(c) == wanted) return true;
    return false;
}

bool detectType(const QUrl& url, Type* type)
{
    // 1. Paramètre SERVICE= de l'URL
    const QUrlQuery query(url);
    for (const auto& item : query.queryItems()) {
        if (item.first.compare(QLatin1String("service"), Qt::CaseInsensitive) != 0) continue;
        const QString s = item.second.trimmed().toUpper();
        if (s == QLatin1String("WMS"))  { *type = Type::Wms;  return true; }
        if (s == QLatin1String("WMTS")) { *type = Type::Wmts; return true; }
        if (s == QLatin1String("WFS"))  { *type = Type::Wfs;  return true; }
    }
    // 2. Le chemin : …/wmts, …/wfs/ows, …/wms-r/wms (WMTS testé avant WMS : « wmts » contient « wms »)
    const QString path = url.path().toLower();
    if (path.contains(QLatin1String("wmts"))) { *type = Type::Wmts; return true; }
    if (path.contains(QLatin1String("wfs")))  { *type = Type::Wfs;  return true; }
    if (path.contains(QLatin1String("wms")))  { *type = Type::Wms;  return true; }
    return false;
}

QUrl baseUrl(const QUrl& url)
{
    QUrl out(url);
    QUrlQuery query(url);
    QUrlQuery kept;
    for (const auto& item : query.queryItems(QUrl::FullyDecoded)) {
        if (!kOgcParams.contains(item.first.toLower()))
            kept.addQueryItem(item.first, item.second);
    }
    out.setFragment(QString());
    if (kept.isEmpty()) out.setQuery(QString());   // plus de « ? » final
    else out.setQuery(kept);
    return out;
}

QUrl capabilitiesUrl(const QUrl& url, Type type)
{
    QUrl out = baseUrl(url);
    QUrlQuery query(out);
    query.addQueryItem(QStringLiteral("SERVICE"), typeName(type));
    query.addQueryItem(QStringLiteral("REQUEST"), QStringLiteral("GetCapabilities"));
    if (type == Type::Wms) query.addQueryItem(QStringLiteral("VERSION"), QStringLiteral("1.3.0"));
    out.setQuery(query);
    return out;
}

std::vector<Layer> parseCapabilities(const QByteArray& xml, Type type, QString* error)
{
    std::vector<Layer> layers;
    QXmlStreamReader r(xml);
    QVector<QString> stack;                 // noms locaux des éléments ouverts

    // WMS : couches imbriquées ; chaque niveau hérite des SCR et de l'emprise du parent
    struct Frame { Layer layer; };
    QVector<Frame> wmsFrames;
    Layer current;                          // WMTS / WFS : couche en cours de lecture
    bool inLayer = false;
    QStringList exceptions;                 // message d'erreur du serveur
    bool exceptionReport = false;

    const QString layerTag = type == Type::Wfs ? QStringLiteral("FeatureType") : QStringLiteral("Layer");

    auto parentIs = [&](const char* name) {
        return stack.size() >= 2 && stack[stack.size() - 2] == QLatin1String(name);
    };

    while (!r.atEnd()) {
        r.readNext();
        if (r.isStartElement()) {
            const QString name = r.name().toString();
            stack.push_back(name);

            if (stack.size() == 1 && (name == QLatin1String("ServiceExceptionReport") ||
                                      name == QLatin1String("ExceptionReport"))) {
                exceptionReport = true;
                continue;
            }
            if (exceptionReport) {
                if (name == QLatin1String("ServiceException") || name == QLatin1String("ExceptionText")) {
                    const QString t = r.readElementText(QXmlStreamReader::IncludeChildElements).simplified();
                    if (!t.isEmpty()) exceptions << t;
                    stack.pop_back();
                }
                continue;
            }

            if (name == layerTag) {
                if (type == Type::Wms) {
                    Frame f;
                    if (!wmsFrames.isEmpty()) {     // héritage du parent
                        const Layer& p = wmsFrames.back().layer;
                        f.layer.crs = p.crs;
                        f.layer.hasBox = p.hasBox;
                        std::copy(p.wgs84, p.wgs84 + 4, f.layer.wgs84);
                    }
                    wmsFrames.push_back(f);
                } else if (type == Type::Wfs || parentIs("Contents")) {
                    current = Layer();
                    inLayer = true;
                }
                continue;
            }

            Layer* target = nullptr;
            if (type == Type::Wms && !wmsFrames.isEmpty()) target = &wmsFrames.back().layer;
            else if (inLayer) target = &current;
            if (!target) continue;

            const bool direct = parentIs(type == Type::Wfs ? "FeatureType" : "Layer");
            auto text = [&] {
                const QString t = r.readElementText(QXmlStreamReader::IncludeChildElements).trimmed();
                stack.pop_back();
                return t;
            };

            // WMTS : ows:Identifier ; WMS / WFS : Name (en WMS, <Identifier authority=…> est autre chose)
            const bool idTag = name == QLatin1String("Name") ||
                               (type == Type::Wmts && name == QLatin1String("Identifier"));
            if (direct && idTag) {
                target->name = text();
            } else if (direct && name == QLatin1String("Title")) {
                target->title = text();
            } else if (direct && name == QLatin1String("Abstract")) {
                target->abstract = text();
            } else if (direct && (name == QLatin1String("CRS") || name == QLatin1String("SRS") ||
                                  name == QLatin1String("DefaultCRS") || name == QLatin1String("DefaultSRS") ||
                                  name == QLatin1String("OtherCRS") || name == QLatin1String("OtherSRS"))) {
                // WMS 1.1.1 : plusieurs SRS séparés par des espaces dans un seul élément
                for (const QString& c : text().split(QRegularExpression(QStringLiteral("\\s+")),
                                                     Qt::SkipEmptyParts))
                    if (!target->crs.contains(c)) target->crs << c;
            } else if (direct && name == QLatin1String("Format")) {
                target->formats << text();
            } else if (name == QLatin1String("Name") || name == QLatin1String("Identifier")) {
                if (parentIs("Style")) target->styles << text();
            } else if (direct && name == QLatin1String("EX_GeographicBoundingBox")) {
                target->hasBox = false;             // lu élément par élément ci-dessous
            } else if (parentIs("EX_GeographicBoundingBox")) {
                const double v = text().toDouble();
                if (name == QLatin1String("westBoundLongitude")) target->wgs84[0] = v;
                else if (name == QLatin1String("southBoundLatitude")) target->wgs84[1] = v;
                else if (name == QLatin1String("eastBoundLongitude")) target->wgs84[2] = v;
                else if (name == QLatin1String("northBoundLatitude")) { target->wgs84[3] = v; target->hasBox = true; }
            } else if (direct && (name == QLatin1String("LatLonBoundingBox") ||
                                  name == QLatin1String("LatLongBoundingBox"))) {
                const auto a = r.attributes();       // WMS 1.1.1 / WFS 1.0
                target->wgs84[0] = a.value(QLatin1String("minx")).toDouble();
                target->wgs84[1] = a.value(QLatin1String("miny")).toDouble();
                target->wgs84[2] = a.value(QLatin1String("maxx")).toDouble();
                target->wgs84[3] = a.value(QLatin1String("maxy")).toDouble();
                target->hasBox = true;
            } else if (parentIs("WGS84BoundingBox")) {
                double x = 0, y = 0;
                const bool lower = name == QLatin1String("LowerCorner");
                if (corner(text(), &x, &y)) {
                    target->wgs84[lower ? 0 : 2] = x;
                    target->wgs84[lower ? 1 : 3] = y;
                    if (!lower) target->hasBox = true;
                }
            }
        } else if (r.isEndElement()) {
            const QString name = stack.isEmpty() ? QString() : stack.back();
            if (!stack.isEmpty()) stack.pop_back();
            if (exceptionReport || name != layerTag) continue;

            if (type == Type::Wms && !wmsFrames.isEmpty()) {
                const Layer l = wmsFrames.back().layer;
                wmsFrames.pop_back();
                if (!l.name.isEmpty()) layers.push_back(l);   // couche sans Name : simple groupe
            } else if (inLayer) {
                if (!current.name.isEmpty()) layers.push_back(current);
                inLayer = false;
            }
        }
    }

    if (exceptionReport) {
        if (error) *error = exceptions.isEmpty() ? QStringLiteral("Le serveur a renvoyé une erreur.")
                                                 : exceptions.join('\n');
        return {};
    }
    if (r.hasError()) {
        if (error) *error = QStringLiteral("Réponse illisible (%1, ligne %2).")
                                .arg(r.errorString()).arg(r.lineNumber());
        return {};
    }
    if (layers.empty() && error)
        *error = QStringLiteral("Aucune couche %1 dans la réponse du serveur.").arg(typeName(type));
    return layers;
}

}  // namespace flux
