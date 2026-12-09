#ifndef BOXVECTEURINTERSECTION_H
#define BOXVECTEURINTERSECTION_H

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

class BVIntersection : public QMainWindow
{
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
};


#endif // BOXVECTEURIntersection_H


