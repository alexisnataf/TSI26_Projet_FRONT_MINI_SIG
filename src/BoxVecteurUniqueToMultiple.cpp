#include "BoxVecteurUniqueToMultiple.h"
#include "geoback/layer_manager.h"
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


bool BVUMexportShapefile(const QString &path)
{
    Q_UNUSED(path);
    return false; // pas encore implemente
}


BVUniqueToMultiple::BVUniqueToMultiple(QWidget *parent)
    : QMainWindow(parent)
{

    setWindowTitle("De morceaux multiples à morceau unique");
    resize(525, 325);

    QWidget *central = new QWidget(this);
    setCentralWidget(central);

    QVBoxLayout *layoutPrincipal = new QVBoxLayout(central);
    layoutPrincipal->setContentsMargins(10, 10, 10, 10);
    layoutPrincipal->setSpacing(8);

    // === Partie haut : Vecteur en entrée ===
    QGroupBox *groupEntree = new QGroupBox("Entrée", central);
    QVBoxLayout *layoutEntree = new QVBoxLayout(groupEntree);

    QLabel *labelVecteur = new QLabel("Vecteur (.shp)", groupEntree);

    QHBoxLayout *VecteurLineEdit = new QHBoxLayout();
    editVecteur = new QLineEdit(groupEntree);
    editVecteur->setReadOnly(true);

    QPushButton *VecteurButton = new QPushButton("...", groupEntree);
    VecteurButton->setMaximumWidth(30);

    VecteurLineEdit->addWidget(editVecteur);
    VecteurLineEdit->addWidget(VecteurButton);

    layoutEntree->addWidget(labelVecteur);
    layoutEntree->addLayout(VecteurLineEdit);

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

    m_groupVecteur = new QGroupBox("Exporter en vecteur (Shapefile)", partieBas);
    m_groupVecteur->setCheckable(true);
    m_groupVecteur->setChecked(true);

    auto *formVecteur = new QFormLayout(m_groupVecteur);
    m_lineEditVecteur = new QLineEdit("Vecteur.shp");
    formVecteur->addRow("Nom du fichier", m_lineEditVecteur);

    m_groupShp = new QGroupBox(partieBas);
    m_groupShp->setVisible(false);

    m_buttonBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
        Qt::Horizontal,
        partieBas);

    layoutBas->addWidget(groupDestination);
    layoutBas->addWidget(m_groupVecteur);
    layoutBas->addWidget(m_buttonBox);

    // Assemblage des trois parties principales
    layoutPrincipal->addWidget(groupEntree);
    layoutPrincipal->addWidget(partieBas);

    layoutPrincipal->setStretch(0, 1);
    layoutPrincipal->setStretch(1, 2);
    layoutPrincipal->setStretch(2, 2);

    setMenuBar(new QMenuBar(this));
    setStatusBar(new QStatusBar(this));

    connect(VecteurButton, &QPushButton::clicked,
            this, &BVUniqueToMultiple::browseVecteurFiles);
    connect(m_toolButtonBrowse, &QToolButton::clicked,
            this, &BVUniqueToMultiple::browse);
    connect(m_buttonBox, &QDialogButtonBox::accepted,
                this, [this]() {
                    const QString inputPath = editVecteur->text();
                    const QString outputDirectory = m_lineEditDirectory->text();
                    const QString outputName = m_lineEditVecteur->text();

                    if (inputPath.isEmpty()) {
                        QMessageBox::warning(this, "De morceaux multiples à morceau unique",
                                            "Choisissez d'abord un fichier vecteur.");
                        return;
                    }
                    if (!QDir(outputDirectory).exists()) {
                        QMessageBox::warning(this, "De morceaux multiples à morceau unique",
                                            "Le dossier de sortie n'existe pas.");
                        return;
                    }
                    if (outputName.isEmpty()) {
                        QMessageBox::warning(this, "De morceaux multiples à morceau unique",
                                            "Saisissez un nom de fichier de sortie.");
                        return;
                    }

                    const QString outputPath = QDir(outputDirectory).filePath(outputName);
                    try {
                        const geoback::LayerId idInput =
                            manager.importLayer(inputPath.toStdString());
                        manager.multiple2unique(idInput, outputPath.toStdString());

                        Q_EMIT layerFileSelected(outputPath, false);
                        
                        QMessageBox::information(this, "De morceaux multiples à morceau unique",
                                                "Le fichier du morceau unique a été créé.");
                    } catch (const geoback::Error& error) {
                        QMessageBox::warning(this, "De morceaux multiples à morceau unique",
                            QString::fromStdString(error.what()));
                    }
                });
    connect(m_buttonBox, &QDialogButtonBox::rejected,
            this, &QWidget::close);
}

void BVUniqueToMultiple::browseVecteurFiles(){
    QString file = QFileDialog::getOpenFileName(this, "Choisir un fichier", QString(), "Shapefile (*.shp)");
    if (!file.isEmpty()){
        Vecteurfile = file;
        editVecteur->setText(file);
    }
}

void BVUniqueToMultiple::browse()
{
    const QString dir = QFileDialog::getExistingDirectory(this, "Dossier de sortie",
                                                          m_lineEditDirectory->text());
    if (!dir.isEmpty())
        m_lineEditDirectory->setText(dir);
}

void BVUniqueToMultiple::doExport()
{
    const QString dir = m_lineEditDirectory->text();
    if (!QDir(dir).exists()) {
        QMessageBox::warning(this, "Export", "Le dossier de sortie n'existe pas.");
        return;
    }
    if (!m_groupShp->isChecked() && !m_groupVecteur->isChecked()) {
        QMessageBox::information(this, "Export", "Coche au moins un format d'export.");
        return;
    }

    QStringList ok, ko;
    const QString p = QDir(dir).filePath(m_lineEditVecteur->text());
    (BVUMexportShapefile(p) ? ok : ko) << p;

    QString msg;
    if (!ok.isEmpty()) msg += "Exporté :\n" + ok.join('\n') + "\n";
    if (!ko.isEmpty()) msg += "Échec (export non implémenté) :\n" + ko.join('\n');
    QMessageBox::information(this, "Export", msg);
}
