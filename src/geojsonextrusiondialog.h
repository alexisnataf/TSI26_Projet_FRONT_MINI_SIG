#pragma once

#include "mapwidget.h"

#include <QString>

class QWidget;

// Panneau affiché à l'import d'un GeoJSON : le fichier a-t-il une information 2.5D (Z) ?
// Si oui, vient-elle des coordonnées ou d'un champ (qui donne alors la hauteur des volumes) ?
namespace geojsonextrusion {

enum class Result {
    NotApplicable,   // pas de polygones (rien à extruder) ou fichier illisible : pas de question
    Chosen,          // *out est rempli
    Cancelled        // l'utilisateur renonce à l'import
};

Result ask(QWidget* parent, const QString& path, MapWidget::Extrusion* out);

}  // namespace geojsonextrusion
