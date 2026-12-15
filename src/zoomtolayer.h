#pragma once
#include <QObject>
#include <QString>

class LayerPanel;
class MapWidget3D;

class LayerZoomController : public QObject {
    Q_OBJECT
public:
    LayerZoomController(LayerPanel* panel, MapWidget3D* map, QObject* parent = nullptr);

public slots:
    void zoomToLayer(const QString& id);

private:
    MapWidget3D* m_map = nullptr;
};
