#pragma once
#include <QVector>
#include <QWidget>

class QListWidget;
class QListWidgetItem;

// Panneau qui liste les couches : visibilité par case/bouton, ordre par glisser-déposer.
// La première ligne de la liste = la couche au-dessus des autres.
class LayerPanel : public QWidget {
    Q_OBJECT
public:
    explicit LayerPanel(QWidget* parent = nullptr);

    // Ajoute une couche en bas de la liste. 'id' sert à la retrouver dans votre projet.
    void addLayer(int id, const QString& name, bool visible = true);

signals:
    void visibilityChanged(int id, bool visible);
    void orderChanged(const QVector<int>& idsTopToBottom);

private:
    void toggleAll();
    void emitOrder();
    void styleItem(QListWidgetItem* item);

    QListWidget* m_list;
    bool         m_updating = false;
};
