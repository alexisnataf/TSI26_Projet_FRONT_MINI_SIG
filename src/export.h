#ifndef EXPORT_H
#define EXPORT_H

#include <QMainWindow>
#include <QString>
#include "geoback/layer_manager.h"

class QGroupBox;
class QLineEdit;
class QToolButton;
class QDialogButtonBox;


bool exportLayerShapefile(geoback::LayerManager &manager, geoback::LayerId id,
                          const QString &path, QString *error = nullptr);
bool exportRaster(const QString &path);
bool exportGml(const QString &path);

class ExportWindow : public QMainWindow
{
public:
    explicit ExportWindow(QWidget *parent = nullptr);

    // À appeler avant show() : gestionnaire du backend + couche à exporter
    void setLayer(geoback::LayerManager *manager, geoback::LayerId id)
    { m_manager = manager; m_layerId = id; }

private:
    void browse();
    void doExport();
    QLineEdit *m_lineEditDirectory;
    QToolButton *m_toolButtonBrowse;
    QGroupBox *m_groupShp;
    QLineEdit *m_lineEditShp;
    QGroupBox *m_groupRaster;
    QLineEdit *m_lineEditRaster;
    QGroupBox *m_groupGml = nullptr;
    QLineEdit *m_lineEditGml = nullptr;
    QDialogButtonBox *m_buttonBox;

    geoback::LayerManager *m_manager = nullptr;
    geoback::LayerId m_layerId = geoback::InvalidLayerId;
};

#endif // EXPORT_H
