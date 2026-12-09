#pragma once

#include <QMouseEvent>
#include <QOpenGLFunctions_3_3_Core>
#include <QOpenGLShaderProgram>
#include <QOpenGLWidget>
#include <QWheelEvent>

#include <vector>

#include "geoback/layer_manager.h"

// Carte OpenGL : affiche TOUTES les couches vectorielles du gestionnaire geoback (partagé avec
// MainWindow). La carte ne possède pas les données : elle garde seulement les buffers GPU.
class MapWidget : public QOpenGLWidget, protected QOpenGLFunctions_3_3_Core {
    Q_OBJECT

public:
    explicit MapWidget(QWidget* parent = nullptr);
    ~MapWidget() override;
<<<<<<< HEAD
    void setLayerPath(const std::string& layer_path);
    void reinitializeGL(std::string newPath);
    bool uploadLayer(const std::string& path);
    void centerOnLayer();
=======

    // Gestionnaire de données partagé (il appartient à MainWindow)
    void setBackend(geoback::LayerManager* backend) { m_backend = backend; }

    // À appeler quand le backend émet Added / Removed
    void addLayer(geoback::LayerId id);
    void removeLayer(geoback::LayerId id);

    void setLayerVisible(geoback::LayerId id, bool visible);
    // Ordre du panneau : la première couche est au-dessus des autres
    void setLayerOrder(const std::vector<geoback::LayerId>& idsTopToBottom);
    void zoomToLayer(geoback::LayerId id);
>>>>>>> f816b1035897f7a996c5cfd3f71ed1487ed0145c

    // Zoom sur une emprise {minX, minY, maxX, maxY}, dans le système de la couche
    void zoomToExtent(double minX, double minY, double maxX, double maxY);
    // Zoom sur la couche actuellement affichée sur la carte
    void zoomToLayer();
protected:
    void initializeGL() override;
    void paintGL() override;
    void resizeGL(int w, int h) override;

    void mousePressEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void wheelEvent(QWheelEvent* e) override;

private:
    // Buffers GPU d'un maillage (points, lignes ou polygones d'une couche)
    struct GpuMesh {
        GLuint  vao = 0, vboPos = 0, vboId = 0, ebo = 0;
        GLsizei indexCount = 0;
        GLenum  mode = GL_TRIANGLES;
    };
    // Une couche affichée. Les données restent chez le backend (pointeur valable jusqu'à removeLayer).
    struct GpuLayer {
        geoback::LayerId id = geoback::InvalidLayerId;
        const geoback::VectorData* data = nullptr;
        bool  visible  = true;
        bool  uploaded = false;
        float color[3] = {0.3f, 0.3f, 0.8f};
        GpuMesh points, lines, polygons;
    };

    GpuLayer* find(geoback::LayerId id);
    void upload(GpuLayer& layer);
    void uploadMesh(GpuMesh& gpu, const geoback::Mesh& mesh, GLenum mode);
    void freeLayer(GpuLayer& layer);
    void freeMesh(GpuMesh& gpu);
    void drawMesh(const GpuMesh& gpu);

    void screenToWorld(double mx, double my, double& wx, double& wy) const;
    int  polygonAt(const GpuLayer& layer, double wx, double wy) const;

    // Vue : centre et taille en coordonnées réelles (double : le Lambert 93 dépasse la précision d'un float)
    struct ViewState { double cx = 0, cy = 0, w = 1, h = 1; };
    ViewState view;

    // Sélection : la couche et l'objet cliqués
    geoback::LayerId selectedLayer = geoback::InvalidLayerId;
    int              selectedId = -1;

    // Clic vs drag
    QPointF pressPos;
    static constexpr double CLICK_THRESHOLD = 5.0;
    QPointF lastPos;

    // OpenGL
    QOpenGLShaderProgram prog;
    GLint uOffset = -1, uScale = -1, uSelectedId = -1, uColor = -1;

    geoback::LayerManager* m_backend = nullptr;
    std::vector<GpuLayer>  m_layers;   // du dessous vers le dessus (la dernière est dessinée en dernier)

signals:
    void mouseCoordinateChanged(double lat, double lon);
<<<<<<< HEAD

};   
=======
};
>>>>>>> f816b1035897f7a996c5cfd3f71ed1487ed0145c
