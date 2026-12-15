#pragma once
#include <QString>
#include <QStringList>
#include <QPoint>
#include <QWidget>

class QEvent;
class QListWidget;
class QListWidgetItem;
class QToolButton;

class LayerPanel : public QWidget {
    Q_OBJECT
public:
    explicit LayerPanel(QWidget* parent = nullptr);

    // onTop = true : la couche est insérée tout en haut de la liste (au-dessus des autres)
    void addLayer(const QString& id, const QString& name, bool visible = true, bool onTop = false);
    void removeLayer(const QString& id);
    void renameLayer(const QString& id, const QString& name);   // change le nom affiché
    QString selectedLayerId() const;

    // Identifiant de la couche sélectionnée dans la liste ("" si aucune)
    QString currentLayerId() const;

    // Réduire le panneau (ne garde que la barre du haut) ou le rouvrir
    void setCollapsed(bool collapsed);
    bool isCollapsed() const { return m_collapsed; }
    void setCheck(bool visible,int index); //Changes the visibility check for the layer at the index in the list

signals:
    void zoomToLayerRequested(const QString& id);  //declaration zoomtolayer
    void layerInfoRequested(const QString& id); // on double-click: show the layer information
    void symbologyChosen(const QString& id, const QString& name); // adding of layerstyles (not implemented yet)
    void visibilityChanged(const QString& id, bool visible);
    void orderChanged(const QStringList& idsTopToBottom);
    void layerContextMenuRequested(const QString& id, const QPoint& globalPos);
    void collapsedChanged(bool collapsed);   // le panneau a été réduit / rouvert
    void closeRequested();                   // clic sur le bouton fermer

protected:
    bool eventFilter(QObject* obj, QEvent* event) override;

private:
    void toggleAll();
    void emitOrder();
    void styleItem(QListWidgetItem* item);

    QListWidget* m_list;
    QWidget*     m_body;          // contenu masqué quand on réduit
    QToolButton* m_collapseBtn;
    bool         m_collapsed = false;
    bool         m_updating = false;
};
