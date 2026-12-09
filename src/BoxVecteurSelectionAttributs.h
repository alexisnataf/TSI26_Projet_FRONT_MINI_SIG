#ifndef BOXVECTEURSELECTIONATTRIBUTS_H
#define BOXVECTEURSELECTIONATTRIBUTS_H

#include <QMainWindow>
#include <QString>
#include <QLineEdit>
#include <QIntValidator>
#include <QRadioButton>
#include <QPushButton>
#include <QComboBox>
#include <QLineEdit>


class QGroupBox;
class QLineEdit;
class QToolButton;
class QDialogButtonBox;


bool BVSAexportShapefile(const QString &path);

class BVSelectionAttributs : public QMainWindow
{
public:
    explicit BVSelectionAttributs(QWidget *parent = nullptr);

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
};


#endif // BOXVECTEURSelectionAttributs_H

