#include "export.h"
#include "geoback/layer_manager.h"
#include "qpushbutton.h"

#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QStatusBar>
#include <QToolButton>


bool exportLayerShapefile(geoback::LayerManager &manager, geoback::LayerId id,
                          const QString &path, QString *error)
{
    try {
        manager.exportLayer(id, path.toStdString());
        return true;
    } catch (const std::exception &e) {   // geoback::Error (LayerNotFound, ExportError...)
        if (error) *error = QString::fromUtf8(e.what());
        return false;
    }
}


bool exportLayerRaster(geoback::LayerManager &manager, geoback::LayerId id,
                       const QString &path, QString *error)
{
    try {
        manager.exportLayer(id, path.toStdString());
        return true;
    } catch (const std::exception &e) {
        if (error) *error = QString::fromUtf8(e.what());
        return false;
    }
}

ExportWindow::ExportWindow(QWidget *parent) : QMainWindow(parent)
{
    QCoreApplication::setAttribute(Qt::AA_UseSoftwareOpenGL);

    setWindowTitle("Exporter");
    resize(525, 325);

    auto *central = new QWidget(this);
    setCentralWidget(central);

    // Destination
    auto *groupDestination = new QGroupBox("Destination", central);
    groupDestination->setGeometry(10, 0, 502, 73);
    auto *gridDestination = new QGridLayout(groupDestination);
    auto *labelDirectory = new QLabel("Dossier de sortie");
    m_lineEditDirectory = new QLineEdit(QDir::homePath());
    m_toolButtonBrowse = new QToolButton;
    m_toolButtonBrowse->setText("Parcourir…");
    gridDestination->addWidget(labelDirectory, 0, 0);
    gridDestination->addWidget(m_lineEditDirectory, 0, 1);
    gridDestination->addWidget(m_toolButtonBrowse, 0, 2);

    // Shapefile
    m_groupShp = new QGroupBox("Exporter en Shapefile (.shp)", central);
    m_groupShp->setGeometry(10, 90, 502, 71);
    m_groupShp->setCheckable(true);
    m_groupShp->setChecked(false);
    auto *formShp = new QFormLayout(m_groupShp);
    m_lineEditShp = new QLineEdit("vue.shp");
    formShp->addRow("Nom du fichier", m_lineEditShp);

    // Raster
    m_groupRaster = new QGroupBox("Exporter en raster (GeoTIFF)", central);
    m_groupRaster->setGeometry(10, 170, 502, 71);
    m_groupRaster->setCheckable(true);
    m_groupRaster->setChecked(false);
    auto *formRaster = new QFormLayout(m_groupRaster);
    m_lineEditRaster = new QLineEdit("vue.tif");
    formRaster->addRow("Nom du fichier", m_lineEditRaster);

    // Boutons Exporter / Annuler
    m_buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                       Qt::Horizontal, central);
    m_buttonBox->setGeometry(10, 250, 502, 27);

    m_buttonBox->button(QDialogButtonBox::Ok)->setText("Exporter");
    m_buttonBox->button(QDialogButtonBox::Cancel)->setText("Annuler");
    setMenuBar(new QMenuBar(this));
    setStatusBar(new QStatusBar(this));

    connect(m_toolButtonBrowse, &QToolButton::clicked, this, &ExportWindow::browse);
    connect(m_buttonBox, &QDialogButtonBox::accepted, this, &ExportWindow::doExport);
    connect(m_buttonBox, &QDialogButtonBox::rejected, this, &QWidget::close);
}

void ExportWindow::browse()
{
    const QString dir = QFileDialog::getExistingDirectory(this, "Dossier de sortie",
                                                          m_lineEditDirectory->text());
    if (!dir.isEmpty())
        m_lineEditDirectory->setText(dir);
}

void ExportWindow::doExport()
{
    const QString dir = m_lineEditDirectory->text();
    if (!QDir(dir).exists()) {
        QMessageBox::warning(this, "Export", "Le dossier de sortie n'existe pas.");
        return;
    }
    if (!m_groupShp->isChecked() && !m_groupRaster->isChecked()) {
        QMessageBox::information(this, "Export", "Coche au moins un format d'export.");
        return;
    }

    QStringList ok, ko;
    if (m_groupShp->isChecked()) {
        if (!m_manager || m_layerId == geoback::InvalidLayerId) {
            QMessageBox::warning(this, "Export", "Aucune couche vecteur à exporter.");
            return;
        }
        QString name = m_lineEditShp->text().trimmed();
        if (!name.endsWith(".shp", Qt::CaseInsensitive))
            name += ".shp";                      // exigé par le backend
        const QString p = QDir(dir).filePath(name);

        QString err;
        if (exportLayerShapefile(*m_manager, m_layerId, p, &err)) ok << p;
        else ko << p + " : " + err;
    }

    if (m_groupRaster->isChecked()) {
        if (!m_manager || m_layerId == geoback::InvalidLayerId) {
            QMessageBox::warning(this, "Export", "Aucune couche raster à exporter.");
            return;
        }
        QString name = m_lineEditRaster->text().trimmed();
        if (!name.endsWith(".tif", Qt::CaseInsensitive)
            && !name.endsWith(".tiff", Qt::CaseInsensitive))
            name += ".tif";
        const QString p = QDir(dir).filePath(name);

        QString err;
        if (exportLayerRaster(*m_manager, m_layerId, p, &err)) ok << p;
        else ko << p + " : " + err;
    }

    QString msg;
    if (!ok.isEmpty()) msg += "Exporté :\n" + ok.join('\n') + "\n";
    if (!ko.isEmpty()) msg += "Échec :\n" + ko.join('\n');
    QMessageBox::information(this, "Export", msg);
}
