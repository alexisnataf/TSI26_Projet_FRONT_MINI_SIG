#include "sld.h"
#include <QXmlStreamReader>

namespace sld {

QString toSld(const LayerStyle& style, const QString& layerName)
{
    QString fill;
    if (style.fillEnabled) {
        fill = QString("<Fill><CssParameter name=\"fill\">%1</CssParameter></Fill>")
                   .arg(style.fill.name());
    }

    QString stroke;
    if (style.strokeEnabled) {
        stroke = QString("<Stroke><CssParameter name=\"stroke\">%1</CssParameter>"
                         "<CssParameter name=\"stroke-width\">%2</CssParameter></Stroke>")
                     .arg(style.stroke.name())
                     .arg(style.strokeWidth);
    }

    return QString(
               "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
               "<StyledLayerDescriptor version=\"1.0.0\" xmlns=\"http://www.opengis.net/sld\" "
               "xmlns:ogc=\"http://www.opengis.net/ogc\">"
               "<NamedLayer>"
               "<Name>%1</Name>"
               "<UserStyle><FeatureTypeStyle><Rule>"
               "<PolygonSymbolizer>%2%3</PolygonSymbolizer>"
               "</Rule></FeatureTypeStyle></UserStyle>"
               "</NamedLayer>"
               "</StyledLayerDescriptor>"
               ).arg(layerName, fill, stroke);
}

LayerStyle fromSld(const QString& sldText, bool* ok)
{
    LayerStyle s;
    QXmlStreamReader xml(sldText);
    QString ctx;

    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement()) {
            const QString n = xml.name().toString();
            if (n == QLatin1String("Fill")) {
                ctx = QStringLiteral("fill");
                s.fillEnabled = true;
            } else if (n == QLatin1String("Stroke")) {
                ctx = QStringLiteral("stroke");
                s.strokeEnabled = true;
            } else if (n == QLatin1String("CssParameter") || n == QLatin1String("SvgParameter")) {
                const QString p = xml.attributes().value(QLatin1String("name")).toString();
                const QString v = xml.readElementText();
                if (ctx == QLatin1String("fill") && p == QLatin1String("fill")) s.fill = QColor(v);
                if (ctx == QLatin1String("stroke") && p == QLatin1String("stroke")) s.stroke = QColor(v);
                if (ctx == QLatin1String("stroke") && p == QLatin1String("stroke-width")) s.strokeWidth = v.toDouble();
            }
        } else if (xml.isEndElement()) {
            const QString n = xml.name().toString();
            if (n == QLatin1String("Fill") || n == QLatin1String("Stroke"))
                ctx.clear();
        }
    }

    if (ok) *ok = !xml.hasError();
    return s;
}
}
