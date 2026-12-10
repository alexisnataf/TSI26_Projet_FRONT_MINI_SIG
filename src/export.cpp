#include "export.h"
#include "geoback/layer_manager.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QStatusBar>
#include <QToolButton>
#include <QVBoxLayout>

// Fichiers qui composent un shapefile
static const char *const kShpParts[] = {".shp", ".shx", ".dbf", ".prj", ".cpg"};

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

bool exportGml(const QString &path)
{
    Q_UNUSED(path);
    return false; // pas encore implémenté
}


ExportWindow::ExportWindow(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle("Exporter");
    resize(525, 360);

    auto *central = new QWidget(this);
    setCentralWidget(central);

    // Couche à exporter
    auto *groupLayer = new QGroupBox("Couche", central);
    auto *formLayer = new QFormLayout(groupLayer);
    m_comboLayer = new QComboBox;
    formLayer->addRow("Couche à exporter", m_comboLayer);

    // Destination
    auto *groupDestination = new QGroupBox("Destination", central);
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
    m_groupShp->setCheckable(true);
    m_groupShp->setChecked(true);
    auto *formShp = new QFormLayout(m_groupShp);
    m_lineEditShp = new QLineEdit("vue.shp");
    formShp->addRow("Nom du fichier", m_lineEditShp);

    // Raster
    m_groupRaster = new QGroupBox("Exporter en raster (GeoTIFF)", central);
    m_groupRaster->setCheckable(true);
    m_groupRaster->setChecked(false);
    auto *formRaster = new QFormLayout(m_groupRaster);
    m_lineEditRaster = new QLineEdit("vue.tif");
    formRaster->addRow("Nom du fichier", m_lineEditRaster);

    // Gml
    m_groupGml = new QGroupBox("Exporter en GML (.gml .GML .xml)", central);
    m_groupGml->setCheckable(true);
    m_groupGml->setChecked(false);
    auto *formGml = new QFormLayout(m_groupGml);
    m_lineEditGml = new QLineEdit("vue.gml");
    formGml->addRow("Nom du fichier", m_lineEditGml);

    // Boutons Exporter / Annuler
    m_buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                       Qt::Horizontal, central);
    m_buttonBox->button(QDialogButtonBox::Ok)->setText("Exporter");
    m_buttonBox->button(QDialogButtonBox::Cancel)->setText("Annuler");

    auto *layoutPrincipal = new QVBoxLayout(central);
    layoutPrincipal->addWidget(groupLayer);
    layoutPrincipal->addWidget(groupDestination);
    layoutPrincipal->addWidget(m_groupShp);
    layoutPrincipal->addWidget(m_groupRaster);
    layoutPrincipal->addWidget(m_groupGml);
    layoutPrincipal->addWidget(m_buttonBox);

    setMenuBar(new QMenuBar(this));
    setStatusBar(new QStatusBar(this));

    connect(m_comboLayer, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
            this, [this](int) { onLayerChanged(); });
    connect(m_toolButtonBrowse, &QToolButton::clicked, this, &ExportWindow::browse);
    connect(m_buttonBox, &QDialogButtonBox::accepted, this, &ExportWindow::doExport);
    connect(m_buttonBox, &QDialogButtonBox::rejected, this, &QWidget::close);
}

void ExportWindow::openForLayer(geoback::LayerId id)
{
    fillLayers(id);
    show();
    raise();
    activateWindow();
}

void ExportWindow::refreshLayers()
{
    fillLayers(currentLayerId());
}

void ExportWindow::fillLayers(geoback::LayerId select)
{
    m_comboLayer->blockSignals(true);
    m_comboLayer->clear();
    if (m_manager) {
        for (const geoback::LayerInfo &info : m_manager->listLayers()) {
            QString label = QString::fromStdString(info.name);
            if (info.kind == geoback::LayerKind::Raster) label += " (raster)";
            m_comboLayer->addItem(label, QVariant::fromValue<uint>(info.id));
        }
    }
    const int idx = m_comboLayer->findData(QVariant::fromValue<uint>(select));
    m_comboLayer->setCurrentIndex(idx >= 0 ? idx : (m_comboLayer->count() > 0 ? 0 : -1));
    m_comboLayer->blockSignals(false);
    onLayerChanged();
}

geoback::LayerId ExportWindow::currentLayerId() const
{
    if (m_comboLayer->currentIndex() < 0) return geoback::InvalidLayerId;
    return static_cast<geoback::LayerId>(m_comboLayer->currentData().toUInt());
}

// Nouvelle couche choisie : noms de fichiers par défaut + formats possibles
void ExportWindow::onLayerChanged()
{
    const geoback::LayerId id = currentLayerId();
    const bool hasLayer = (id != geoback::InvalidLayerId && m_manager);
    m_buttonBox->button(QDialogButtonBox::Ok)->setEnabled(hasLayer);
    if (!hasLayer) {
        statusBar()->showMessage("Aucune couche : importe d'abord une couche.");
        return;
    }
    try {
        const geoback::LayerInfo info = m_manager->getLayerInfo(id);
        const QString base = QString::fromStdString(info.name) + "_export";
        m_lineEditShp->setText(base + ".shp");
        m_lineEditRaster->setText(base + ".tif");
        m_lineEditGml->setText(base + ".gml");

        const bool vector = (info.kind == geoback::LayerKind::Vector);
        m_groupShp->setEnabled(vector);              // le backend n'exporte que les vecteurs en .shp
        m_groupShp->setChecked(vector);
        statusBar()->showMessage(QString("%1 objet(s)").arg(info.featureCount));
    } catch (const std::exception &e) {
        statusBar()->showMessage(QString::fromUtf8(e.what()));
    }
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
    const geoback::LayerId id = currentLayerId();
    if (!m_manager || id == geoback::InvalidLayerId) {
        QMessageBox::warning(this, "Export", "Aucune couche sélectionnée.");
        return;
    }
    const QString dir = m_lineEditDirectory->text();
    if (!QDir(dir).exists()) {
        QMessageBox::warning(this, "Export", "Le dossier de sortie n'existe pas.");
        return;
    }
    if (!m_groupShp->isChecked() && !m_groupRaster->isChecked() && !m_groupGml->isChecked()) {
        QMessageBox::information(this, "Export", "Coche au moins un format d'export.");
        return;
    }

    QStringList ok, ko;

    if (m_groupShp->isChecked()) {
        if (!m_manager || m_layerId == geoback::InvalidLayerId) {
            QMessageBox::warning(this, "Export", "Aucune couche vecteur à exporter.");
            return;
        }

    if (m_groupShp->isEnabled() && m_groupShp->isChecked()) {
        QString name = m_lineEditShp->text().trimmed();
        if (!name.endsWith(".shp", Qt::CaseInsensitive))
            name += ".shp";                      // exigé par le backend
        const QString p = QDir(dir).filePath(name);
        const QString stem = QFileInfo(p).absolutePath() + "/" + QFileInfo(p).completeBaseName();

        // Ne jamais écraser le fichier d'origine de la couche
        const geoback::LayerInfo info = m_manager->getLayerInfo(id);
        const QFileInfo src(QString::fromStdString(info.source.location));
        if (src.absolutePath() + "/" + src.completeBaseName() == stem) {
            QMessageBox::warning(this, "Export", "Le fichier de sortie est le fichier d'origine "
                                                 "de la couche : choisis un autre nom.");
            return;
        }

        // Le backend refuse d'écraser : on demande, puis on supprime l'ancien shapefile
        if (QFile::exists(p)) {
            const auto answer = QMessageBox::question(this, "Export",
                                                      QString("« %1 » existe déjà. Le remplacer ?").arg(p));
            if (answer != QMessageBox::Yes) return;
            for (const char *ext : kShpParts) QFile::remove(stem + ext);
        }

        QString err;
        if (exportLayerShapefile(*m_manager, id, p, &err)) ok << p;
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

    if (m_groupGml->isChecked()) {
        const QString p = QDir(dir).filePath(m_lineEditGml->text());
        if (exportGml(p)) ok << p;
        else ko << p + " : export GML non implémenté";
    }

    QString msg;
    if (!ok.isEmpty()) msg += "Exporté :\n" + ok.join('\n') + "\n";
    if (!ko.isEmpty()) msg += "Échec :\n" + ko.join('\n');
    if (ko.isEmpty()) QMessageBox::information(this, "Export", msg);
    else              QMessageBox::warning(this, "Export", msg);
}
