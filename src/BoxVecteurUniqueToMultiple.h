#ifndef BOXVECTEURUNIQUETOMULTIPLE_H
#define BOXVECTEURUNIQUETOMULTIPLE_H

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


bool BVUMexportShapefile(const QString &path);

class BVUniqueToMultiple : public QMainWindow{
    Q_OBJECT
public:
    explicit BVUniqueToMultiple(QWidget *parent = nullptr);

private:
    void browse();
    void doExport();
    void browseVecteurFiles();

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
    geoback::LayerManager manager;


signals:
    // Un fichier a été choisi et validé par « Importer » (raster = GeoTIFF)
    void layerFileSelected(const QString& path, bool raster);
};


#endif // BOXVECTEURUniqueToMultiple_H


