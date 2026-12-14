#ifndef BOXLAYERINFO_H
#define BOXLAYERINFO_H

#include "geoback/attribute_table.h"

#include <QDialog>
#include <QString>

#include <cstddef>

class BoxLayerInfo : public QDialog
{
    Q_OBJECT

public:
    BoxLayerInfo(const QString& layerName, const geoback::AttributeTable& table,
                 std::size_t rowIndex, QWidget* parent = nullptr);

};

#endif // BOXLAYERINFO_H