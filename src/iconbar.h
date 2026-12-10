#ifndef ICONBAR_H
#define ICONBAR_H

#include <QWidget>

class QHBoxLayout;

// Deuxième barre supérieure (US4-114) : raccourcis en icônes.
// Ordre des boutons : voir documentation/Interaction de l'interface.md.
// Les outils sans action dédiée affichent un message "non implémenté".
class IconBar : public QWidget
{
    Q_OBJECT

public:
    explicit IconBar(QWidget *parent = nullptr);

signals:
    void attributeTableRequested();

private:
    void addButton(const QString &iconPath, const QString &name, void (IconBar::*action)() = nullptr);
    void addSeparator();
    void notImplemented(const QString &name);

    QHBoxLayout *m_layout = nullptr;
};

#endif // ICONBAR_H
