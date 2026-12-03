#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "export.h"
#include <QMainWindow>
#include <QString>
#include <QStringList>
#include "layer_manager.h"

class LayerPanel;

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

private:
    void setupLayerPanel();

    Ui::MainWindow *ui;
    LayerPanel *m_layerPanel = nullptr;
    LayerManager m_manager;
    ExportWindow *expw; //afficher la fenetre d'export

};

#endif // MAINWINDOW_H
