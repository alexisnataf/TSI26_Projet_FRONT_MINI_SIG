#ifndef BOXRASTERASPECT_H
#define BOXRASTERASPECT_H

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


bool BRAexportRaster(const QString &path);

class BRAspect: public QMainWindow
{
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
};


#endif // BOXRASTERASPECT_H


