#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "export.h"
#include <QMainWindow>
#include <QVector>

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
    void onLayerVisibilityChanged(int id, bool visible);
    void onLayerOrderChanged(const QVector<int>& idsTopToBottom);

private:
    void setupLayerPanel();

    Ui::MainWindow *ui;
    LayerPanel *m_layerPanel = nullptr;
    ExportWindow *expw; //afficher la fenetre d'export

};

#endif // MAINWINDOW_H
