#ifndef BOX_INTERSECTION_SHAPEFILE_GML_H
#define BOX_INTERSECTION_SHAPEFILE_GML_H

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


bool BIexportGML(const QString &path);

class BIntersectionShapefileGML : public QMainWindow{
    Q_OBJECT
public:
    explicit BIntersectionShapefileGML(QWidget *parent = nullptr);

private:
    void browse();
    void doExport();
    void browseVecteurFiles();
    void browseGMLFiles();
    void browseIntersectedFiles();

    QLineEdit *m_lineEditDirectory;
    QToolButton *m_toolButtonBrowse;
    QGroupBox *m_groupShp;
    QLineEdit *m_lineEditShp;
    QGroupBox *m_groupVecteur;
    QLineEdit *m_lineEditVecteur;
    QDialogButtonBox *m_buttonBox;
    QString Vecteurfile;
    QRadioButton *radioVecteur;
    QLineEdit *editVecteur;
    QLineEdit *editIntersected;
    geoback::LayerManager manager;

signals:
    // Un fichier a été choisi et validé par « Importer » (raster = GeoTIFF)
    void layerFileSelected(const QString& path, bool raster);
};

#endif // BOX_INTERSECTION_SHAPEFILE_GML_H


