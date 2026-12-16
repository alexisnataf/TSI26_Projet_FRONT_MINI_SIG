#pragma once

#include "geoback/attribute_table.h"

#include <QWidget>

class QLabel;
class QPropertyAnimation;
class QTabWidget;

// Panneau de tables attributaires posé sur la carte : il monte depuis le bas de la carte,
// un onglet par table. Le bord supérieur se tire pour changer la hauteur.
class AttributeTablePanel : public QWidget
{
public:
    // map : le widget de carte, au-dessus duquel le panneau se superpose.
    explicit AttributeTablePanel(QWidget* map);

    // Ouvre (ou met à jour) l'onglet identifié par key et fait apparaître le panneau.
    void showTable(const QString& key, const QString& title, const geoback::AttributeTable& table);

    // Ferme les onglets de la couche layerId : clés "layerId" et "layerId/…" (couche supprimée).
    void closeLayerTables(const QString& layerId);

    void slideIn();
    void slideOut();     // ferme le panneau et ses onglets

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void closeTab(int index);
    void place();        // recale largeur / position sur la carte
    int  clampedHeight(int h) const;

    QWidget*            m_map;
    QWidget*            m_grip;
    QTabWidget*         m_tabs;
    QPropertyAnimation* m_anim;
    int                 m_height = 0;     // 0 : hauteur par défaut à la première ouverture
    bool                m_open = false;
    int                 m_dragY = -1;
    int                 m_dragHeight = 0;
};
