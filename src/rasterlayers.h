#pragma once

// Couches raster de la carte : tout ce qui concerne le dessin des images (GeoTIFF, WMS, WMTS)
// est ici, pour ne pas alourdir MapWidget. MapWidget ne fait que lui passer la main (voir les
// quelques lignes "m_rasters" de mapwidget.cpp et les fonctions de mapwidget_raster.cpp).
//
// Principe : chaque raster devient une texture OpenGL collée sur un quadrilatère. Les rasters
// sont dessinés un par un par MapWidget (drawLayer), à leur place dans l'ordre du panneau,
// mélangés aux vecteurs.

#include <QMatrix4x4>
#include <QOpenGLFunctions_3_3_Core>
#include <QOpenGLShaderProgram>
#include <QOpenGLWidget>
#include <QString>

#include <string>
#include <vector>

#include "geoback/raster_data.h"
#include "geoback/types.h"

class RasterLayers : protected QOpenGLFunctions_3_3_Core {
public:
    // owner : la carte, dont le contexte OpenGL est utilisé (makeCurrent / doneCurrent)
    explicit RasterLayers(QOpenGLWidget* owner);

    // Ajoute un raster (au-dessus des autres rasters). `data` reste la propriété du backend :
    // il doit rester valide jusqu'à remove(). Renvoie false si le raster n'est pas affichable
    // (emprise ou système de coordonnées inutilisable) ; un avertissement est alors écrit.
    bool add(geoback::LayerId id, const geoback::RasterData& data);
    bool remove(geoback::LayerId id);                  // false si ce n'est pas un raster connu
    // Nouvelle image pour un raster déjà affiché (flux rechargé sur une autre emprise) ; même règle
    // de durée de vie que add(). false si le raster est inconnu ou si la nouvelle image est inutilisable
    // (l'ancienne reste alors affichée).
    bool replaceData(geoback::LayerId id, const geoback::RasterData& data);
    bool setVisible(geoback::LayerId id, bool visible);
    // Ordre du panneau : le premier est au-dessus des autres. Les identifiants inconnus sont ignorés.
    void setOrder(const std::vector<geoback::LayerId>& idsTopToBottom);

    bool has(geoback::LayerId id) const;
    int  count() const { return static_cast<int>(m_entries.size()); }
    // Emprise [minX, minY, maxX, maxY] dans le système de la carte
    bool extent(geoback::LayerId id, double out[4]) const;
    // Emprise de tous les rasters ; false s'il n'y en a aucun
    bool totalExtent(double out[4]) const;

    // Système de la carte (WKT) dans lequel les rasters sont reprojetés (Lambert 93 par défaut).
    // Tous les rasters sont recalculés ; si l'un d'eux ne peut pas l'être, rien ne change et
    // la fonction renvoie false (raison dans *error).
    bool setTargetCrs(const std::string& wkt, QString* error = nullptr);

    // À appeler avec le contexte OpenGL courant (depuis initializeGL / paintGL / destructeur de la carte)
    void initializeGL();
    // mvp : matrice de vue de la carte ; viewCx/viewCy : centre de la vue (coordonnées de la carte)
    void draw(const QMatrix4x4& mvp, double viewCx, double viewCy);
    // Dessine un seul raster (pour l'intercaler entre les couches vecteur)
    void drawLayer(const QMatrix4x4& mvp, double viewCx, double viewCy, geoback::LayerId id);
    void releaseGL();

private:
    struct Entry {
        geoback::LayerId id = geoback::InvalidLayerId;
        const geoback::RasterData* data = nullptr;
        bool   visible  = true;
        bool   uploaded = false;
        double extent[4] = {0, 0, 0, 0};       // boîte englobante dans le système de la carte
        // Grille de (kGrid+1)² points de l'image reprojetés dans le système de la carte, ligne par
        // ligne depuis le haut (x, y entrelacés). Reprojeter seulement les 4 coins décalait l'intérieur
        // de l'image : la reprojection n'est pas linéaire (≈ 330 m sur une image de 100 km en 3857).
        std::vector<double> grid;
        double origin[2] = {0, 0};             // centre de l'emprise : les sommets sont relatifs à lui
        GLuint vao = 0, vbo = 0, tex = 0;
    };

    Entry*       find(geoback::LayerId id);
    const Entry* find(geoback::LayerId id) const;
    bool prepare(Entry& e, const std::string& targetWkt) const;   // emprise + coins dans targetWkt
    void upload(Entry& e);                     // texture + quadrilatère (contexte courant)
    std::vector<float> fillMesh(const Entry& e) const;     // triangles de la grille (x, y, u, v)
    void freeEntry(Entry& e);                  // (contexte courant)
    bool contextReady() const;
    // Dessine tous les rasters (onlyId invalide) ou seulement onlyId
    void drawEntries(const QMatrix4x4& mvp, double viewCx, double viewCy, geoback::LayerId onlyId);

    QOpenGLWidget* m_owner;
    bool m_glReady = false;
    QOpenGLShaderProgram m_prog;
    GLint m_uMvp = -1, m_uOffset = -1, m_uTex = -1;
    std::vector<Entry> m_entries;              // du dessous vers le dessus
    std::string m_targetWkt;                   // système de la carte
};
