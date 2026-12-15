#ifndef SLD_H
#define SLD_H

#include "layerstyle.h"
#include <QString>

namespace sld {

QString toSld(const LayerStyle& style, const QString& layerName);

LayerStyle fromSld(const QString& sldText, bool* ok = nullptr);

}

#endif // SLD_H
