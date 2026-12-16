// Partie « raster » de MapWidget, dans un fichier à part (comme mapwidget_refresh.cpp) pour ne pas
// toucher au gros mapwidget.cpp. Le dessin et les textures sont dans RasterLayers (rasterlayers.cpp) ;
// ici on fait seulement le lien avec la carte : système de coordonnées, cadrage, mise à jour de l'écran.
//
// Chaque fonction renvoie true si elle a traité la couche comme un raster, pour que la fonction
// vecteur correspondante de MapWidget s'arrête là (voir les lignes "Raster" de mapwidget.cpp).

#include "mapwidget.h"

#include <QDebug>

#include "rasterlayers.h"

bool MapWidget::addRasterLayer(geoback::LayerId id)
{
    if (!m_backend) return false;
    if (m_rasters->has(id)) return true;

    try {
        if (m_backend->getLayerInfo(id).kind != geoback::LayerKind::Raster) return false;
    } catch (const geoback::Error& e) {
        qWarning() << "Couche non affichable :" << e.what();
        return false;
    }

    // Le raster est reprojeté dans le SCR de la vue, comme les vecteurs (voir RasterLayers::prepare).
    // La première couche de la carte (vecteur ou raster) fixe le cadrage.
    const bool first = m_layers.empty() && m_rasters->count() == 0;

    try {
        if (!m_rasters->add(id, m_backend->getRasterData(id))) return true;   // non affichable : avertissement déjà écrit
    } catch (const geoback::Error& e) {
        qWarning() << "Couche non affichable :" << e.what();
        return true;
    }

    drawOrderPutOnTop(id);                                 // au-dessus de toutes les couches
    if (first) zoomToRasterLayer(id);
    update();
    return true;
}

bool MapWidget::removeRasterLayer(geoback::LayerId id)
{
    if (!m_rasters->remove(id)) return false;
    drawOrderRemove(id);
    update();
    return true;
}

bool MapWidget::replaceRasterData(geoback::LayerId id, const geoback::RasterData& data)
{
    if (!m_rasters->replaceData(id, data)) return false;
    update();
    return true;
}

bool MapWidget::setRasterVisible(geoback::LayerId id, bool visible)
{
    if (!m_rasters->setVisible(id, visible)) return false;
    update();
    return true;
}

bool MapWidget::zoomToRasterLayer(geoback::LayerId id)
{
    double e[4];
    if (!m_rasters->extent(id, e)) return false;

    double w = e[2] - e[0];
    double h = e[3] - e[1];
    if (w <= 0.0) w = 1.0;
    if (h <= 0.0) h = 1.0;
    const double aspect = (width() > 0 && height() > 0)
                              ? static_cast<double>(width()) / height() : 1.0;
    if (w / h < aspect) w = h * aspect; else h = w / aspect;

    view.cx = (e[0] + e[2]) / 2.0;
    view.cy = (e[1] + e[3]) / 2.0;
    view.w = w * 1.05;               // petite marge autour de la couche
    view.h = h * 1.05;
    viewUpdated();
    return true;
}
