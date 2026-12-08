#include "filesimport.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QFileDialog>
#include <QDebug>
#include <QWidget>
#include <QGroupBox>

ImportFilesPanel::ImportFilesPanel(QWidget *parent)
    : QWidget(parent)
{
    setWindowFlags(Qt::Window);
    setWindowTitle("Importer des données");

    QWidget *central = new QWidget(this);
    QVBoxLayout *layoutPrincipal = new QVBoxLayout(central);

    ////// Cadre du groupe vecteur /////

    radioVector = new QRadioButton("Vecteur (.shp)", central);
    QHBoxLayout *vectorLineEdit = new QHBoxLayout();
    editVector = new QLineEdit(central);
    editVector->setReadOnly(true);
    QPushButton *vectorButton = new QPushButton("...", central);
    vectorButton->setMaximumWidth(30);
    vectorLineEdit->addWidget(editVector);
    vectorLineEdit->addWidget(vectorButton);

    ///// Cadre du groupe gml /////

    radioGml = new QRadioButton("GML (.gml .GML .xml)", central);
    QHBoxLayout *gmlLineEdit = new QHBoxLayout();
    editGml = new QLineEdit(central);
    editGml->setReadOnly(true);
    QPushButton *gmlButton = new QPushButton("...", central);
    gmlButton->setMaximumWidth(30);
    gmlLineEdit->addWidget(editGml);
    gmlLineEdit->addWidget(gmlButton);

    ///// Cadre du groupe raster //////

    radioRaster = new QRadioButton("Raster (.GeoTIFF)", central);
    QHBoxLayout *rasterLineEdit = new QHBoxLayout();
    editRaster = new QLineEdit(central);
    editRaster->setReadOnly(true);
    QPushButton *rasterButton = new QPushButton("...", central);
    rasterButton->setMaximumWidth(30);
    rasterLineEdit->addWidget(editRaster);
    rasterLineEdit->addWidget(rasterButton);

    /////// Fonctionnement du bouton d'import ////////
    QPushButton *importButton = new QPushButton("Importer", central);

    layoutPrincipal->addWidget(radioVector);
    layoutPrincipal->addLayout(vectorLineEdit);
    layoutPrincipal->addWidget(radioGml);
    layoutPrincipal->addLayout(gmlLineEdit);
    layoutPrincipal->addWidget(radioRaster);
    layoutPrincipal->addLayout(rasterLineEdit);
    layoutPrincipal->addWidget(importButton);
    layoutPrincipal->addStretch();
    

    QVBoxLayout *layoutFenetre = new QVBoxLayout(this);
    layoutFenetre->setContentsMargins(0, 0, 0, 0);
    layoutFenetre->addWidget(central);
    setMinimumSize(qMax(sizeHint().width(), 450), sizeHint().height());

    connect(vectorButton, SIGNAL(clicked(bool)), this, SLOT(browseVectorFiles()));
    connect(gmlButton, SIGNAL(clicked(bool)), this, SLOT(browseGmlFiles()));
    connect(rasterButton, SIGNAL(clicked(bool)), this, SLOT(browseRasterFiles()));
    connect(importButton, SIGNAL(clicked(bool)), this, SLOT(importButton()));
}

void ImportFilesPanel::browseVectorFiles(){
    QString file = QFileDialog::getOpenFileName(this, "Choisir un fichier", QString(), "Shapefile (*.shp)");
    if (!file.isEmpty()){
        vectorFile = file;
        editVector->setText(file);
        radioVector->setChecked(true);
    }
}

void ImportFilesPanel::browseGmlFiles(){
    QString file = QFileDialog::getOpenFileName(this, "Choisir un fichier", QString(), "GML (*.gml *.GML *.xml)");
    if (!file.isEmpty()){
        gmlFile = file;
        editGml->setText(file);
        radioGml->setChecked(true);
    }
}

void ImportFilesPanel::browseRasterFiles(){
    QString file = QFileDialog::getOpenFileName(this, "Choisir un fichier", QString(), "GeoTIFF (*.tif *.tiff *.GeoTIFF)");
    if (!file.isEmpty()){
        rasterFile = file;
        editRaster->setText(file);
        radioRaster->setChecked(true);
    }
}

void ImportFilesPanel::importButton(){
    if(radioVector->isChecked() && !vectorFile.isEmpty()){
        qDebug() << "Import de la couche vecteur :" << vectorFile;
    }
    else if (radioGml->isChecked() && !gmlFile.isEmpty()){
        qDebug() << "Import de la couche GML :" << gmlFile;
    }
    else if (radioRaster->isChecked() && !rasterFile.isEmpty()){
        qDebug() <<"Import de la couche raster :" << rasterFile;
    }
}