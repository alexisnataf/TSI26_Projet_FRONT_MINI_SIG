#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QToolButton>

#include "symbologypanel.h"

SymbologyPanel::SymbologyPanel(LayerPanel *layerPanel, MapWidget *mapWidget, QWidget* parent) : QWidget(parent) {

    setWindowFlags(Qt::Window);
    setWindowTitle("Symbologie des couches");
    resize(525, 325);

    QVBoxLayout *layoutPrincipal = new QVBoxLayout(this);
    layoutPrincipal->setContentsMargins(10, 10, 10, 10);
    layoutPrincipal->setSpacing(8);

    ///////////////// Cadre du groupe de la couche à sélectionner pour le changement de la symbologie ////////////////
    layerChoiceGBox = new QGroupBox ("Couche", this);
    // menu déroulant de la liste des couches
    auto *gridLayerChoice =  new QGridLayout(layerChoiceGBox);

    layerComboBox = new QComboBox(layerChoiceGBox);

    gridLayerChoice->addWidget(layerComboBox, 0, 0);

    ///////////////// Cadre du remplissage des couleurs ////////////////
    colorFillGBox = new QGroupBox("Remplissage", this);
    colorFillGBox->setCheckable(true);
    colorFillGBox->setChecked(false);

    auto *colorFill = new QHBoxLayout(colorFillGBox);

    ////// Palette de couleur limitée (pour le moment) ///////
    paletteColor = {QColor("#C061CB"), QColor("#613583"), QColor("#1C71D8"), QColor("#2EC27E"), QColor("#F8E45C"), QColor("#FF7800"),
                    QColor("#ED333B"), QColor("#986A44"), QColor("#DEDDDA"), QColor("#9A9996"), QColor("#3D3846"), QColor("#000000")};

    colorfillBGrp = new QButtonGroup(this);
    colorfillBGrp->setExclusive(true);

    for (int i=0; i<paletteColor.size(); i++){
        QToolButton *colorButton = new QToolButton(colorFillGBox);
        colorButton->setFixedSize(20, 20);
        colorButton->setCheckable(true);
        colorButton->setStyleSheet(QString("QToolButton { background-color: %1; border: 1px solid gray; }"
        "QToolButton:checked { border: 3px solid black; }").arg(paletteColor[i].name()));


    colorfillBGrp->addButton(colorButton, i);
        colorFill->addWidget(colorButton);
    }
    colorFill->addStretch();

    colorfillBGrp->button(0)->setChecked(true);
    currentFillColor = paletteColor[0];

    ///////////////// Cadre de l'insertion de la valeur du contour ////////////////
    bordersizeGBox = new QGroupBox ("Contour");
    bordersizeGBox->setCheckable(true);
    bordersizeGBox->setChecked(false);

    auto *gridBorderSize = new QGridLayout(bordersizeGBox);

    sizeValue = new QDoubleSpinBox(bordersizeGBox);
    sizeValue->setRange(0.0, 20.0);
    sizeValue->setSingleStep(0.5);
    sizeValue->setValue(1.0);
    sizeValue->setSuffix(" px");

    gridBorderSize->addWidget(sizeValue, 0, 0);

    ///////////////// Bouton OK/Annuler ////////////////
    dialogButtonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, Qt::Horizontal, this);

    ////////// Combinaison des blocs //////////
    layoutPrincipal->addWidget(layerChoiceGBox);
    layoutPrincipal->addWidget(colorFillGBox);
    layoutPrincipal->addWidget(bordersizeGBox);
    layoutPrincipal->addWidget(dialogButtonBox);
    layoutPrincipal->addStretch();


    //////////////// Connexion ////////////////
    connect(colorfillBGrp, &QButtonGroup::idClicked, this, [this](int id) {
        currentFillColor = paletteColor[id];
    });
    connect(dialogButtonBox, &QDialogButtonBox::accepted, this, &SymbologyPanel::applyAndClose);
    connect(dialogButtonBox, &QDialogButtonBox::rejected, this, &QWidget::close);
    connect(layerPanel, &LayerPanel::symbologyChosen, this, &SymbologyPanel::openPanel);
}

void SymbologyPanel::layerChoice(const QStringList &names){
    layerComboBox->clear();
    layerComboBox->addItems(names);
}

void SymbologyPanel::openPanel(const QString &id, const QString &name){
    bool ok = false;
    auto currentLayerId = static_cast<geoback::LayerId>(id.toUInt(&ok));
    if (!ok){
        qDebug() << "[SymbologyPanel] id de couche invalide" << id;
        return;
    }
    layerChoice({name});
    show();
    raise();
    activateWindow();
}

void SymbologyPanel::applyAndClose(){
    emit symbologyApply(layerComboBox->currentIndex(),colorFillGBox->isChecked(), currentFillColor, bordersizeGBox->isChecked(), sizeValue->value()); close();
}

