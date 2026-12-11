#include "iconbar.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QMessageBox>
#include <QToolButton>

IconBar::IconBar(QWidget *parent)
    : QWidget(parent)
{
    m_layout = new QHBoxLayout(this);
    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->setSpacing(2);

    // Projet
    addButton(QStringLiteral(":/img/save.svg"), tr("Enregistrer le projet"));
    addButton(QStringLiteral(":/img/add_layer.svg"), tr("Importer une couche"));
    addSeparator();

<<<<<<< HEAD
    // Sélection / interrogation
    auto *selectButton = addButton(QStringLiteral(":/img/select.svg"), tr("Sélection"),
                                   /*placeholder=*/false);
    selectButton->setCheckable(true);
    connect(selectButton, &QToolButton::toggled, this, &IconBar::selectionToggled);
=======
    // Navigation (mode par défaut) / sélection / interrogation
    addButton(QStringLiteral(":/img/hand.svg"), tr("Navigation"));
    addButton(QStringLiteral(":/img/select.svg"), tr("Sélection"));
>>>>>>> b63049b430485fe2fc4eb1bbff08ec2db76d4c8d
    addButton(QStringLiteral(":/img/invert_select.svg"), tr("Inverser la sélection"));
    addButton(QStringLiteral(":/img/ask_layer.svg"), tr("Interroger une entité"));

    // Outils et tables
    addButton(QStringLiteral(":/img/toolbox.svg"), tr("Toolbox"));
    addButton(QStringLiteral(":/img/attributs_table.svg"), tr("Table d'attributs"),
              &IconBar::attributeTableRequested);
    addButton(QStringLiteral(":/img/attributs_table_selected.svg"),
              tr("Table d'attributs des entités sélectionnées"));
    addSeparator();

    // Historique
    addButton(QStringLiteral(":/img/return.svg"), tr("Retour en arrière"));
    addButton(QStringLiteral(":/img/restore.svg"), tr("Retour en avant"));
    addButton(QStringLiteral(":/img/refresh.svg"), tr("Actualiser"));

    m_layout->addStretch(1);
}

<<<<<<< HEAD
QToolButton *IconBar::addButton(const QString &iconPath, const QString &name, bool placeholder)
=======
void IconBar::addButton(const QString &iconPath, const QString &name, void (IconBar::*action)())
>>>>>>> b63049b430485fe2fc4eb1bbff08ec2db76d4c8d
{
    auto *button = new QToolButton(this);
    button->setIcon(QIcon(iconPath));
    button->setIconSize(QSize(50, 50));
    button->setAutoRaise(true);
    button->setToolTip(name);
<<<<<<< HEAD
    if (placeholder)
        connect(button, &QToolButton::clicked, this, [this, name] { notImplemented(name); });
=======
    if (action) {
        connect(button, &QToolButton::clicked, this, action);
    } else {
        connect(button, &QToolButton::clicked, this, [this, name] { notImplemented(name); });
    }
>>>>>>> b63049b430485fe2fc4eb1bbff08ec2db76d4c8d
    m_layout->addWidget(button);
    return button;
}

void IconBar::addSeparator()
{
    auto *line = new QFrame(this);
    line->setFrameShape(QFrame::VLine);
    line->setFrameShadow(QFrame::Sunken);
    m_layout->addWidget(line);
}

void IconBar::notImplemented(const QString &name)
{
    QMessageBox::information(this, name, tr("Non implémenté pour le moment."));
}
