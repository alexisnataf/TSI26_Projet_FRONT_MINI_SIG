#include <QOpenGLWidget>
#include <QMouseEvent>
#include <QWheelEvent>
#include "geoback/layer_manager.h"

#include <QOpenGLWidget>
#include <QOpenGLShaderProgram>
#include <QOpenGLFunctions_3_3_Core> 

class MapWidget : public QOpenGLWidget, protected QOpenGLFunctions_3_3_Core {
    Q_OBJECT

public:
    explicit MapWidget(QWidget* parent = nullptr);
    ~MapWidget() override;
    void setLayerPath(const std::string& layer_path);
    void reinitializeGL(std::string newPath);
    bool uploadLayer(const std::string& path);
    void centerOnLayer();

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
    void screenToWorld(double mx, double my, float& wx, float& wy) const;
    int  getPolygonIdAt(float wx, float wy) const;

    // État
    struct ViewState { float cx, cy, w, h; };
    ViewState view{};
    int selectedId = -1;

    // Clic vs drag
    QPointF pressPos;
    static constexpr double CLICK_THRESHOLD = 5.0;

    // Pan
    QPointF lastPos;

    // OpenGL
    QOpenGLShaderProgram prog;
    geoback::LayerManager manager;
    const geoback::VectorData* layer = nullptr;
    GLuint uMVP = 0, uSelectedId = 0;
    GLuint vao = 0, vboPos = 0, vboId = 0, ebo = 0;
    GLsizei indexCount = 0;

    //Chemin Shapefile
    std::string layerPath;

signals:
    void mouseCoordinateChanged(double lat, double lon);

};   
