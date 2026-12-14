#include "attribute_table_dialog.h"

#include <QAbstractTableModel>
#include <QDialogButtonBox>
#include <QLabel>
#include <QTableView>
#include <QVBoxLayout>

namespace {

class AttributeTableModel : public QAbstractTableModel
{
public:
    AttributeTableModel(const geoback::AttributeTable& table, QObject* parent)
        : QAbstractTableModel(parent), m_table(table)
    {}

    int rowCount(const QModelIndex& parent) const override
    {
        return parent.isValid() ? 0 : static_cast<int>(m_table.rows.size());
    }

    int columnCount(const QModelIndex& parent) const override
    {
        return parent.isValid() ? 0 : static_cast<int>(m_table.fields.size());
    }

    QVariant data(const QModelIndex& index, int role) const override
    {
        if (role != Qt::DisplayRole || !checkIndex(index, CheckIndexOption::IndexIsValid)) return {};

        const auto& row = m_table.rows[index.row()];
        const auto column = static_cast<std::size_t>(index.column());
        return column < row.size() ? QVariant(QString::fromStdString(row[column])) : QVariant();
    }

    QVariant headerData(int section, Qt::Orientation orientation, int role) const override
    {
        if (role == Qt::DisplayRole && orientation == Qt::Horizontal &&
            section >= 0 && section < columnCount({})) {
            return QString::fromStdString(m_table.fields[section]);
        }
        return QAbstractTableModel::headerData(section, orientation, role);
    }

private:
    geoback::AttributeTable m_table;  // Copie indépendante de la durée de vie de la couche.
};

}  // namespace

AttributeTableDialog::AttributeTableDialog(const QString& layerName,
                                           const geoback::AttributeTable& table, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Table attributaire — %1").arg(layerName));
    setAttribute(Qt::WA_DeleteOnClose);
    resize(740, 450);

    auto* layout = new QVBoxLayout(this);
    auto* view = new QTableView(this);
    view->setModel(new AttributeTableModel(table, view));
    view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    view->setSelectionBehavior(QAbstractItemView::SelectRows);
    view->setAlternatingRowColors(true);
    layout->addWidget(view);

    if (table.fields.empty()) {
        layout->addWidget(new QLabel(tr("Cette couche ne contient aucun champ attributaire."), this));
    }

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::close);
    layout->addWidget(buttons);
}
