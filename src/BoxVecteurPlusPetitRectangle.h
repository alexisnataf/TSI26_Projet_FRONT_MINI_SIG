#ifndef BOXVECTEURPLUSPETITRECTANGLE_H
#define BOXVECTEURPLUSPETITRECTANGLE_H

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


bool BVPPRexportShapefile(const QString &path);

class BVPlusPetitRect : public QMainWindow{
    Q_OBJECT
public:
    explicit BVPlusPetitRect(QWidget *parent = nullptr);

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


#endif // BOXVECTEURPLUSPETITRECTANGLE_H


