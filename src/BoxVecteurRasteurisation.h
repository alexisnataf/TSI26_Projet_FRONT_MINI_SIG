#ifndef BOXVECTEURRASTEURISATION_H
#define BOXVECTEURRASTEURISATION_H

#include <QMainWindow>
#include <QString>
#include <QLineEdit>
#include <QRadioButton>
#include <QPushButton>
#include <QComboBox>
#include <QLineEdit>


class QGroupBox;
class QLineEdit;
class QToolButton;
class QDialogButtonBox;


bool BVRexportShapefile(const QString &path);

class BVRasteurisation : public QMainWindow
{
public:
    explicit BVRasteurisation(QWidget *parent = nullptr);

private:
    void browse();
    void doExport();
    void browseVecteurFiles();

    QLineEdit *m_lineEditDirectory;
    QToolButton *m_toolButtonBrowse;
    QGroupBox *m_groupShp;
    QLineEdit *m_lineEditShp;
    QGroupBox *m_groupRaster;
    QLineEdit *m_lineEditRaster;
    QDialogButtonBox *m_buttonBox;
    QString Vecteurfile;
    QRadioButton *radioVecteur;
    QLineEdit *editVecteur;
};


#endif // BOXRASTEVRasteurisation_H


