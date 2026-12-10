#ifndef ICONBAR_H
#define ICONBAR_H

#include <QWidget>

class QHBoxLayout;
class QToolButton;

// Deuxième barre supérieure (US4-114) : raccourcis en icônes.
// Ordre des boutons : voir documentation/Interaction de l'interface.md.
// Pour l'instant, chaque bouton affiche seulement un message "non implémenté".
class IconBar : public QWidget
{
    Q_OBJECT

public:
    explicit IconBar(QWidget *parent = nullptr);

signals:
    void selectionToggled(bool on); 

private:
    QToolButton *addButton(const QString &iconPath, const QString &name, bool placeholder = true);
    void addSeparator();
    void notImplemented(const QString &name);

    QHBoxLayout *m_layout = nullptr;
};

#endif
