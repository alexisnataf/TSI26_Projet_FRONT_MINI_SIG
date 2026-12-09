#include "resizegrip.h"

#include <QEvent>
#include <QMouseEvent>
#include <QPainter>

ResizeGrip::ResizeGrip(QWidget* target, const QSize& minSize, Qt::Corner corner)
    : QWidget(target), m_target(target), m_minSize(minSize), m_corner(corner)
{
    setFixedSize(14, 14);
    setCursor(m_corner == Qt::BottomLeftCorner ? Qt::SizeBDiagCursor : Qt::SizeFDiagCursor);
    setToolTip("Glisser pour redimensionner (double-clic : taille automatique)");
    target->installEventFilter(this);   // pour suivre les changements de taille de la cible
    placeAtCorner();
}

void ResizeGrip::placeAtCorner()
{
    const int x = (m_corner == Qt::BottomLeftCorner) ? 0 : m_target->width() - width();
    move(x, m_target->height() - height());
    raise();
}

bool ResizeGrip::eventFilter(QObject* obj, QEvent* event)
{
    if (obj == m_target && event->type() == QEvent::Resize)
        placeAtCorner();
    return QWidget::eventFilter(obj, event);
}

void ResizeGrip::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setPen(palette().color(QPalette::Dark));
    for (int k = 2; k <= 10; k += 4) {                // trois petites diagonales
        if (m_corner == Qt::BottomLeftCorner)
            p.drawLine(width() - k, height() - 2, 2, k);
        else
            p.drawLine(k, height() - 2, width() - 2, k);
    }
}

void ResizeGrip::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) return;
    m_pressGlobalPos = event->globalPos();
    m_startSize = m_target->size();
}

void ResizeGrip::mouseMoveEvent(QMouseEvent* event)
{
    if (!(event->buttons() & Qt::LeftButton)) return;

    const QPoint delta = event->globalPos() - m_pressGlobalPos;
    // Poignée à gauche : on tire vers la gauche pour agrandir, donc le sens horizontal est inversé
    const int dx = (m_corner == Qt::BottomLeftCorner) ? -delta.x() : delta.x();
    QSize size = m_startSize + QSize(dx, delta.y());
    if (m_maxSize) size = size.boundedTo(m_maxSize());   // pas plus grand que la place disponible
    size = size.expandedTo(m_minSize);                   // pas plus petit que le minimum fixé
    size = size.expandedTo(m_target->minimumSizeHint()); // ni plus petit que ce dont le contenu a besoin

    // La cible est gérée par un layout : un simple resize() serait annulé, on impose la taille.
    m_target->setFixedSize(size);
    m_userSize = size;
    m_userSized = true;
    emit targetResized(size);
}

void ResizeGrip::mouseDoubleClickEvent(QMouseEvent*)
{
    resetSize();
}

void ResizeGrip::applyUserSize()
{
    if (m_userSized) m_target->setFixedSize(m_userSize);
}

void ResizeGrip::resetSize()
{
    m_userSized = false;
    m_target->setMinimumSize(0, 0);
    m_target->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);   // le layout reprend la main
    emit targetResized(m_target->size());
}
