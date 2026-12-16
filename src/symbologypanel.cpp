#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QToolButton>
#include <QColorDialog>
#include <QDebug>
#include <QFileDialog>

#include "symbologypanel.h"
#include "sld.h"


SymbologyPanel::SymbologyPanel(LayerPanel *layerPanel, MapWidget *mapWidget, QWidget* parent)
    : QWidget(parent), m_mapWidget(mapWidget) {

    setWindowFlags(Qt::Window);
    setWindowTitle("Symbologie des couches");
    resize(525, 325);
    setMinimumWidth(380);

    QVBoxLayout *layoutPrincipal = new QVBoxLayout(this);
    layoutPrincipal->setContentsMargins(10, 10, 10, 10);
    layoutPrincipal->setSpacing(8);

    ///////////////// Layout of selected layer ////////////////
    layerChoiceGBox = new QGroupBox ("Couche", this);
    auto *gridLayerChoice =  new QGridLayout(layerChoiceGBox);

    layerNameLabel = new QLabel(layerChoiceGBox);

    gridLayerChoice->addWidget(layerNameLabel, 0, 0);

    ///////////////// Layout of colour filling ////////////////
    colorFillGBox = new QGroupBox("Remplissage", this);

    auto *colorFill = new QHBoxLayout(colorFillGBox);

    ////// Insertion of palette Color from Qt ///////
    fillColorButton = new QToolButton(colorFillGBox);
    fillColorButton->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    fillColorButton->setMinimumHeight(25);
    currentFillColor = QColor("#D6F4FB"); //
    auto updateFillButtonColor = [this]() {
        fillColorButton->setStyleSheet(
            QString("background-color: %1; border: 1px solid gray;").arg(currentFillColor.name()));
    };
    updateFillButtonColor();
    colorFill->addWidget(fillColorButton, 1);
    colorFill->addStretch();

    connect(fillColorButton, &QToolButton::clicked, this, [this, updateFillButtonColor]() {
        const QColor c = QColorDialog::getColor(currentFillColor, this, "Couleur de remplissage");
        if (c.isValid()) {
            currentFillColor = c;
            updateFillButtonColor();
        }
    });

    ///////////////// Layout of layer's stroke ////////////////
    borderGBox = new QGroupBox ("Contour");
    borderGBox->setCheckable(true);
    borderGBox->setChecked(true);    // comme le style par défaut : contour noir 1 px

    auto *gridBorder= new QGridLayout(borderGBox);

    borderWidthLabel = new QLabel("1.0px", borderGBox);
    gridBorder->addWidget(borderWidthLabel, 0, 0);

    ///////////////// Import/Export SLD format /////////////
    importSldButton = new QPushButton("Importer un SLD", this);
    exportSldButton = new QPushButton("Exporter en SLD", this);

    ///////////////// OK/Cancel buttons ////////////////
    dialogButtonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, Qt::Horizontal, this);
    dialogButtonBox->button(QDialogButtonBox::Ok)->setText("Appliquer");
    dialogButtonBox->button(QDialogButtonBox::Cancel)->setText("Annuler");


    auto *bottomRow = new QHBoxLayout();
    bottomRow->addWidget(importSldButton);
    bottomRow->addWidget(exportSldButton);
    bottomRow->addStretch();
    bottomRow->addWidget(dialogButtonBox);

    ////////// Adding all widgets in the panel //////////
    layoutPrincipal->addWidget(layerChoiceGBox);
    layoutPrincipal->addWidget(colorFillGBox);
    layoutPrincipal->addWidget(borderGBox);
    layoutPrincipal->addStretch();
    layoutPrincipal->addLayout(bottomRow);

    //////////////// Connexion ////////////////
    connect(dialogButtonBox, &QDialogButtonBox::accepted, this, &SymbologyPanel::applyAndClose);
    connect(dialogButtonBox, &QDialogButtonBox::rejected, this, &QWidget::close);
    connect(importSldButton, &QPushButton::clicked, this, &SymbologyPanel::importSld);
    connect(exportSldButton, &QPushButton::clicked, this, &SymbologyPanel::exportSld);
    connect(layerPanel, &LayerPanel::symbologyChosen, this, &SymbologyPanel::openPanel);
}

/////////// Opening of the symbology panel //////////////
void SymbologyPanel::openPanel(const QString &id, const QString &name){
    bool ok = false;
    m_currentLayerId = static_cast<geoback::LayerId>(id.toUInt(&ok));
    if (!ok){
        qDebug() << "[SymbologyPanel] id de couche invalide" << id;
        return;
    }
    layerNameLabel->setText(name);

    // Le panneau montre le style actuel de la couche (choisi, collé ou importé d'un SLD) ;
    // sans style choisi : couleur proposée par défaut et contour noir
    LayerStyle s;
    const bool styled = m_mapWidget && m_mapWidget->layerStyle(m_currentLayerId, &s);
    currentFillColor = styled && s.fillEnabled ? s.fill : QColor("#D6F4FB");
    fillColorButton->setStyleSheet(
        QString("background-color: %1; border: 1px solid gray;").arg(currentFillColor.name()));
    borderGBox->setChecked(styled ? s.strokeEnabled : true);
    show();
    raise();
    activateWindow();
}

////////////// Applying of the current style in the selected layer ///////////////
void SymbologyPanel::applyAndClose(){
    LayerStyle s;
    s.fillEnabled   = true;
    s.fill          = currentFillColor;
    s.strokeEnabled = borderGBox->isChecked();
    s.stroke        = Qt::black; // par défaut
    s.strokeWidth   = 1.0;

    emit styleApply(m_currentLayerId, s);
    close();
}

//////////////////////
void SymbologyPanel::importSld()
{
    const QString path = QFileDialog::getOpenFileName(this, "Importer un style", QString(), "SLD (*.sld)");
    if (path.isEmpty()) return;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return;

    bool ok = false;
    const LayerStyle s = sld::fromSld(QString::fromUtf8(f.readAll()), &ok);
    if (!ok) return;

    currentFillColor = s.fill;
    fillColorButton->setStyleSheet(
        QString("background-color: %1; border: 1px solid gray;").arg(s.fill.name()));
    borderGBox->setChecked(s.strokeEnabled);
}

void SymbologyPanel::exportSld()
{
    QString path = QFileDialog::getSaveFileName(this, "Exporter le style", QString(), "SLD (*.sld)");
    if (path.isEmpty()) return;
    if (!path.endsWith(".sld", Qt::CaseInsensitive))
        path += ".sld";

    LayerStyle s;
    s.fillEnabled   = true;
    s.fill          = currentFillColor;
    s.strokeEnabled = borderGBox->isChecked();
    s.stroke        = Qt::black;
    s.strokeWidth   = 1.0;

    QFile f(path);
    if (f.open(QIODevice::WriteOnly | QIODevice::Text))
        f.write(sld::toSld(s, layerNameLabel->text()).toUtf8());
}
