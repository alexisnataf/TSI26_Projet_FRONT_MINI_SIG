#ifndef SYMBOLOGYPANEL_H
#define SYMBOLOGYPANEL_H

#include "mapwidget3D.h"
#include "layerpanel.h"
#include "geoback/layer_manager.h"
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
class MapWidget3D;

class SymbologyPanel : public QWidget {
    Q_OBJECT

public:
    explicit SymbologyPanel(LayerPanel *layerPanel, MapWidget3D *mapWidget, QWidget* parent = nullptr);
    void layerChoice(const QStringList &names);

signals :
    void symbologyApply(int layerIndex, bool fillEnabled, const QColor &fillColor, bool borderEnabled, double borderSizeValue);

private slots:
    void openPanel(const QString &id, const QString &name);
    void applyAndClose();

private:
    QGroupBox *layerChoiceGBox;
    QGroupBox *bordersizeGBox;
    QGroupBox *colorFillGBox;

    QComboBox *layerComboBox;

    QButtonGroup *colorfillBGrp;

    QList <QColor> paletteColor;

    QColor currentFillColor;

    QDoubleSpinBox *sizeValue;

    QDialogButtonBox *dialogButtonBox;
};


#endif

