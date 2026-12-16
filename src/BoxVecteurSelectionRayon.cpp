#include "BoxVecteurSelectionRayon.h"

#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>

BVSelectionRayon::BVSelectionRayon(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Sélection dans un rayon"));

    auto* layout = new QFormLayout(this);
    auto* hint = new QLabel(tr("Cliquez sur une entité de référence sur la carte en mode déplacement."), this);
    hint->setWordWrap(true);
    layout->addRow(hint);

    auto* radius = new QDoubleSpinBox(this);
    radius->setRange(0.0, 10000000.0);
    radius->setValue(100.0);
    radius->setSuffix(tr(" m"));
    layout->addRow(tr("Rayon"), radius);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Apply | QDialogButtonBox::Close, this);
    layout->addRow(buttons);
    connect(buttons->button(QDialogButtonBox::Apply), &QPushButton::clicked, this, [this, radius] {
        emit selectionRequested(radius->value());
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::close);
}
