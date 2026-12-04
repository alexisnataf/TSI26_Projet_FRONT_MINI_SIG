#pragma once
#include <QString>
#include <QStringList>
#include <QPoint>
#include <QWidget>

class QEvent;
class QListWidget;
class QListWidgetItem;

class LayerPanel : public QWidget {
    Q_OBJECT
public:
    explicit LayerPanel(QWidget* parent = nullptr);

    void addLayer(const QString& id, const QString& name, bool visible = true);

signals:
    void visibilityChanged(const QString& id, bool visible);
    void orderChanged(const QStringList& idsTopToBottom);
    void layerContextMenuRequested(const QString& id, const QPoint& globalPos);

protected:
    bool eventFilter(QObject* obj, QEvent* event) override;

private:
    void toggleAll();
    void emitOrder();
    void styleItem(QListWidgetItem* item);

    QListWidget* m_list;
    bool         m_updating = false;
};
