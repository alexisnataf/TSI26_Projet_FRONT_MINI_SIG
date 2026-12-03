#include "layerpanel.h"

#include <QAbstractItemModel>
#include <QEvent>
#include <QListWidget>
#include <QMouseEvent>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

LayerPanel::LayerPanel(QWidget* parent) : QWidget(parent)
{
    m_list = new QListWidget;
    m_list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_list->setDragDropMode(QAbstractItemView::InternalMove);
    m_list->setDefaultDropAction(Qt::MoveAction);
    m_list->viewport()->installEventFilter(this);

    auto* toggleBtn = new QPushButton("Tout cocher / décocher");

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(toggleBtn);
    layout->addWidget(m_list);

    connect(toggleBtn, &QPushButton::clicked, this, &LayerPanel::toggleAll);

    connect(m_list, &QListWidget::itemChanged, this, [this](QListWidgetItem* item) {
        if (m_updating) return;
        styleItem(item);
        emit visibilityChanged(item->data(Qt::UserRole).toString(),
                               item->checkState() == Qt::Checked);
    });

    connect(m_list->model(), &QAbstractItemModel::rowsMoved, this, [this] { emitOrder(); });
}

void LayerPanel::addLayer(const QString& id, const QString& name, bool visible)
{
    m_updating = true;
    auto* item = new QListWidgetItem(name, m_list);
    item->setData(Qt::UserRole, id);
    item->setFlags((item->flags() | Qt::ItemIsUserCheckable) & ~Qt::ItemIsDropEnabled);
    item->setCheckState(visible ? Qt::Checked : Qt::Unchecked);
    styleItem(item);
    m_updating = false;
}

void LayerPanel::toggleAll()
{
    const int n = m_list->count();
    if (n == 0) return;

    bool allChecked = true;
    for (int i = 0; i < n; ++i) {
        if (m_list->item(i)->checkState() != Qt::Checked) { allChecked = false; break; }
    }
    const Qt::CheckState target = allChecked ? Qt::Unchecked : Qt::Checked;
    for (int i = 0; i < n; ++i)
        m_list->item(i)->setCheckState(target);
}

void LayerPanel::emitOrder()
{
    QStringList ids;
    for (int i = 0; i < m_list->count(); ++i)
        ids.append(m_list->item(i)->data(Qt::UserRole).toString());
    emit orderChanged(ids);
}

void LayerPanel::styleItem(QListWidgetItem* item)
{
    const bool wasUpdating = m_updating;
    m_updating = true;
    item->setForeground(item->checkState() == Qt::Checked ? palette().text()
                                                          : palette().placeholderText());
    m_updating = wasUpdating;
}

bool LayerPanel::eventFilter(QObject* obj, QEvent* event)
{
    if (obj == m_list->viewport() && event->type() == QEvent::MouseButtonPress) {
        auto* me = static_cast<QMouseEvent*>(event);
        if (me->button() == Qt::RightButton) {
            QListWidgetItem* item = m_list->itemAt(me->pos());
            if (item) {
                m_list->setCurrentItem(item);
                const QString id = item->data(Qt::UserRole).toString();
                const QPoint globalPos = me->globalPos();
                // Différé : le menu s'ouvre une fois l'événement souris entièrement traité
                QTimer::singleShot(0, this, [this, id, globalPos] {
                    emit layerContextMenuRequested(id, globalPos);
                });
            }
            return true;   // clic droit consommé (pas de sélection/drag parasite)
        }
    }
    return QWidget::eventFilter(obj, event);
}
