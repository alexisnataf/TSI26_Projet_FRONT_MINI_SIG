#pragma once
#include <QObject>
#include <QString>

class LayerPanel;
class MapWidget;

class LayerZoomController : public QObject {
    Q_OBJECT
public:
    LayerZoomController(LayerPanel* panel, MapWidget* map, QObject* parent = nullptr);

public slots:
    void zoomToLayer(const QString& id);

private:
    MapWidget* m_map = nullptr;
};
