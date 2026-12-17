#include "layerpanel.h"

#include <QAbstractItemModel>
#include <QEvent>
#include <QFont>
#include <QHBoxLayout>
#include <QListWidget>
#include <QMouseEvent>
#include <QPushButton>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

LayerPanel::LayerPanel(QWidget* parent) : QWidget(parent)
{
    m_list = new QListWidget;
    m_list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_list->setDragDropMode(QAbstractItemView::InternalMove);
    m_list->setDefaultDropAction(Qt::MoveAction);
    m_list->viewport()->installEventFilter(this);

    auto* toggleBtn = new QPushButton("Tout cocher / décocher");

    // Contenu du panneau (masqué quand on le réduit)
    m_body = new QWidget;
    auto* bodyLayout = new QVBoxLayout(m_body);
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    bodyLayout->addWidget(toggleBtn);
    bodyLayout->addWidget(m_list);

    // Barre du haut : réduire / fermer
    m_collapseBtn = new QToolButton;
    m_collapseBtn->setText("–");
    m_collapseBtn->setToolTip("Réduire");
    auto* closeBtn = new QToolButton;
    closeBtn->setText("×");
    closeBtn->setToolTip("Fermer");

    auto* header = new QHBoxLayout;
    header->addStretch();
    header->addWidget(m_collapseBtn);
    header->addWidget(closeBtn);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);   // les marges sont celles du cadre « Couches »
    layout->addLayout(header);
    layout->addWidget(m_body);

    connect(m_list, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* item) {
        const QString id = item->data(Qt::UserRole).toString();
        emit zoomToLayerRequested(id);
        emit layerInfoRequested(id);
    }); // on double-click : zoom on the layer, then show its information
    connect(toggleBtn, &QPushButton::clicked, this, &LayerPanel::toggleAll);
    connect(m_collapseBtn, &QToolButton::clicked, this, [this] { setCollapsed(!m_collapsed); });
    connect(closeBtn, &QToolButton::clicked, this, &LayerPanel::closeRequested);

    connect(m_list, &QListWidget::itemChanged, this, [this](QListWidgetItem* item) {
        if (m_updating) return;
        styleItem(item);
        emit visibilityChanged(item->data(Qt::UserRole).toString(),
                               item->checkState() == Qt::Checked);
    });

    connect(m_list->model(), &QAbstractItemModel::rowsMoved, this, [this] {
        // Une couche glissée sous le fond : le fond redescend (après la fin du glisser-déposer)
        QTimer::singleShot(0, this, [this] { keepBaseLayerAtBottom(); });
        emitOrder();
    });
}

void LayerPanel::addLayer(const QString& id, const QString& name, bool visible, bool onTop)
{
    m_updating = true;
    auto* item = new QListWidgetItem(name);
    if (onTop) m_list->insertItem(0, item);   // nouvelle couche = au-dessus des autres
    else if (!m_baseId.isEmpty() && m_list->count() > 0)
        m_list->insertItem(m_list->count() - 1, item);   // juste au-dessus du fond de carte
    else       m_list->addItem(item);
    item->setData(Qt::UserRole, id);
    item->setFlags((item->flags() | Qt::ItemIsUserCheckable) & ~Qt::ItemIsDropEnabled);
    item->setCheckState(visible ? Qt::Checked : Qt::Unchecked);
    styleItem(item);
    m_updating = false;
}

void LayerPanel::removeLayer(const QString& id)
{
    for (int i = 0; i < m_list->count(); ++i) {
        if (m_list->item(i)->data(Qt::UserRole).toString() == id) {
            m_updating = true;
            delete m_list->takeItem(i);
            m_updating = false;
            return;
        }
    }
}

void LayerPanel::addBaseLayer(const QString& id, const QString& name, bool visible)
{
    m_updating = true;
    m_baseId = id;
    auto* item = new QListWidgetItem(name);
    m_list->addItem(item);                      // tout en bas
    item->setData(Qt::UserRole, id);
    item->setToolTip(QStringLiteral("Fond de carte : cocher / décocher pour l'afficher ou le masquer"));
    item->setFlags((item->flags() | Qt::ItemIsUserCheckable)
                   & ~Qt::ItemIsDropEnabled & ~Qt::ItemIsDragEnabled);
    QFont f = item->font();
    f.setItalic(true);
    item->setFont(f);
    item->setCheckState(visible ? Qt::Checked : Qt::Unchecked);
    styleItem(item);
    m_updating = false;
}

void LayerPanel::keepBaseLayerAtBottom()
{
    if (m_baseId.isEmpty()) return;
    const int last = m_list->count() - 1;
    for (int i = 0; i < last; ++i) {
        if (m_list->item(i)->data(Qt::UserRole).toString() != m_baseId) continue;
        m_updating = true;
        m_list->addItem(m_list->takeItem(i));
        m_updating = false;
        return;
    }
}

void LayerPanel::renameLayer(const QString& id, const QString& name)
{
    for (int i = 0; i < m_list->count(); ++i) {
        if (m_list->item(i)->data(Qt::UserRole).toString() == id) {
            m_updating = true;
            m_list->item(i)->setText(name);
            m_updating = false;
            return;
        }
    }
}

QString LayerPanel::selectedLayerId() const
{
    const auto selected = m_list->selectedItems();
    return selected.size() == 1 ? selected.front()->data(Qt::UserRole).toString() : QString();
}

QString LayerPanel::currentLayerId() const
{
    QListWidgetItem* item = m_list->currentItem();
    if (!item) {
        const auto sel = m_list->selectedItems();
        if (sel.isEmpty()) return QString();
        item = sel.first();
    }
    return item->data(Qt::UserRole).toString();
}

void LayerPanel::setCollapsed(bool collapsed)
{
    if (m_collapsed == collapsed) return;
    m_collapsed = collapsed;
    m_collapseBtn->setText(collapsed ? "+" : "–");
    m_collapseBtn->setToolTip(collapsed ? "Agrandir" : "Réduire");
    m_body->setVisible(!collapsed);
    layout()->activate();                 // recalcule la taille mini sans le corps
    emit collapsedChanged(collapsed);     // toujours après le changement de visibilité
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
    for (int i = 0; i < m_list->count(); ++i) {
        const QString id = m_list->item(i)->data(Qt::UserRole).toString();
        if (id != m_baseId) ids.append(id);      // le fond n'est pas une couche du projet
    }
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

void LayerPanel::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange)
        for (int i = 0; i < m_list->count(); ++i)
            styleItem(m_list->item(i));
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

                QTimer::singleShot(0, this, [this, id, globalPos] {
                    emit layerContextMenuRequested(id, globalPos);
                });
            }
            return true;
        }
    }
    return QWidget::eventFilter(obj, event);
}

void LayerPanel::setCheck(bool visible,int index){

    m_list->item(index)->setCheckState(visible ? Qt::Checked : Qt::Unchecked );

}

int LayerPanel::indexOf(const QString& id) const
{
    for (int i = 0; i < m_list->count(); ++i)
        if (m_list->item(i)->data(Qt::UserRole).toString() == id) return i;
    return -1;
}
