#include "projectsave.h"

#include <QCoreApplication>
#include <QMainWindow>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QFileDialog>
#include <QDebug>
#include <QTextEdit>
#include <QGridLayout>

SaveProjectPanel::SaveProjectPanel(QWidget *parent)
    : QWidget(parent)
{
    setWindowFlags(Qt::Window);
    setWindowTitle("Sauvegarder le projet");
    resize(525, 325);

    QVBoxLayout *layoutPrincipal = new QVBoxLayout(this);
    layoutPrincipal->setContentsMargins(10, 10, 10, 10);
    layoutPrincipal->setSpacing(8);

    ////// Cadre du groupe vecteur /////
    vectorGrpBox = new QGroupBox ("Projet (.txt)");


    auto *gridVector = new QGridLayout(vectorGrpBox);

    editVector = new QLineEdit(vectorGrpBox);
    editVector->setReadOnly(true);

    vectorButton = new QToolButton(vectorGrpBox);
    vectorButton->setText("...");

    gridVector->addWidget(editVector, 0,0);
    gridVector->addWidget(vectorButton, 0,1);


    /////// Fonctionnement du bouton d'import ////////
    QPushButton *importButton = new QPushButton("Sauvegarder", this);

    layoutPrincipal->addWidget(vectorGrpBox);
    layoutPrincipal->addWidget(importButton);
    layoutPrincipal->addStretch();

    connect(vectorButton, &QToolButton::clicked, this, &SaveProjectPanel::browseVectorFiles);
    connect(importButton, &QToolButton::clicked, this, &SaveProjectPanel::importButton);
}

void SaveProjectPanel::browseVectorFiles(){
    QString file = QFileDialog::getSaveFileName(this, "Choisir un fichier", QString(".txt"), "Projet (*.txt)");
    if (!file.isEmpty()){
        vectorFile = file;
        editVector->setText(file);
        vectorGrpBox->setChecked(true);
    }
}


void SaveProjectPanel::importButton(){
        emit layerFileSelected(vectorFile, false);
}
