#ifndef PROJECTMENU_H
#define PROJECTMENU_H

#pragma once
#include <QObject>
#include <QString>

class QMainWindow;
class QMenu;

// Menu « Projet » de la première barre supérieure :
// Nouveau, Ouvrir, Ouvrir un projet récent, Enregistrer, Enregistrer sous…, Fermer.
class ProjectMenu : public QObject {
    Q_OBJECT
public:
    ProjectMenu(QMainWindow* window, QMenu* menu);
    void setDirty(bool dirty) { m_dirty = dirty; }

signals:
    void saveFile();
    void loadFile();

public slots:
    void newProject();
    void openProject();
    void save();
    void saveAs();
    void closeProject();

private:
    bool confirmSaveIfNeeded();
    bool writeProject(const QString& path);
    void setState(bool open, const QString& path = QString());
    void openPath(const QString& path);
    void addRecent(const QString& path);
    void fillRecentMenu();

    QMainWindow* m_window;
    QMenu*  m_recentMenu = nullptr;
    bool    m_open = false;
    bool    m_dirty = false;
    QString m_path;
};

#endif // PROJECTMENU_H
