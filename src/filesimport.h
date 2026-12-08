#ifndef FILESIMPORT_H
#define FILESIMPORT_H


#include <QLineEdit>
#include <QMainWindow>
#include <QRadioButton>
#include <QRadioButton>
#include <QPushButton>
#include <QComboBox>
#include <QLineEdit>

class ImportFilesPanel : public QWidget {
    Q_OBJECT

public:
    explicit ImportFilesPanel(QWidget *parent = nullptr);

private slots:
    void browseVectorFiles();
    void browseRasterFiles();
    void importButton();
    void browseGmlFiles();

private:
    QRadioButton *radioVector;
    QRadioButton *radioRaster;
    QRadioButton *radioGml;
    
    QLineEdit *editVector;
    QLineEdit *editRaster;
    QLineEdit *editGml; 

    QString vectorFile;
    QString rasterFile;
    QString gmlFile;
};

#endif // FILESIMPORT_H
