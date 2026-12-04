#ifndef BOXRASTERLIGNESNIVEAU_H
#define BOXRASTERLIGNESNIVEAU_H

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


bool BRLexportShapefile(const QString &path);

class BRLignesNiveau : public QMainWindow
{
public:
    explicit BRLignesNiveau(QWidget *parent = nullptr);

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


#endif // BOXRASTERLignesNiveau_H


