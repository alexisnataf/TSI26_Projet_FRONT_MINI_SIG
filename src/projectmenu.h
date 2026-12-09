#ifndef PROJECTMENU_H
#define PROJECTMENU_H

#pragma once
#include <QObject>
#include <QString>
#include <QEvent>

class QMainWindow;

class ProjectMenu : public QObject {
    Q_OBJECT
public:
    explicit ProjectMenu(QMainWindow* window);
    void setDirty(bool dirty) { m_dirty = dirty; }

private slots:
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
    void showRecentMenu(QWidget* anchor);
    bool eventFilter(QObject* obj, QEvent* e) override;

    QMainWindow* m_window;
    bool    m_open = false;
    bool    m_dirty = false;
    QString m_path;
};

#endif // PROJECTMENU_H
