#include "uitweaks.h"

#include <QAbstractItemModel>
#include <QBoxLayout>
#include <QComboBox>
#include <QFrame>
#include <QGroupBox>
#include <QLabel>
#include <QListWidget>
#include <QMainWindow>
#include <QPushButton>
#include <QToolButton>

#include "layerpanel.h"
#include "mapwidget.h"

namespace {

// Mise en page (QBoxLayout) qui contient directement w, en cherchant dans les sous-mises en page
QBoxLayout* boxLayoutContaining(QLayout* layout, QWidget* w)
{
    if (!layout) return nullptr;
    if (layout->indexOf(w) >= 0) return qobject_cast<QBoxLayout*>(layout);
    for (int i = 0; i < layout->count(); ++i)
        if (QBoxLayout* found = boxLayoutContaining(layout->itemAt(i)->layout(), w))
            return found;
    return nullptr;
}

// La carte est un widget OpenGL : il dessine par-dessus sa propre bordure. On la place donc
// dans un cadre (QFrame#mapFrame) que les thèmes QSS peuvent styler (contour, coins…).
// Sans thème, le cadre est invisible et ne change rien.
void wrapMapInFrame(QMainWindow* window)
{
    auto* map = window->findChild<MapWidget*>(QStringLiteral("mapwidget"));
    if (!map || !map->parentWidget()) return;
    QBoxLayout* parentLayout = boxLayoutContaining(map->parentWidget()->layout(), map);
    if (!parentLayout) return;
    const int index = parentLayout->indexOf(map);
    if (index < 0) return;

    auto* frame = new QFrame;
    frame->setObjectName(QStringLiteral("mapFrame"));
    frame->setSizePolicy(map->sizePolicy());
    auto* inner = new QVBoxLayout(frame);
    inner->setContentsMargins(0, 0, 0, 0);    // l'épaisseur du contour vient du QSS (padding)

    const int stretch = parentLayout->stretch(index);
    parentLayout->removeWidget(map);
    inner->addWidget(map);                     // la carte est re-parentée dans le cadre
    parentLayout->insertWidget(index, frame, stretch);
}

// Panneau des couches vide : un message explique comment ajouter une couche
void addEmptyLayerHint(QMainWindow* window)
{
    auto* panel = window->findChild<LayerPanel*>();
    if (!panel) return;
    auto* list = panel->findChild<QListWidget*>();
    if (!list) return;

    auto* hint = new QLabel(QStringLiteral(
        "Aucune couche.\n\nImportez-en une avec l'icône « Importer une couche » "
        "ou le menu Couche > Importer une couche."), list->viewport());
    hint->setObjectName(QStringLiteral("emptyLayerHint"));
    hint->setAlignment(Qt::AlignCenter);
    hint->setWordWrap(true);
    hint->setAttribute(Qt::WA_TransparentForMouseEvents);   // le glisser-déposer reste possible

    auto* layout = new QVBoxLayout(list->viewport());
    layout->setContentsMargins(12, 12, 12, 12);
    layout->addWidget(hint);

    // Le fond de carte (ligne non déplaçable, cf. LayerPanel::addBaseLayer) ne compte pas
    auto update = [list, hint] {
        bool empty = true;
        for (int i = 0; i < list->count(); ++i)
            if (list->item(i)->flags() & Qt::ItemIsDragEnabled) empty = false;
        hint->setVisible(empty);
    };
    QObject::connect(list->model(), &QAbstractItemModel::rowsInserted, hint, update);
    QObject::connect(list->model(), &QAbstractItemModel::rowsRemoved, hint, update);
    QObject::connect(list->model(), &QAbstractItemModel::modelReset, hint, update);
    update();
}

// Textes et bulles d'aide. On ne touche PAS aux bulles des icônes de la barre (IconBar) :
// MainWindow s'en sert pour retrouver les boutons.
void improveTexts(QMainWindow* window)
{
    // Même nom que dans le menu « Panneaux »
    if (auto* toolBox = window->findChild<QGroupBox*>(QStringLiteral("groupBox_2")))
        toolBox->setTitle(QStringLiteral("Boîte à outils"));

    if (auto* b = window->findChild<QPushButton*>(QStringLiteral("pushButton_2")))
        b->setToolTip(QStringLiteral("Vue 2D : carte vue de dessus"));
    if (auto* b = window->findChild<QPushButton*>(QStringLiteral("pushButton")))
        b->setToolTip(QStringLiteral("Vue 3D : carte inclinable (voir « Inclinaison » en bas)"));

    if (auto* c = window->findChild<QComboBox*>(QStringLiteral("comboBox_4")))
        c->setToolTip(QStringLiteral("Outils raster : pente, hillshade, calculatrice…\n"
                                     "Aussi dans le menu Raster."));
    if (auto* c = window->findChild<QComboBox*>(QStringLiteral("comboBox_5")))
        c->setToolTip(QStringLiteral("Outils vecteur : intersection, zone tampon, sélection…\n"
                                     "Aussi dans le menu Vecteur."));

    if (auto* panel = window->findChild<LayerPanel*>()) {
        for (QPushButton* b : panel->findChildren<QPushButton*>())
            if (b->toolTip().isEmpty() && b->text().startsWith(QStringLiteral("Tout cocher")))
                b->setToolTip(QStringLiteral("Afficher ou masquer toutes les couches"));
        if (auto* list = panel->findChild<QListWidget*>())
            list->setToolTip(QStringLiteral(
                "Cocher : afficher la couche · Glisser : changer l'ordre d'affichage\n"
                "Clic droit : symbologie, zoom, table attributaire, export…"));
    }

    // Les petits boutons réduire / fermer des panneaux : curseur « main » au survol
    for (QToolButton* b : window->findChildren<QToolButton*>())
        if (b->text() == QStringLiteral("–") || b->text() == QStringLiteral("×"))
            b->setCursor(Qt::PointingHandCursor);
}

}  // namespace

namespace uitweaks {

void apply(QMainWindow* window)
{
    if (!window) return;
    wrapMapInFrame(window);
    addEmptyLayerHint(window);
    improveTexts(window);
}

}  // namespace uitweaks
