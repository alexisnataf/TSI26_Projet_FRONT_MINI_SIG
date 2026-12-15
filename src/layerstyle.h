#ifndef LAYERSTYLE_H
#define LAYERSTYLE_H

#pragma once

#include <QColor>


// Style d'une couche : c'est tout ce que le MapWidget a besoin de connaître.
// Plus tard, le SLD ne sera qu'une façon de remplir / sauvegarder cette structure.
struct LayerStyle {
    bool   fillEnabled   = false;
    QColor fill;
    bool   strokeEnabled = false;
    QColor stroke        = Qt::black;
    double strokeWidth   = 1.0;
};



#endif // LAYERSTYLE_H
