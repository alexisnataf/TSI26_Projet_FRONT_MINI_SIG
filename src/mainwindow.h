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
class SelectLocalisationWindow;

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
    void setupSelectLocalisation();

    Ui::MainWindow *ui;
    LayerPanel *m_layerPanel = nullptr;
    ImportFilesPanel *m_importPanel = nullptr;
    SelectLocalisationWindow *m_selectLoc = nullptr;
    LayerManager m_manager;
    ExportWindow *expw; 

};

#endif
