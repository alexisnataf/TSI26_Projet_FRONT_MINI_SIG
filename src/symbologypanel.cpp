#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QToolButton>
#include <QColorDialog>
#include <QDebug>

#include "symbologypanel.h"

SymbologyPanel::SymbologyPanel(LayerPanel *layerPanel, MapWidget *mapWidget, QWidget* parent) : QWidget(parent) {

    setWindowFlags(Qt::Window);
    setWindowTitle("Symbologie des couches");
    resize(525, 325);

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
    borderGBox->setChecked(false);

    auto *gridBorder= new QGridLayout(borderGBox);

    borderWidthLabel = new QLabel("1.0px", borderGBox);
    gridBorder->addWidget(borderWidthLabel, 0, 0);

    ///////////////// OK/Cancel buttons ////////////////
    dialogButtonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, Qt::Horizontal, this);
    dialogButtonBox->button(QDialogButtonBox::Ok)->setText("Appliquer");
    dialogButtonBox->button(QDialogButtonBox::Cancel)->setText("Annuler");

    ////////// Adding all widgets in the panel //////////
    layoutPrincipal->addWidget(layerChoiceGBox);
    layoutPrincipal->addWidget(colorFillGBox);
    layoutPrincipal->addWidget(borderGBox);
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

/////////// Opening of the symbology panel //////////////
void SymbologyPanel::openPanel(const QString &id, const QString &name){
    bool ok = false;
    m_currentLayerId = static_cast<geoback::LayerId>(id.toUInt(&ok));
    if (!ok){
        qDebug() << "[SymbologyPanel] id de couche invalide" << id;
        return;
    }
    layerNameLabel->setText(name);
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
