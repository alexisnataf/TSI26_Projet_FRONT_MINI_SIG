#include "attribute_table_panel.h"

#include <QAbstractTableModel>
#include <QContextMenuEvent>
#include <QHeaderView>
#include <QLabel>
#include <QMouseEvent>
#include <QPropertyAnimation>
#include <QTabWidget>
#include <QTableView>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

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

const char* kKeyProperty = "attrTableKey";

QWidget* makeTablePage(const geoback::AttributeTable& table, QWidget* parent)
{
    if (table.fields.empty()) {
        auto* label = new QLabel(QObject::tr("Cette couche ne contient aucun champ attributaire."), parent);
        label->setAlignment(Qt::AlignCenter);
        return label;
    }
    auto* view = new QTableView(parent);
    view->setModel(new AttributeTableModel(table, view));
    view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    view->setSelectionBehavior(QAbstractItemView::SelectRows);
    view->setAlternatingRowColors(true);
    view->verticalHeader()->setDefaultSectionSize(view->fontMetrics().height() + 6);
    view->horizontalHeader()->setStretchLastSection(true);
    view->resizeColumnsToContents();
    return view;
}

}  // namespace

AttributeTablePanel::AttributeTablePanel(QWidget* map)
    : QWidget(map), m_map(map)
{
    setObjectName(QStringLiteral("attributeTablePanel"));
    // Les clics, la molette et le menu contextuel restent dans le panneau (pas de zoom/pan de la carte)
    setAttribute(Qt::WA_NoMousePropagation);
    setAttribute(Qt::WA_StyledBackground);
    setStyleSheet(QStringLiteral(
        "#attributeTablePanel { background: palette(window); border-top: 1px solid palette(mid); }"));

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    // Poignée : on tire le bord supérieur pour agrandir / réduire le panneau
    m_grip = new QWidget(this);
    m_grip->setFixedHeight(6);
    m_grip->setCursor(Qt::SizeVerCursor);
    m_grip->setToolTip(tr("Tirer pour redimensionner"));
    m_grip->installEventFilter(this);
    layout->addWidget(m_grip);

    m_tabs = new QTabWidget(this);
    m_tabs->setDocumentMode(true);
    m_tabs->setTabsClosable(true);
    m_tabs->setMovable(true);
    connect(m_tabs, &QTabWidget::tabCloseRequested, this, [this](int i) { closeTab(i); });

    auto* closeButton = new QToolButton(m_tabs);
    closeButton->setText(QStringLiteral("✕"));
    closeButton->setAutoRaise(true);
    closeButton->setToolTip(tr("Fermer les tables attributaires"));
    connect(closeButton, &QToolButton::clicked, this, [this] { slideOut(); });
    m_tabs->setCornerWidget(closeButton, Qt::TopRightCorner);
    layout->addWidget(m_tabs);

    m_anim = new QPropertyAnimation(this, "pos", this);
    m_anim->setDuration(220);
    m_anim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_anim, &QPropertyAnimation::finished, this, [this] {
        if (m_open) return;
        hide();
        while (m_tabs->count() > 0) closeTab(0);   // panneau refermé : on libère les tables
    });

    m_map->installEventFilter(this);
    hide();
}

void AttributeTablePanel::showTable(const QString& key, const QString& title,
                                    const geoback::AttributeTable& table)
{
    const QString tip = tr("%1 — %n entité(s)", nullptr, static_cast<int>(table.rows.size())).arg(title);

    // Table déjà ouverte : on remplace son contenu (données à jour) et on l'affiche
    for (int i = 0; i < m_tabs->count(); ++i) {
        if (m_tabs->widget(i)->property(kKeyProperty).toString() != key) continue;
        QWidget* old = m_tabs->widget(i);
        QWidget* page = makeTablePage(table, m_tabs);
        page->setProperty(kKeyProperty, key);
        m_tabs->insertTab(i, page, title);
        m_tabs->removeTab(i + 1);
        old->deleteLater();
        m_tabs->setTabToolTip(i, tip);
        m_tabs->setCurrentIndex(i);
        slideIn();
        return;
    }

    QWidget* page = makeTablePage(table, m_tabs);
    page->setProperty(kKeyProperty, key);
    const int i = m_tabs->addTab(page, title);
    m_tabs->setTabToolTip(i, tip);
    m_tabs->setCurrentIndex(i);
    slideIn();
}

void AttributeTablePanel::closeLayerTables(const QString& layerId)
{
    for (int i = m_tabs->count() - 1; i >= 0; --i) {
        const QString key = m_tabs->widget(i)->property(kKeyProperty).toString();
        if (key == layerId || key.startsWith(layerId + QLatin1Char('/'))) closeTab(i);
    }
}

void AttributeTablePanel::closeTab(int index)
{
    QWidget* page = m_tabs->widget(index);
    m_tabs->removeTab(index);
    delete page;
    if (m_tabs->count() == 0 && m_open) slideOut();
}

int AttributeTablePanel::clampedHeight(int h) const
{
    const int maxH = std::max(60, m_map->height() - 30);
    return std::clamp(h, std::min(110, maxH), maxH);
}

void AttributeTablePanel::slideIn()
{
    if (m_height <= 0) m_height = std::max(180, m_map->height() * 35 / 100);
    const int h = clampedHeight(m_height);
    const QPoint target(0, m_map->height() - h);

    if (!m_open && !isVisible()) move(0, m_map->height());   // part du bas de la carte
    m_open = true;
    resize(m_map->width(), h);
    show();
    raise();

    m_anim->stop();
    m_anim->setStartValue(pos());
    m_anim->setEndValue(target);
    m_anim->start();
}

void AttributeTablePanel::slideOut()
{
    if (!m_open) return;
    m_open = false;
    m_anim->stop();
    m_anim->setStartValue(pos());
    m_anim->setEndValue(QPoint(0, m_map->height()));
    m_anim->start();
}

void AttributeTablePanel::place()
{
    if (!m_open) {
        if (isVisible()) slideOut();
        return;
    }
    m_anim->stop();
    const int h = clampedHeight(m_height);
    setGeometry(0, m_map->height() - h, m_map->width(), h);
}

bool AttributeTablePanel::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_map && event->type() == QEvent::Resize) {
        place();
    } else if (watched == m_grip) {
        auto* me = static_cast<QMouseEvent*>(event);
        switch (event->type()) {
        case QEvent::MouseButtonPress:
            if (me->button() == Qt::LeftButton) {
                m_dragY = me->globalPos().y();
                m_dragHeight = height();
                m_anim->stop();
                return true;
            }
            break;
        case QEvent::MouseMove:
            if (m_dragY >= 0) {
                m_height = clampedHeight(m_dragHeight + m_dragY - me->globalPos().y());
                setGeometry(0, m_map->height() - m_height, m_map->width(), m_height);
                return true;
            }
            break;
        case QEvent::MouseButtonRelease:
            m_dragY = -1;
            return true;
        default:
            break;
        }
    }
    return QWidget::eventFilter(watched, event);
}
