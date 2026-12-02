#ifndef EXPORT_H
#define EXPORT_H
#include <QMainWindow>
#include <QString>

class QGroupBox;
class QLineEdit;
class QToolButton;
class QDialogButtonBox;


bool exportShapefile(const QString &path);
bool exportRaster(const QString &path);


class ExportWindow : public QMainWindow
{
public:
    explicit ExportWindow(QWidget *parent = nullptr);

private:
    void browse();
    void doExport();

    QLineEdit *m_lineEditDirectory;
    QToolButton *m_toolButtonBrowse;
    QGroupBox *m_groupShp;
    QLineEdit *m_lineEditShp;
    QGroupBox *m_groupRaster;
    QLineEdit *m_lineEditRaster;
    QDialogButtonBox *m_buttonBox;
};


#endif // EXPORT_H
