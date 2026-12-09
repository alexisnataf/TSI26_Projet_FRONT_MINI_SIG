#pragma once

#include "geoback/attribute_table.h"

#include <QDialog>

class AttributeTableDialog : public QDialog
{
public:
    AttributeTableDialog(const QString& layerName, const geoback::AttributeTable& table,
                         QWidget* parent = nullptr);
};
