#include "BoxLayerInfo.h"

#include <QHeaderView>
#include <QTableWidget>
#include <QVBoxLayout>

BoxLayerInfo::BoxLayerInfo(const QString& layerName, const geoback::AttributeTable& table,
                           std::size_t rowIndex, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Attributs — %1").arg(layerName));
    setWindowFlag(Qt::Window, true);
    resize(520, 360);

    auto* layout = new QVBoxLayout(this);
    auto* attributes = new QTableWidget(this);
    attributes->setColumnCount(2);
    attributes->setHorizontalHeaderLabels({tr("Attribut"), tr("Valeur")});
    attributes->setRowCount(static_cast<int>(table.fields.size()));
    attributes->setEditTriggers(QAbstractItemView::NoEditTriggers);
    attributes->setSelectionBehavior(QAbstractItemView::SelectRows);
    attributes->setAlternatingRowColors(true);

    const auto& values = table.rows[rowIndex];
    for (std::size_t column = 0; column < table.fields.size(); ++column) {
        attributes->setItem(static_cast<int>(column), 0,
                             new QTableWidgetItem(QString::fromStdString(table.fields[column])));
        const QString value = column < values.size()
                                  ? QString::fromStdString(values[column])
                                  : QString();
        attributes->setItem(static_cast<int>(column), 1, new QTableWidgetItem(value));
    }

    attributes->horizontalHeader()->setStretchLastSection(true);
    attributes->verticalHeader()->setVisible(false);
    layout->addWidget(attributes);
}