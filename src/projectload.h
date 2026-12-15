#ifndef PROJECTLOAD_H
#define PROJECTLOAD_H

#include <QWidget>
#include <QLineEdit>
#include <QGroupBox>
#include <QPushButton>
#include <QToolButton>

class LoadProjectPanel : public QWidget {
    Q_OBJECT

public:
    explicit LoadProjectPanel(QWidget *parent = nullptr);

private slots:
    void browseVectorFiles();
    //void browseRasterFiles();
    void importButton();
    //void browseGmlFiles();

private:
    QGroupBox *vectorGrpBox;
    QGroupBox *rasterGrpBox;
    QGroupBox *gmlGrpBox;

    QToolButton *vectorButton;
    QToolButton *rasterButton;
    QToolButton *gmlButton;

    QLineEdit *editVector;
    QLineEdit *editRaster;
    QLineEdit *editGml; 

    QString vectorFile;
    QString rasterFile;
    QString gmlFile;

signals:
    // Un fichier a été choisi et validé par « Importer » (raster = GeoTIFF)
    void layerFileSelected(const QString& path, bool raster);

};

#endif // FILESIMPORT_H
