#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QUrl>
#include <QQuickWidget>


MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    // Charge fichier QML
    ui->quickWidgetMap->setSource(QUrl::fromLocalFile("../src/map.qml"));
    ui->quickWidgetMap->setResizeMode(QQuickWidget::SizeRootObjectToView);

}
MainWindow::~MainWindow()
{
    delete ui;
}

