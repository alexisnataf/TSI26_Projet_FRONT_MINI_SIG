#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "export.h"
#include <QMainWindow>
#include <QPoint>
#include <QString>
#include <QStringList>
#include "layer_manager.h"
#include "filesimport.h"

class LayerPanel;
class ImportFilesPanel;
class BRCalculator;
class BRSlope;
class BRAspect;
class BRRugosite;

namespace Ui {
class MainWindow;
}

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void onLayerVisibilityChanged(const QString& id, bool visible);
    void onLayerOrderChanged(const QStringList& idsTopToBottom);
    void onLayerContextMenu(const QString& id, const QPoint& globalPos);

private:
    void setupLayerPanel();
    void setupImportFiles();
    void setupRasterCalculator();
    void setupRasterSlope();
    void setupRasterAspect();
    void setupRasterRugosite();

    Ui::MainWindow *ui;
    LayerPanel *m_layerPanel = nullptr;
    ImportFilesPanel *m_importPanel = nullptr;
    BRCalculator *rastcalc = nullptr;
    BRSlope *rastslope = nullptr;
    BRAspect *rastaspect = nullptr;
    BRRugosite *rastrugosite = nullptr;
    LayerManager m_manager;
    ExportWindow *expw; 

};

#endif
