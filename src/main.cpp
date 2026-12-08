#include <iostream>
#include "export.h"
#include "geoback/version.hpp"
#include <QQuickView>
#include <QQuickItem>
#include <QQmlApplicationEngine>
#include "qapplication.h"
#include "mainwindow.h"

int main(int argc, char *argv[]) {
    std::cout << "Projet Géomatique TSI26 Front OK" << std::endl;
    std::cout << geoback::gdalVersion() << std::endl;
    QCoreApplication::setAttribute(Qt::AA_UseSoftwareOpenGL);


    QApplication app(argc, argv);
    QSurfaceFormat fmt;
    fmt.setVersion(3, 3);
    fmt.setProfile(QSurfaceFormat::CoreProfile);
    QSurfaceFormat::setDefaultFormat(fmt);

    MainWindow w;
    w.resize(1024, 768);
    w.show();  // Affiche la fenêtre principale
    return app.exec(); // Lance la boucle d'événements

}