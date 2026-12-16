#pragma once

// Fond de carte OpenStreetMap : tuiles XYZ (https://tile.openstreetmap.org/{z}/{x}/{y}.png)
// téléchargées selon la vue, reprojetées dans le SCR de la carte et dessinées sous toutes les
// couches. Ce n'est pas une couche du backend : MapWidget le dessine en premier, et le panneau
// des couches l'affiche sous l'identifiant kOsmLayerId (case à cocher = afficher / masquer).
//
// Chaque tuile est découpée en une petite grille dont les sommets sont reprojetés
// (EPSG:3857 -> SCR de la vue) : la tuile suit ainsi la déformation de la projection.
// Pendant le chargement d'une tuile, on affiche à sa place une tuile parente déjà chargée.

#include <QHash>
#include <QImage>
#include <QMatrix4x4>
#include <QObject>
#include <QOpenGLFunctions_3_3_Core>
#include <QOpenGLShaderProgram>
#include <QSet>
#include <QString>

#include <array>
#include <memory>
#include <string>
#include <vector>

class QNetworkAccessManager;
class QNetworkReply;
class QOpenGLWidget;
class OGRCoordinateTransformation;

// Identifiant du fond de carte dans le panneau des couches (les couches du backend sont des nombres)
inline const QString kOsmLayerId = QStringLiteral("osm");

class OsmBaseMap : public QObject, protected QOpenGLFunctions_3_3_Core {
    Q_OBJECT
public:
    // owner : la carte, redessinée quand une tuile arrive
    explicit OsmBaseMap(QOpenGLWidget* owner);
    ~OsmBaseMap() override;

    // SCR de la carte (WKT) : les tuiles y sont reprojetées
    void setTargetCrs(const std::string& wkt);

    void setVisible(bool visible);
    bool isVisible() const { return m_visible; }

    // Avec le contexte OpenGL de la carte courant
    void initializeGL();
    void releaseGL();

    // Dessine les tuiles qui couvrent la zone visible (contexte courant).
    // footprint : points du sol visibles, dans le SCR de la carte ;
    // unitsPerPixel : taille d'un pixel au centre de la vue, dans l'unité de la carte.
    void draw(const QMatrix4x4& mvp, double viewCx, double viewCy,
              const std::vector<std::array<double, 2>>& footprint, double unitsPerPixel);

private:
    struct Tile {
        GLuint tex = 0;
        quint64 lastUsed = 0;              // numéro du dernier dessin qui l'a utilisée
        std::vector<double> grid;          // sommets de la grille dans le SCR de la carte (x, y)
        bool gridOk = false;
    };

    static quint64 key(int z, int x, int y);
    static void unpack(quint64 k, int& z, int& x, int& y);

    void request(quint64 k);
    void onReplyFinished(QNetworkReply* reply);
    bool buildGrid(quint64 k, Tile& t);    // reprojection des sommets de la grille
    void uploadReadyImages();              // images reçues -> textures (contexte courant)
    void evict();                          // libère les textures les plus anciennes

    QOpenGLWidget* m_owner;
    QNetworkAccessManager* m_net;
    bool m_visible = true;
    bool m_glReady = false;

    // EPSG:3857 <-> SCR de la carte
    struct CtDeleter { void operator()(OGRCoordinateTransformation* ct) const; };
    std::unique_ptr<OGRCoordinateTransformation, CtDeleter> m_toMap, m_fromMap;

    QHash<quint64, Tile> m_tiles;                  // tuiles chargées (texture sur le GPU)
    QHash<quint64, QImage> m_ready;                // reçues, pas encore envoyées au GPU
    QHash<quint64, QNetworkReply*> m_pending;      // téléchargements en cours
    QHash<quint64, qint64> m_failed;               // échecs (heure, en ms) : pas de nouvel essai tout de suite
    quint64 m_frame = 0;

    QOpenGLShaderProgram m_prog;
    GLint m_uMvp = -1, m_uTex = -1;
    GLuint m_vao = 0, m_vbo = 0;
};
