#include <iostream>
#include "geoback/version.hpp"
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include "qapplication.h"
#include "mainwindow.h"

int main(int argc, char *argv[]) {
    std::cout << "Projet Géomatique TSI26 Front OK" << std::endl;
    std::cout << geoback::gdalVersion() << std::endl;


    QApplication app(argc, argv);

    QQmlEngine engine;
    QQmlComponent component(&engine, "map.qml");
    QObject *object = component.create();
    
    MainWindow w;
    w.show(); // Affiche la fenêtre principale
    delete object;
    return app.exec(); // Lance la boucle d'événements

}
