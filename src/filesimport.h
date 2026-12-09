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

signals:
    void vectorImported(const QString &filePath);    

private:
    QRadioButton *radioVector;
    QRadioButton *radioRaster;
    QLineEdit *editVector;
    QLineEdit *editRaster;

    QString vectorFile;
    QString rasterFile;
};

#endif // FILESIMPORT_H
