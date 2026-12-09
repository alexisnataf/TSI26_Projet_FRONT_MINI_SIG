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
    // Le format OpenGL doit être défini AVANT la création de QApplication.
    // Ne pas forcer Qt::AA_UseSoftwareOpenGL : sous Windows il charge
    // opengl32sw.dll (Mesa logiciel, GLSL <= 1.30) incompatible avec nos shaders 3.30.
    QSurfaceFormat fmt;
    fmt.setVersion(3, 3);
    fmt.setProfile(QSurfaceFormat::CoreProfile);
    QSurfaceFormat::setDefaultFormat(fmt);

    QApplication app(argc, argv);

    MainWindow w;
    w.resize(1024, 551);
    w.show();  // Affiche la fenêtre principale
    return app.exec(); // Lance la boucle d'événements

}