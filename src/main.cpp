#include <iostream>
#include "geoback/version.hpp"
#include <QQuickView>
#include <QQuickItem>
#include <QQmlApplicationEngine>
#include "qapplication.h"
#include "mainwindow.h"

int main(int argc, char *argv[]) {
    std::cout << "Projet Géomatique TSI26 Front OK" << std::endl;
    std::cout << geoback::gdalVersion() << std::endl;


    QApplication app(argc, argv);

    /*
    QQmlApplicationEngine engine("../src/map.qml");
    QObject *rootObject = engine.rootObjects().first();
    QQuickWindow *qmlWindow = qobject_cast<QQuickWindow *>(rootObject);
    QWidget *container = QWidget::createWindowContainer(qmlWindow);
    container->setMinimumSize(qmlWindow->size());
    */
   
    MainWindow w;

    //w.setMenuWidget(container);
    //w.setMinimumSize(qmlWindow->size());

    w.show(); // Affiche la fenêtre principale

    return app.exec(); // Lance la boucle d'événements

}
