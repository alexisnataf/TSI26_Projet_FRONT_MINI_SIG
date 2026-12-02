#include <iostream>
#include "export.h"
#include "geoback/version.hpp"
#include "qapplication.h"
#include "mainwindow.h"

int main(int argc, char *argv[]) {
    std::cout << "Projet Géomatique TSI26 Front OK" << std::endl;
    std::cout << geoback::gdalVersion() << std::endl;


    QApplication app(argc, argv);

    MainWindow w;
    ExportWindow expw;
    w.show();  // Affiche la fenêtre principale
    expw.show();

    return app.exec(); // Lance la boucle d'événements
}
