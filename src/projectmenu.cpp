#include "projectmenu.h"

#include <QAction>
#include <QComboBox>
#include <QFile>
#include <QFileDialog>
#include <QKeySequence>
#include <QMainWindow>
#include <QMenu>
#include <QMessageBox>
#include <QPoint>
#include <QSettings>
#include <QShortcut>
#include <QStringList>
#include <QPushButton>
#include <QApplication>
#include <QEvent>

static const QString kOpenFilter = "Données SIG (*.shp *.tif *.tiff *.gml)";
static const QString kSaveFilter = "Données SIG (*.shp *.tif *.tiff *.gml)";

ProjectMenu::ProjectMenu(QMainWindow* window) : QObject(window), m_window(window)
{
    auto* combo = window->findChild<QComboBox*>("comboBox");
    if (combo) {
        connect(combo, QOverload<int>::of(&QComboBox::activated), this, [this, combo](int i) {
            const QString t = combo->itemText(i);
            if      (t == "Nouveau")                  newProject();
            else if (t == "Ouvrir")                   openProject();
            else if (t == "Ouvrir un projet récent")  showRecentMenu(combo);
            else if (t == "Enregistrer")              save();
            else if (t == "Enregistrer sous…")        saveAs();
            else if (t == "Fermer")                   closeProject();
            else return;
            combo->setCurrentIndex(0);                // revient sur « Projet »
        });
    }

    auto shortcut = [this, window](const QKeySequence& k, void (ProjectMenu::*slot)()) {
        auto* s = new QShortcut(k, window);
        connect(s, &QShortcut::activated, this, slot);
    };
    shortcut(QKeySequence::New,    &ProjectMenu::newProject);
    shortcut(QKeySequence::Open,   &ProjectMenu::openProject);
    shortcut(QKeySequence::Save,   &ProjectMenu::save);
    shortcut(QKeySequence::SaveAs, &ProjectMenu::saveAs);

    qApp->installEventFilter(this);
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

void ProjectMenu::showRecentMenu(QWidget* anchor)
{
    const QStringList l = QSettings("TSI26", "MiniSIG").value("recents").toStringList();

    QMenu menu(m_window);
    if (l.isEmpty()) menu.addAction("(aucun projet récent)")->setEnabled(false);
    for (const QString& p : l) menu.addAction(p)->setData(p);

    QAction* a = menu.exec(anchor->mapToGlobal(QPoint(anchor->width(), 0)));
    if (!a || a->data().toString().isEmpty()) return;
    if (!confirmSaveIfNeeded()) return;
    openPath(a->data().toString());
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

bool ProjectMenu::eventFilter(QObject* obj, QEvent* e)
{
    if (e->type() == QEvent::Hide) {
        auto* w = qobject_cast<QWidget*>(obj);
        auto* combo = m_window->findChild<QComboBox*>("comboBox");
        if (w && w->isWindow() && combo) {
            const QString title = w->windowTitle();
            const QString t = combo->currentText();
            if ((t == "Import données" && title == "Importer des données") ||
                (t == "Export données" && title == "Exporter"))
                combo->setCurrentIndex(0);
        }
    }
    return QObject::eventFilter(obj, e);
}
