#ifndef ICONBAR_H
#define ICONBAR_H

#include <QWidget>

class QHBoxLayout;
class QToolButton;

// Deuxième barre supérieure (US4-114) : raccourcis en icônes.
// Ordre des boutons : voir documentation/Interaction de l'interface.md.
// Les outils sans action dédiée affichent un message "non implémenté".
class IconBar : public QWidget
{
    Q_OBJECT

public:
    explicit IconBar(QWidget *parent = nullptr);

signals:
<<<<<<< HEAD
    void selectionToggled(bool on); 

private:
    QToolButton *addButton(const QString &iconPath, const QString &name, bool placeholder = true);
=======
    void attributeTableRequested();

private:
    void addButton(const QString &iconPath, const QString &name, void (IconBar::*action)() = nullptr);
>>>>>>> b63049b430485fe2fc4eb1bbff08ec2db76d4c8d
    void addSeparator();
    void notImplemented(const QString &name);

    QHBoxLayout *m_layout = nullptr;
};

#endif
