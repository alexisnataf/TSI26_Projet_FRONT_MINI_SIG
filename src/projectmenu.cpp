#include "projectmenu.h"

#include <QAction>
#include <QFile>
#include <QFileDialog>
#include <QKeySequence>
#include <QMainWindow>
#include <QMenu>
#include <QMessageBox>
#include <QPoint>
#include <QSettings>
#include <QStringList>
#include <QPushButton>

static const QString kOpenFilter = "Données SIG (*.shp *.tif *.tiff *.gml)";
static const QString kSaveFilter = "Données SIG (*.shp *.tif *.tiff *.gml)";

ProjectMenu::ProjectMenu(QMainWindow* window, QMenu* menu)
    : QObject(window), m_window(window)
{
    // Les raccourcis portés par les actions sont actifs dans toute la fenêtre
    QAction* a = menu->addAction("Nouveau", this, &ProjectMenu::newProject);
    a->setShortcut(QKeySequence::New);                          // Ctrl+N
    a = menu->addAction("Ouvrir…", this, &ProjectMenu::openProject);
    a->setShortcut(QKeySequence::Open);                         // Ctrl+O

    // Sous-menu latéral, rempli à chaque ouverture avec les derniers projets
    m_recentMenu = menu->addMenu("Ouvrir un projet récent");
    connect(m_recentMenu, &QMenu::aboutToShow, this, &ProjectMenu::fillRecentMenu);

    menu->addSeparator();
    a = menu->addAction("Enregistrer", this, &ProjectMenu::save);
    a->setShortcut(QKeySequence::Save);                         // Ctrl+S
    a = menu->addAction("Enregistrer sous…", this, &ProjectMenu::saveAs);
    a->setShortcut(QKeySequence("Ctrl+Shift+S"));
    menu->addSeparator();
    menu->addAction("Fermer", this, &ProjectMenu::closeProject);
}

void ProjectMenu::setState(bool open, const QString& path)
{
    m_open = open;
    m_path = path;
    m_dirty = false;
}

bool ProjectMenu::confirmSaveIfNeeded()
{
    if (!m_open) return true;

    QMessageBox box(QMessageBox::Question, "Projet en cours",
                    "Voulez-vous enregistrer le projet en cours ?",
                    QMessageBox::NoButton, m_window);
    QPushButton* bSave   = box.addButton("Enregistrer", QMessageBox::AcceptRole);
    box.addButton("Ne pas enregistrer", QMessageBox::DestructiveRole);
    QPushButton* bCancel = box.addButton("Annuler", QMessageBox::RejectRole);
    box.exec();

    QAbstractButton* clicked = box.clickedButton();
    if (clicked == bCancel || clicked == nullptr) return false;
    if (clicked == bSave) {
        save();
        if (m_path.isEmpty()) return false;   // enregistrement annulé
    }
    return true;
}

bool ProjectMenu::writeProject(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) {
        QMessageBox::warning(m_window, "Erreur", "Impossible d'écrire : " + path);
        return false;
    }
    f.write("{}\n");
    return true;
}

void ProjectMenu::openPath(const QString& path)
{
    setState(true, path);
    addRecent(path);
}

void ProjectMenu::addRecent(const QString& path)
{
    QSettings s("TSI26", "MiniSIG");
    QStringList l = s.value("recents").toStringList();
    l.removeAll(path);
    l.prepend(path);
    while (l.size() > 5) l.removeLast();
    s.setValue("recents", l);
}

void ProjectMenu::fillRecentMenu()
{
    m_recentMenu->clear();
    const QStringList l = QSettings("TSI26", "MiniSIG").value("recents").toStringList();
    if (l.isEmpty()) {
        m_recentMenu->addAction("(aucun projet récent)")->setEnabled(false);
        return;
    }
    for (const QString& p : l) {
        m_recentMenu->addAction(p, this, [this, p] {
            if (!confirmSaveIfNeeded()) return;
            openPath(p);
        });
    }
}

void ProjectMenu::newProject()
{
    if (!confirmSaveIfNeeded()) return;
    setState(true);   // page vierge, sans chemin
}

void ProjectMenu::openProject()
{
    if (!confirmSaveIfNeeded()) return;
    QString path = QFileDialog::getOpenFileName(m_window, "Ouvrir un projet", QString(), kOpenFilter);
    if (!path.isEmpty()) openPath(path);
}

void ProjectMenu::save()
{
    if (!m_open) {
        QMessageBox::information(m_window, "Aucun projet",
                                 "Aucun projet n'est ouvert. Créez ou ouvrez un projet d'abord.");
        return;
    }
    if (m_path.isEmpty()) { saveAs(); return; }
    if (writeProject(m_path)) m_dirty = false;
}

void ProjectMenu::saveAs()
{
    if (!m_open) {
        QMessageBox::information(m_window, "Aucun projet",
                                 "Aucun projet n'est ouvert. Créez ou ouvrez un projet d'abord.");
        return;
    }
    QString path = QFileDialog::getSaveFileName(m_window, "Enregistrer sous", QString(), kSaveFilter);
    if (path.isEmpty()) return;
    if (writeProject(path)) {
        setState(true, path);
        addRecent(path);
    }
}

void ProjectMenu::closeProject()
{
    if (!m_open) return;
    if ((m_dirty || m_path.isEmpty()) && !confirmSaveIfNeeded()) return;
    setState(false);   // retour à la page d'accueil
}
