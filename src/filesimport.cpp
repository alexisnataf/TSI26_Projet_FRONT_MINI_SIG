#include "filesimport.h"

#include <QCoreApplication>
#include <QMainWindow>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QFileDialog>
#include <QDebug>
#include <QTextEdit>
#include <QGridLayout>

ImportFilesPanel::ImportFilesPanel(QWidget *parent)
    : QWidget(parent)
{
    setWindowFlags(Qt::Window);
    setWindowTitle("Importer des données");
    resize(525, 325);

    QVBoxLayout *layoutPrincipal = new QVBoxLayout(this);
    layoutPrincipal->setContentsMargins(10, 10, 10, 10);
    layoutPrincipal->setSpacing(8);

    ////// Cadre du groupe vecteur /////
    vectorGrpBox = new QGroupBox ("Vecteur (.shp .gpkg .geojson)");
    vectorGrpBox->setCheckable(true);
    vectorGrpBox->setChecked(false);

    auto *gridVector = new QGridLayout(vectorGrpBox);

    editVector = new QLineEdit(vectorGrpBox);
    editVector->setReadOnly(true);

    vectorButton = new QToolButton(vectorGrpBox);
    vectorButton->setText("...");

    gridVector->addWidget(editVector, 0,0);
    gridVector->addWidget(vectorButton, 0,1);

    ///// Cadre du groupe gml /////

    gmlGrpBox = new QGroupBox ("GML (.gml .GML .xml)");
    gmlGrpBox->setCheckable(true);
    gmlGrpBox->setChecked(false);

    auto *gridGML = new QGridLayout(gmlGrpBox);

    editGml = new QLineEdit(gmlGrpBox);
    editGml->setReadOnly(true);

    gmlButton = new QToolButton(gmlGrpBox);
    gmlButton->setText("...");

    gridGML->addWidget(editGml, 0,0);
    gridGML->addWidget(gmlButton, 0,1);

    ////// Cadre du groupe raster /////
    rasterGrpBox = new QGroupBox ("GeoTIFF (.tif, .tiff)");
    rasterGrpBox->setCheckable(true);
    rasterGrpBox->setChecked(false);

    auto *gridRaster = new QGridLayout(rasterGrpBox);

    editRaster = new QLineEdit(rasterGrpBox);
    editRaster->setReadOnly(true);

    rasterButton = new QToolButton(rasterGrpBox);
    rasterButton->setText("...");

    gridRaster->addWidget(editRaster, 0,0);
    gridRaster->addWidget(rasterButton, 0,1);


    /////// Fonctionnement du bouton d'import ////////
    QPushButton *importButton = new QPushButton("Importer", this);

    layoutPrincipal->addWidget(vectorGrpBox);
    layoutPrincipal->addWidget(rasterGrpBox);
    layoutPrincipal->addWidget(gmlGrpBox);
    layoutPrincipal->addWidget(importButton);
    layoutPrincipal->addStretch();

    connect(vectorButton, &QToolButton::clicked, this, &ImportFilesPanel::browseVectorFiles);
    connect(gmlButton, &QToolButton::clicked, this, &ImportFilesPanel::browseGmlFiles);
    connect(rasterButton, &QToolButton::clicked, this, &ImportFilesPanel::browseRasterFiles);
    connect(importButton, &QToolButton::clicked, this, &ImportFilesPanel::importButton);
}

void ImportFilesPanel::browseVectorFiles(){
    QString file = QFileDialog::getOpenFileName(this, "Choisir un fichier", QString(),
        "Couches vecteur (*.shp *.gpkg *.geojson *.json);;Shapefile (*.shp);;"
        "GeoPackage (*.gpkg);;GeoJSON (*.geojson *.json)");
    if (!file.isEmpty()){
        vectorFile = file;
        editVector->setText(file);
        vectorGrpBox->setChecked(true);
    }
}

void ImportFilesPanel::browseGmlFiles(){
    QString file = QFileDialog::getOpenFileName(this, "Choisir un fichier", QString(), "GML (*.gml *.GML *.xml)");
    if (!file.isEmpty()){
        gmlFile = file;
        editGml->setText(file);
        gmlGrpBox->setChecked(true);
    }
}

void ImportFilesPanel::browseRasterFiles(){
    QString file = QFileDialog::getOpenFileName(this, "Choisir un fichier", QString(), "GeoTIFF (*.tif *.tiff *.GeoTIFF)");
    if (!file.isEmpty()){
        rasterFile = file;
        editRaster->setText(file);
        rasterGrpBox->setChecked(true);
    }
}

void ImportFilesPanel::importButton(){
    // Chaque groupe coché est envoyé à la fenêtre principale, qui l'importe via geoback
    if (vectorGrpBox->isChecked() && !vectorFile.isEmpty())
        emit layerFileSelected(vectorFile, false);
    if (gmlGrpBox->isChecked() && !gmlFile.isEmpty())
        emit layerFileSelected(gmlFile, false);
    if (rasterGrpBox->isChecked() && !rasterFile.isEmpty())
        emit layerFileSelected(rasterFile, true);
}
