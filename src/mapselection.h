#ifndef MAPSELECTION_H
#define MAPSELECTION_H

#include <QObject>
#include <QPoint>

#include <cstdint>
#include <functional>
#include <map>
#include <utility>
#include <vector>

#include "geoback/layer_manager.h"

class QMouseEvent;
class QRubberBand;
class QWidget;

// Sélection par localisation : l'utilisateur dessine un rectangle sur la carte et les éléments
// des couches visibles qui le touchent sont sélectionnés.
//
// Cette classe ne connaît pas OpenGL : elle gère la souris (rectangle), le calcul d'intersection
// et mémorise la sélection. MapWidget l'appelle depuis ses événements souris, puis lit
// vertexFlags() pour mettre en surbrillance les éléments sélectionnés.
class MapSelection : public QObject
{
    Q_OBJECT

public:
    // Une couche telle que la carte la présente à la sélection
    struct LayerInput {
        geoback::LayerId id = geoback::InvalidLayerId;
        const geoback::VectorData* data = nullptr;
        bool visible = true;
    };

    explicit MapSelection(QWidget* canvas);   // canvas : le widget carte (reçoit le rectangle)

    // Convertit un pixel du canvas en coordonnées réelles
    // (renvoie false si le pixel ne correspond à aucun point de la carte, ex. au-dessus de l'horizon)
    void setScreenToWorld(std::function<bool(double, double, double&, double&)> f) { m_screenToWorld = std::move(f); }
    // Donne les couches au moment de la sélection
    void setLayerProvider(std::function<std::vector<LayerInput>()> f) { m_layers = std::move(f); }

    void setActive(bool on);
    bool isActive() const { return m_active; }

    // Événements souris du canvas : renvoient true si la sélection les a utilisés
    bool onMousePress(QMouseEvent* e);
    bool onMouseMove(QMouseEvent* e);
    bool onMouseRelease(QMouseEvent* e);

    // Sélectionne les éléments qui touchent le rectangle (coordonnées réelles)
    // additive = true : la nouvelle sélection s'ajoute à l'ancienne (Ctrl)
    void select(const std::vector<LayerInput>& layers, double x0, double y0, double x1, double y1,
                bool additive = false);
    void clear();
    void replaceRows(geoback::LayerId id, std::size_t rowCount,
                     const std::vector<std::size_t>& rows);
    void invert(); // Inverts the selection of the visible layers
    void removeLayer(geoback::LayerId id);

    // Un octet par sommet du maillage (1 = élément sélectionné), prêt à envoyer au GPU
    std::vector<std::uint8_t> vertexFlags(geoback::LayerId id, const geoback::Mesh& mesh) const;

    // Lignes de la table sélectionnées
    std::map<geoback::LayerId, std::vector<int>> selectedRows() const;

signals:
    void changed();                   // la sélection a changé : la carte doit se redessiner
    void selectionChanged(int count); // nombre d'éléments sélectionnés (toutes couches confondues)

private:
    void selectAt(const QPoint& p, bool additive);   // simple clic : sélectionne l'objet cliqué
    int  merge(const std::map<geoback::LayerId, std::vector<char>>& previous);
    QWidget*     m_canvas = nullptr;
    QRubberBand* m_rubber = nullptr;
    bool         m_active = false;
    bool         m_dragging = false;
    QPoint       m_origin;

    std::function<bool(double, double, double&, double&)> m_screenToWorld;
    std::function<std::vector<LayerInput>()> m_layers;

    // Pour chaque couche : 1 par ligne de la table si l'objet est sélectionné
    std::map<geoback::LayerId, std::vector<char>> m_selected;
};

#endif
