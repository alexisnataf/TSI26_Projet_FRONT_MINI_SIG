#ifndef SELECTLOCALISATION_H
#define SELECTLOCALISATION_H

#include <QPixmap>
#include <QString>
#include <QPointF>
#include <QRectF>
#include <QWidget>
#include <memory>
#include <vector>

#include "geoback/layer_manager.h"
#include "geoback/vector_data.h"

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QTimer;

class SelectionPreview : public QWidget
{
    Q_OBJECT

public:
    explicit SelectionPreview(QWidget *parent = nullptr);

    void setData(const geoback::VectorData *data);
    void setSelection(const std::vector<char> *selected);
    void setEmprise(const QRectF &realRect, bool visible);

signals:
    ////ici l'emprise de l'utilisateur faite à la souris et non avec les données
    void empriseDrawn(const QRectF &realRect);

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    void updateTransform();
    void renderCache();
    QPointF localToScreen(double lx, double ly) const;
    QPointF realToScreen(double x, double y) const;
    QPointF screenToReal(const QPointF &p) const;
    bool isSelected(std::uint32_t featureId) const;

    const geoback::VectorData *m_data = nullptr;
    const std::vector<char> *m_selected = nullptr;

    QRectF m_emprise;
    bool m_empriseVisible = false;

    double m_scale = 1.0;
    QPixmap m_cache;
    bool m_cacheDirty = true;

    bool m_dragging = false;
    QPointF m_dragStart;
    QPointF m_dragCurrent;
};

///ici la même chose mais avec les données qui sont rentrées par l'utilisateur
class SelectLocalisationWindow : public QWidget
{
    Q_OBJECT

public:
    explicit SelectLocalisationWindow(QWidget *parent = nullptr);
    ~SelectLocalisationWindow() override;

    //// ici ajout d'un .shp à la liste des couches et le sélectionne
    void addLayer(const QString &shpPath);

private slots:
    void browseLayer();
    void onLayerChanged(int index);
    void onEmpriseEdited();
    void onEmpriseDrawn(const QRectF &realRect);
    void useFullExtent();
    void updateSelection();

private:
    void clearLayer();
    void setSpins(const QRectF &r);
    QRectF currentEmprise() const;

    QComboBox *m_comboLayer = nullptr;
    QDoubleSpinBox *m_spinXmin = nullptr;
    QDoubleSpinBox *m_spinYmin = nullptr;
    QDoubleSpinBox *m_spinXmax = nullptr;
    QDoubleSpinBox *m_spinYmax = nullptr;
    QWidget *m_groupEmprise = nullptr;
    SelectionPreview *m_preview = nullptr;
    QLabel *m_labelResult = nullptr;
    QTimer *m_timer = nullptr;

    geoback::LayerManager m_manager;
    geoback::LayerId m_layerId = geoback::InvalidLayerId;
    const geoback::VectorData *m_data = nullptr;

    ////le nombres d'élèments dans l'emprise qui a été selectionné
    std::vector<char> m_selected; 
};

#endif
