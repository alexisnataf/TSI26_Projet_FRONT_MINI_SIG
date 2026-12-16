#ifndef BOX_VECTEUR_INTERSECTION_H
#define BOX_VECTEUR_INTERSECTION_H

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


bool BVIexportShapefile(const QString &path);

class BVIntersection : public QMainWindow{
    Q_OBJECT
public:
    explicit BVIntersection(QWidget *parent = nullptr);

private:
    void browse();
    void doExport();
    void browseVecteurFiles();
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

#endif // BOX_VECTEUR_INTERSECTION_H


