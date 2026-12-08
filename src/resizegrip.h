#pragma once
#include <QSize>
#include <QWidget>
#include <functional>

class QEvent;
class QMouseEvent;
class QPaintEvent;

// Petite poignée en bas à droite d'un widget placé dans un layout : on la glisse à la souris
// pour lui imposer une taille (hauteur, largeur, ou les deux). Double-clic = taille automatique.
class ResizeGrip : public QWidget {
    Q_OBJECT
public:
    // 'target' est le widget à redimensionner ; la poignée en devient l'enfant.
    // 'corner' : coin où se place la poignée (BottomRightCorner par défaut ; BottomLeftCorner pour
    // un panneau collé au bord droit, qui s'agrandit alors vers la gauche).
    explicit ResizeGrip(QWidget* target, const QSize& minSize = QSize(160, 110),
                        Qt::Corner corner = Qt::BottomRightCorner);

    // Taille maximale autorisée, pour ne pas écraser le reste de la fenêtre
    void setMaxSizeProvider(std::function<QSize()> provider) { m_maxSize = provider; }

    bool  hasUserSize() const { return m_userSized; }   // l'utilisateur a-t-il choisi une taille ?
    QSize userSize() const { return m_userSize; }
    void  applyUserSize();                              // réapplique la taille choisie
    void  resetSize();                                  // retour à la taille automatique du layout

signals:
    void targetResized(const QSize& newSize);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    bool eventFilter(QObject* obj, QEvent* event) override;   // garde la poignée dans le coin

private:
    void placeAtCorner();

    QWidget* m_target;
    QSize    m_minSize;
    Qt::Corner m_corner;
    std::function<QSize()> m_maxSize;
    QPoint   m_pressGlobalPos;
    QSize    m_startSize;
    QSize    m_userSize;
    bool     m_userSized = false;
};
