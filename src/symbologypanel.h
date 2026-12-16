#ifndef SYMBOLOGYPANEL_H
#define SYMBOLOGYPANEL_H

#include "mapwidget.h"
#include "layerpanel.h"
#include "layerstyle.h"
#include "geoback/layer_manager.h"
#include <QPushButton>
#include <QWidget>
#include <QComboBox>
#include <QGroupBox>
#include <QLineEdit>
#include <QDialogButtonBox>
#include <QColor>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QButtonGroup>

class LayerPanel;
class MapWidget;

class SymbologyPanel : public QWidget {
    Q_OBJECT

public:
    explicit SymbologyPanel(LayerPanel *layerPanel, MapWidget *mapWidget, QWidget* parent = nullptr);

signals :
    void styleApply(geoback::LayerId id, const LayerStyle &style);

private slots:
    void openPanel(const QString &id, const QString &name);
    void applyAndClose();
    void importSld();
    void exportSld();

private:
    QGroupBox *layerChoiceGBox;
    QGroupBox *borderGBox;
    QGroupBox *colorFillGBox;

    QLabel *layerNameLabel;
    QLabel *borderWidthLabel;
    geoback::LayerId m_currentLayerId = geoback::InvalidLayerId;
    MapWidget *m_mapWidget = nullptr;          // pour relire le style actuel de la couche

    QButtonGroup *colorfillBGrp;

    QToolButton *fillColorButton;
    QPushButton *importSldButton;
    QPushButton *exportSldButton;

    QList <QColor> paletteColor;

    QColor currentFillColor;

    QDialogButtonBox *dialogButtonBox;
};


#endif

