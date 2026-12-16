#ifndef SELECTIONMENU_H
#define SELECTIONMENU_H

// Menu du clic droit sur la carte après une sélection : une seule entrée, « Exporter la sélection… ».
//   - la sélection devient toujours une nouvelle couche du projet (affichée sur la carte) ;
//   - on peut en plus en enregistrer une copie (shapefile) où on veut.
// Dossier proposé pour les fichiers : variable d'environnement MINI_SIG_EXPORT_DIR si elle existe
// (utile sous Docker : dossier monté depuis l'ordinateur), sinon Documents/MiniSIG_selections.
// Tout est ici (header seul) : MapWidget n'a qu'un appel à faire, SelectionMenu::show(...).

#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QMenu>
#include <QMessageBox>
#include <QObject>
#include <QPushButton>
#include <QStandardPaths>
#include <QStringList>
#include <QWidget>

#include <algorithm>
#include <cstdint>
#include <map>
#include <vector>

#include "geoback/layer_manager.h"
#include "selectionexport.h"

namespace SelectionMenu {

using Selection = std::map<geoback::LayerId, std::vector<int>>;   // couche -> lignes sélectionnées

namespace detail {

// Si la sélection touche plusieurs couches, demande laquelle utiliser. false = annulé.
inline bool chooseLayer(QWidget* parent, geoback::LayerManager* backend,
                        const Selection& selected, geoback::LayerId& id)
{
    id = selected.begin()->first;
    if (selected.size() == 1) return true;

    QStringList names;
    std::vector<geoback::LayerId> ids;
    for (const auto& kv : selected) {
        ids.push_back(kv.first);
        names << QString::fromStdString(backend->getLayerInfo(kv.first).name);
    }
    bool ok = false;
    const QString chosen = QInputDialog::getItem(parent, QObject::tr("Sélection"),
                                                 QObject::tr("Couche concernée :"), names, 0, false, &ok);
    if (!ok) return false;
    id = ids[static_cast<size_t>(names.indexOf(chosen))];
    return true;
}

inline std::vector<std::uint32_t> rowsOf(const Selection& selected, geoback::LayerId id)
{
    std::vector<std::uint32_t> rows;
    for (int r : selected.at(id)) rows.push_back(static_cast<std::uint32_t>(r));
    return rows;
}

// Dossier où sont rangés les fichiers des nouvelles couches et proposé pour les copies
inline QString exportDir()
{
    const QByteArray env = qgetenv("MINI_SIG_EXPORT_DIR"); // attention à bien avoir fait                 -mkdir -p ~/MiniSIG
    QString dir = env.isEmpty()
        ? QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/MiniSIG_selections"
        : QString::fromLocal8Bit(env);
    if (!QDir().mkpath(dir)) dir = QDir::tempPath();
    return dir;
}

// Nom de fichier libre (jamais d'écrasement d'une couche déjà ouverte) : nom_selection.shp, nom_selection_2.shp...
inline QString freeShapefilePath(const QString& dir, const QString& baseName)
{
    QString path = QDir(dir).filePath(baseName + ".shp");
    for (int n = 2; QFileInfo::exists(path); ++n)
        path = QDir(dir).filePath(QString("%1_%2.shp").arg(baseName).arg(n));
    return path;
}

// Copie de la sélection dans un shapefile choisi par l'utilisateur.
inline void saveCopy(QWidget* parent, const geoback::LayerInfo& info,
                     const std::vector<std::uint32_t>& rows, const QString& dir)
{
    QString path = QFileDialog::getSaveFileName(parent, QObject::tr("Enregistrer une copie de la sélection"),
                       QDir(dir).filePath(QString::fromStdString(info.name) + "_selection_copie.shp"),
                       QObject::tr("Shapefile (*.shp)"));
    if (path.isEmpty()) return;
    if (QFileInfo(path).suffix().toLower() != "shp") path += ".shp";

    QString err;
    if (SelectionExport::toShapefile(info.source, rows, path, &err))
        QMessageBox::information(parent, QObject::tr("Export de la sélection"),
                                 QObject::tr("Copie enregistrée dans :\n%1").arg(path));
    else
        QMessageBox::warning(parent, QObject::tr("Export de la sélection"),
                             QObject::tr("Échec de l'enregistrement : %1").arg(err));
}

// « Exporter la sélection » : nouvelle couche dans le projet + copie facultative sur le disque.
inline void exportSelection(QWidget* parent, geoback::LayerManager* backend, const Selection& selected)
{
    geoback::LayerId id = geoback::InvalidLayerId;
    if (!chooseLayer(parent, backend, selected, id)) return;

    geoback::LayerInfo info;
    try { info = backend->getLayerInfo(id); }
    catch (const std::exception& e) { QMessageBox::warning(parent, QObject::tr("Export"), QString::fromUtf8(e.what())); return; }

    const auto rows = rowsOf(selected, id);
    const QString dir = exportDir();
    const QString path = freeShapefilePath(dir, QString::fromStdString(info.name) + "_selection");

    QMessageBox box(QMessageBox::Question, QObject::tr("Exporter la sélection"),
                    QObject::tr("%1 élément(s) de la couche « %2 » vont devenir une nouvelle couche.")
                        .arg(rows.size()).arg(QString::fromStdString(info.name)),
                    QMessageBox::NoButton, parent);
    QPushButton* bAdd  = box.addButton(QObject::tr("Ajouter à la carte"), QMessageBox::AcceptRole);
    QPushButton* bSave = box.addButton(QObject::tr("Ajouter et enregistrer une copie…"), QMessageBox::AcceptRole);
    box.addButton(QMessageBox::Cancel);
    box.setDefaultButton(bAdd);
    box.exec();
    if (box.clickedButton() != bAdd && box.clickedButton() != bSave) return;

    // 1) nouvelle couche : fichier rangé dans le dossier d'export, puis import (le backend émet « Added »)
    QString err;
    if (!SelectionExport::toShapefile(info.source, rows, path, &err)) {
        QMessageBox::warning(parent, QObject::tr("Export de la sélection"), QObject::tr("Échec de la création : %1").arg(err));
        return;
    }
    try {
        backend->importLayer(geoback::SourceDescriptor::file(path.toStdString()));
    } catch (const std::exception& e) {
        QMessageBox::warning(parent, QObject::tr("Export de la sélection"),
                             QObject::tr("Fichier créé (%1) mais import impossible : %2").arg(path, QString::fromUtf8(e.what())));
        return;
    }

    // 2) copie facultative
    if (box.clickedButton() == bSave) saveCopy(parent, info, rows, dir);
}

}  // namespace detail

// Affiche le menu à la position globalPos (entrée grisée s'il n'y a pas de sélection).
inline void show(QWidget* parent, geoback::LayerManager* backend,
                 const Selection& selected, const QPoint& globalPos)
{
    QMenu menu(parent);
    QAction* act = menu.addAction(QObject::tr("Exporter la sélection…"));
    act->setEnabled(!selected.empty() && backend);

    if (menu.exec(globalPos) == act)   // traité après la fermeture du menu
        detail::exportSelection(parent, backend, selected);
}

}  

#endif 