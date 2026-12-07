#include "BoxRasterExtraction.h"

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
#include <QTextEdit>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QFileDialog>
#include <QDebug>
#include <QWidget>
#include <QGroupBox>



bool BREexportRaster(const QString &path)
{
    Q_UNUSED(path);
    return false; // pas encore implemente
}


BRExtraction::BRExtraction(QWidget *parent)
    : QMainWindow(parent)
{
    QCoreApplication::setAttribute(Qt::AA_UseSoftwareOpenGL);

    setWindowTitle("Extraction par emprise");
    resize(525, 325);

    QWidget *central = new QWidget(this);
    setCentralWidget(central);

    QVBoxLayout *layoutPrincipal = new QVBoxLayout(central);
    layoutPrincipal->setContentsMargins(10, 10, 10, 10);
    layoutPrincipal->setSpacing(8);

    // === Partie haut : raster en entrée ===
    QGroupBox *groupEntree = new QGroupBox("Entrée", central);
    QVBoxLayout *layoutEntree = new QVBoxLayout(groupEntree);

    QLabel *labelRaster = new QLabel("Raster (.GeoTIFF)", groupEntree);

    QHBoxLayout *rasterLineEdit = new QHBoxLayout();
    editRaster = new QLineEdit(groupEntree);
    editRaster->setReadOnly(true);

    QPushButton *rasterButton = new QPushButton("...", groupEntree);
    rasterButton->setMaximumWidth(30);

    rasterLineEdit->addWidget(editRaster);
    rasterLineEdit->addWidget(rasterButton);

    layoutEntree->addWidget(labelRaster);
    layoutEntree->addLayout(rasterLineEdit);

    // === Partie milieu : chemin de l'emprise à utiliser ===

    QGroupBox *groupEmprise = new QGroupBox("Emprise à utiliser", central);
    QVBoxLayout *layoutEmprise = new QVBoxLayout(groupEmprise);

    QLabel *labelEmprise = new QLabel("Raster (.GeoTIFF) / Vecteur (.shp)", groupEmprise);

    QHBoxLayout *EmpriseLineEdit = new QHBoxLayout();
    editEmprise = new QLineEdit(groupEmprise);
    editEmprise->setReadOnly(true);

    QPushButton *EmpriseButton = new QPushButton("...", groupEmprise);
    EmpriseButton->setMaximumWidth(30);

    EmpriseLineEdit->addWidget(editEmprise);
    EmpriseLineEdit->addWidget(EmpriseButton);

    layoutEmprise->addWidget(labelEmprise);
    layoutEmprise->addLayout(EmpriseLineEdit);

    // === Partie bas : sortie et boutons ===
    QWidget *partieBas = new QWidget(central);
    QVBoxLayout *layoutBas = new QVBoxLayout(partieBas);
    layoutBas->setContentsMargins(0, 0, 0, 0);
    layoutBas->setSpacing(8);

    auto *groupDestination = new QGroupBox("Sortie", partieBas);
    auto *gridDestination = new QGridLayout(groupDestination);

    auto *labelDirectory = new QLabel("Dossier de sortie");
    m_lineEditDirectory = new QLineEdit(QDir::homePath());
    m_toolButtonBrowse = new QToolButton;
    m_toolButtonBrowse->setText("Parcourir…");

    gridDestination->addWidget(labelDirectory, 0, 0);
    gridDestination->addWidget(m_lineEditDirectory, 0, 1);
    gridDestination->addWidget(m_toolButtonBrowse, 0, 2);

    m_groupRaster = new QGroupBox("Exporter en raster (GeoTIFF)", partieBas);
    m_groupRaster->setCheckable(true);
    m_groupRaster->setChecked(true);

    auto *formRaster = new QFormLayout(m_groupRaster);
    m_lineEditRaster = new QLineEdit("Extraction.tif");
    formRaster->addRow("Nom du fichier", m_lineEditRaster);

    m_groupShp = new QGroupBox(partieBas);
    m_groupShp->setVisible(false);

    m_buttonBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
        Qt::Horizontal,
        partieBas);

    layoutBas->addWidget(groupDestination);
    layoutBas->addWidget(m_groupRaster);
    layoutBas->addWidget(m_buttonBox);

    // Assemblage des trois parties principales
    layoutPrincipal->addWidget(groupEntree);
    layoutPrincipal->addWidget(groupEmprise);
    layoutPrincipal->addWidget(partieBas);

    layoutPrincipal->setStretch(0, 1);
    layoutPrincipal->setStretch(1, 2);
    layoutPrincipal->setStretch(2, 2);

    setMenuBar(new QMenuBar(this));
    setStatusBar(new QStatusBar(this));

    connect(rasterButton, &QPushButton::clicked,
            this, &BRExtraction::browseRasterFiles);
    connect(m_toolButtonBrowse, &QToolButton::clicked,
            this, &BRExtraction::browse);
    connect(m_buttonBox, &QDialogButtonBox::accepted,
            this, &BRExtraction::doExport);
    connect(m_buttonBox, &QDialogButtonBox::rejected,
            this, &QWidget::close);
}

void BRExtraction::browseRasterFiles(){
    QString file = QFileDialog::getOpenFileName(this, "Choisir un fichier", QString(), "GeoTIFF (*.GeoTIFF)");
    if (!file.isEmpty()){
        rasterfile = file;
        editRaster->setText(file);
    }
}

void BRExtraction::browse()
{
    const QString dir = QFileDialog::getExistingDirectory(this, "Dossier de sortie",
                                                          m_lineEditDirectory->text());
    if (!dir.isEmpty())
        m_lineEditDirectory->setText(dir);
}

void BRExtraction::doExport()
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
    const QString p = QDir(dir).filePath(m_lineEditRaster->text());
    (BREexportRaster(p) ? ok : ko) << p;

    QString msg;
    if (!ok.isEmpty()) msg += "Exporté :\n" + ok.join('\n') + "\n";
    if (!ko.isEmpty()) msg += "Échec (export non implémenté) :\n" + ko.join('\n');
    QMessageBox::information(this, "Export", msg);
}
