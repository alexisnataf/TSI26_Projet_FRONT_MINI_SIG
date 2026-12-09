#ifndef FILESIMPORT_H
#define FILESIMPORT_H

#include <QWidget>
#include <QLineEdit>
#include <QGroupBox>
#include <QPushButton>
#include <QToolButton>

class ImportFilesPanel : public QWidget {
    Q_OBJECT

public:
    explicit ImportFilesPanel(QWidget *parent = nullptr);

private slots:
    void browseVectorFiles();
    void browseRasterFiles();
    void importButton();
    void browseGmlFiles();

signals:
    void vectorImported(const QString &filePath);    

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
