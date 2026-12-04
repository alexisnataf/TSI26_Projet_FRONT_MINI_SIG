#ifndef BOXRASTERCALCULATOR_H
#define BOXRASTERCALCULATOR_H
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


bool BRCexportShapefile(const QString &path);
bool BRCexportRaster(const QString &path);

class BRCalculator : public QMainWindow
{
public:
    explicit BRCalculator(QWidget *parent = nullptr);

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


#endif // BOXRASTERCALCULATOR_H

