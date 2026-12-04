#ifndef BOXRASTERSLOPE_H
#define BOXRASTERSLOPE_H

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


bool BRSexportShapefile(const QString &path);
bool BRSexportRaster(const QString &path);

class BRSlope : public QMainWindow
{
public:
    explicit BRSlope(QWidget *parent = nullptr);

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


#endif // BOXRASTERSLOPE_H


