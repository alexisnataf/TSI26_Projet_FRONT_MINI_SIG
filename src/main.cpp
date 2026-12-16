#include <iostream>
#include <QSurfaceFormat>
#include "export.h"
#include "geoback/version.hpp"
#include "qapplication.h"
#include "mainwindow.h"
#include "theme.h"
#include "uitweaks.h"

int main(int argc, char *argv[]) {
    std::cout << "Projet Géomatique TSI26 Front OK" << std::endl;
    std::cout << geoback::gdalVersion() << std::endl;
    // Le format OpenGL doit être défini AVANT la création de QApplication :
    // la carte (MapWidget) utilise des shaders GLSL 3.30, il faut donc un contexte 3.3 core.
    // Ne PAS ajouter Qt::AA_UseSoftwareOpenGL : sous Windows il charge opengl32sw.dll
    // (Mesa logiciel, OpenGL 3.0 max) et la carte ne s'affiche plus. Sous Linux il est ignoré.
    QSurfaceFormat fmt;
    fmt.setVersion(3, 3);
    fmt.setProfile(QSurfaceFormat::CoreProfile);
    QSurfaceFormat::setDefaultFormat(fmt);

    QApplication app(argc, argv);

    theme::init();   // thème clair ou sombre, selon le dernier choix (src/theme.cpp)

    MainWindow w;
    uitweaks::apply(&w);   // petites améliorations de l'interface (src/uitweaks.cpp)
    theme::addToggleButton(&w);
    w.resize(1024, 551);
    w.show();  // Affiche la fenêtre principale
    return app.exec(); // Lance la boucle d'événements

}