#ifndef BOXRASTERASPECT_H
#define BOXRASTERASPECT_H

#include <QMainWindow>
#include <QString>
#include <QLineEdit>
#include <QRadioButton>
#include <QPushButton>
#include <QComboBox>
#include <QLineEdit>

#include "geoback/layer_manager.h"

class QGroupBox;
class QLineEdit;
class QToolButton;
class QDialogButtonBox;


bool BRAexportRaster(const QString &path);

class BRAspect: public QMainWindow{
    Q_OBJECT
public:
    explicit BRAspect(QWidget *parent = nullptr);

private:
    void browse();
    void doExport();
    void browseRasterFiles();

    QLineEdit *m_lineEditDirectory;
    QToolButton *m_toolButtonBrowse;
    QGroupBox *m_groupShp;
    QLineEdit *m_lineEditShp;
    QGroupBox *m_groupRaster;
    QLineEdit *m_lineEditRaster;
    QDialogButtonBox *m_buttonBox;
    QString rasterfile;
    QRadioButton *radioRaster;
    QLineEdit *editRaster;
    geoback::LayerManager manager;

signals:
    // Un fichier a été choisi et validé par « Importer » (raster = GeoTIFF)
    void layerFileSelected(const QString& path, bool raster);
};


#endif // BOXRASTERASPECT_H


