#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QVector>

class LayerPanel;
class ImportFilesPanel;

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
    void setupImportFiles();

    Ui::MainWindow *ui;
    LayerPanel *m_layerPanel = nullptr;
    ImportFilesPanel *m_importPanel = nullptr;
};

#endif // MAINWINDOW_H
