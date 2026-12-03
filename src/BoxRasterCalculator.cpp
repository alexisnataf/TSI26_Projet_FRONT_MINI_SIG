#include "BoxRasterCalculator.h"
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


bool BRCexportShapefile(const QString &path)
{
    Q_UNUSED(path);
    return false; // pas encore implemente
}

bool BRCexportRaster(const QString &path)
{
    Q_UNUSED(path);
    return false; // pas encore implemente
}


BRCalculator::BRCalculator(QWidget *parent) : QMainWindow(parent)
{
    QCoreApplication::setAttribute(Qt::AA_UseSoftwareOpenGL);

    setWindowTitle("Raster Calculcator");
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

    // Boutons OK / Annuler
    m_buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                       Qt::Horizontal, central);
    m_buttonBox->setGeometry(10, 250, 502, 27);

    setMenuBar(new QMenuBar(this));
    setStatusBar(new QStatusBar(this));


    connect(m_toolButtonBrowse, &QToolButton::clicked, this, &BRCalculator::browse);
    connect(m_buttonBox, &QDialogButtonBox::accepted, this, &BRCalculator::doExport);
    connect(m_buttonBox, &QDialogButtonBox::rejected, this, &QWidget::close);
}

void BRCalculator::browse()
{
    const QString dir = QFileDialog::getExistingDirectory(this, "Dossier de sortie",
                                                          m_lineEditDirectory->text());
    if (!dir.isEmpty())
        m_lineEditDirectory->setText(dir);
}

void BRCalculator::doExport()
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
        const QString p = QDir(dir).filePath(m_lineEditShp->text());
        (BRCexportShapefile(p) ? ok : ko) << p;
    }
    if (m_groupRaster->isChecked()) {
        const QString p = QDir(dir).filePath(m_lineEditRaster->text());
        (BRCexportRaster(p) ? ok : ko) << p;
    }

    QString msg;
    if (!ok.isEmpty()) msg += "Exporté :\n" + ok.join('\n') + "\n";
    if (!ko.isEmpty()) msg += "Échec (export non implémenté) :\n" + ko.join('\n');
    QMessageBox::information(this, "Export", msg);
}
