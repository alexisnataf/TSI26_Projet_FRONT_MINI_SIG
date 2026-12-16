#ifndef EXPORT_H
#define EXPORT_H

#include <QMainWindow>
#include <QString>
#include "geoback/layer_manager.h"

class QComboBox;
class QGroupBox;
class QLineEdit;
class QToolButton;
class QDialogButtonBox;

bool exportLayerShapefile(geoback::LayerManager &manager, geoback::LayerId id,
                          const QString &path, QString *error = nullptr);

bool exportRaster(geoback::LayerManager &manager, geoback::LayerId id,
                  const QString &path, QString *error = nullptr);

bool exportGml(geoback::LayerManager &manager, geoback::LayerId id,
               const QString &path, QString *error = nullptr);


class ExportWindow : public QMainWindow
{
public:
    explicit ExportWindow(QWidget *parent = nullptr);

    // Gestionnaire du backend (à donner une fois, au démarrage)
    void setManager(geoback::LayerManager *manager) { m_manager = manager; }

    // Ouvre la fenêtre avec la couche `id` présélectionnée (InvalidLayerId = la première)
    void openForLayer(geoback::LayerId id);

    // Recharge la liste des couches depuis le backend en gardant la sélection si possible
    void refreshLayers();

private:
    void fillLayers(geoback::LayerId select);
    void onLayerChanged();
    geoback::LayerId currentLayerId() const;
    void browse();
    void doExport();

    QComboBox *m_comboLayer;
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
};

#endif // EXPORT_H
