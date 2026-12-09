#include "selectLocalisation.h"
 
#include <QApplication>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPolygonF>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>
 
#include <algorithm>
#include <cmath>
#include <exception>
 
// ===========================================================================
//  Géométrie : tests d'intersection avec un rectangle (coordonnées locales)
// ===========================================================================
namespace {
 
struct Box {
    double x0, y0, x1, y1;
};
 
bool inBox(double x, double y, const Box &b)
{
    return x >= b.x0 && x <= b.x1 && y >= b.y0 && y <= b.y1;
}
 
// Segment AB coupe le rectangle (Liang-Barsky)
bool segmentHitsBox(double ax, double ay, double bx, double by, const Box &b)
{
    double t0 = 0.0, t1 = 1.0;
    const double dx = bx - ax, dy = by - ay;
 
    auto clip = [&](double p, double q) {
        if (p == 0.0)
            return q >= 0.0;
        const double t = q / p;
        if (p < 0.0) {
            if (t > t1) return false;
            if (t > t0) t0 = t;
        } else {
            if (t < t0) return false;
            if (t < t1) t1 = t;
        }
        return true;
    };
 
    return clip(-dx, ax - b.x0) && clip(dx, b.x1 - ax)
        && clip(-dy, ay - b.y0) && clip(dy, b.y1 - ay);
}
 
bool inTriangle(double px, double py,
                double ax, double ay, double bx, double by, double cx, double cy)
{
    auto sign = [](double x1, double y1, double x2, double y2, double x3, double y3) {
        return (x1 - x3) * (y2 - y3) - (x2 - x3) * (y1 - y3);
    };
    const double d1 = sign(px, py, ax, ay, bx, by);
    const double d2 = sign(px, py, bx, by, cx, cy);
    const double d3 = sign(px, py, cx, cy, ax, ay);
    const bool neg = (d1 < 0) || (d2 < 0) || (d3 < 0);
    const bool pos = (d1 > 0) || (d2 > 0) || (d3 > 0);
    return !(neg && pos);
}
 
// Triangle ABC recouvre le rectangle
bool triangleHitsBox(double ax, double ay, double bx, double by, double cx, double cy,
                     const Box &b)
{
    if (inBox(ax, ay, b) || inBox(bx, by, b) || inBox(cx, cy, b))
        return true;
    if (segmentHitsBox(ax, ay, bx, by, b) || segmentHitsBox(bx, by, cx, cy, b)
        || segmentHitsBox(cx, cy, ax, ay, b))
        return true;
    // rectangle entièrement à l'intérieur du triangle
    return inTriangle(b.x0, b.y0, ax, ay, bx, by, cx, cy);
}
 
const QColor kFillNormal(120, 160, 200, 140);
const QColor kLineNormal(70, 110, 160);
const QColor kFillSelected(255, 170, 0, 210);
const QColor kLineSelected(230, 110, 0);
 
} // namespace
 
// ===========================================================================
//  SelectionPreview
// ===========================================================================
SelectionPreview::SelectionPreview(QWidget *parent)
    : QWidget(parent)
{
    setMinimumSize(320, 240);
    setCursor(Qt::CrossCursor);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}
 
void SelectionPreview::setData(const geoback::VectorData *data)
{
    m_data = data;
    m_selected = nullptr;
    m_empriseVisible = false;
    m_cacheDirty = true;
    updateTransform();
    update();
}
 
void SelectionPreview::setSelection(const std::vector<char> *selected)
{
    m_selected = selected;
    m_cacheDirty = true;
    update();
}
 
void SelectionPreview::setEmprise(const QRectF &realRect, bool visible)
{
    m_emprise = realRect;
    m_empriseVisible = visible;
    update();
}
 
void SelectionPreview::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    updateTransform();
    m_cacheDirty = true;
}
 
void SelectionPreview::updateTransform()
{
    if (!m_data) {
        m_scale = 1.0;
        return;
    }
    const double margin = 12.0;
    const double w = std::max(1.0, width() - 2 * margin);
    const double h = std::max(1.0, height() - 2 * margin);
    const double hw = std::max(1e-9, double(m_data->halfWidth));
    const double hh = std::max(1e-9, double(m_data->halfHeight));
    m_scale = std::min(w / (2 * hw), h / (2 * hh));
}
 
QPointF SelectionPreview::localToScreen(double lx, double ly) const
{
    return QPointF(width() / 2.0 + lx * m_scale, height() / 2.0 - ly * m_scale);
}
 
QPointF SelectionPreview::realToScreen(double x, double y) const
{
    return localToScreen(x - m_data->origin[0], y - m_data->origin[1]);
}
 
QPointF SelectionPreview::screenToReal(const QPointF &p) const
{
    return QPointF((p.x() - width() / 2.0) / m_scale + m_data->origin[0],
                   -(p.y() - height() / 2.0) / m_scale + m_data->origin[1]);
}
 
bool SelectionPreview::isSelected(std::uint32_t featureId) const
{
    return m_selected && featureId < m_selected->size() && (*m_selected)[featureId];
}
 
// Dessine la couche (éléments normaux puis éléments en surbrillance) dans un cache
void SelectionPreview::renderCache()
{
    m_cache = QPixmap(size());
    m_cache.fill(QColor(250, 250, 250));
    m_cacheDirty = false;
    if (!m_data)
        return;
 
    QPainter p(&m_cache);
    const auto &poly = m_data->polygons;
    const auto &lines = m_data->lines;
    const auto &pts = m_data->points;
 
    auto vx = [](const geoback::Mesh &m, std::uint32_t i) { return double(m.vertices[3 * i]); };
    auto vy = [](const geoback::Mesh &m, std::uint32_t i) { return double(m.vertices[3 * i + 1]); };
 
    // Deux passes : la surbrillance est dessinée par-dessus le reste
    for (int pass = 0; pass < 2; ++pass) {
        const bool highlight = (pass == 1);
        const QColor fill = highlight ? kFillSelected : kFillNormal;
        const QColor line = highlight ? kLineSelected : kLineNormal;
 
        // Polygones (triangles) ; le contour de même couleur masque les coutures
        p.setBrush(fill);
        p.setPen(QPen(fill, 1));
        for (std::size_t k = 0; k + 2 < poly.indices.size(); k += 3) {
            const std::uint32_t a = poly.indices[k], b = poly.indices[k + 1], c = poly.indices[k + 2];
            if (isSelected(poly.featureIds[a]) != highlight)
                continue;
            QPolygonF tri;
            tri << localToScreen(vx(poly, a), vy(poly, a))
                << localToScreen(vx(poly, b), vy(poly, b))
                << localToScreen(vx(poly, c), vy(poly, c));
            p.drawPolygon(tri);
        }
 
        // Lignes
        p.setPen(QPen(line, highlight ? 2.5 : 1.2));
        for (std::size_t k = 0; k + 1 < lines.indices.size(); k += 2) {
            const std::uint32_t a = lines.indices[k], b = lines.indices[k + 1];
            if (isSelected(lines.featureIds[a]) != highlight)
                continue;
            p.drawLine(localToScreen(vx(lines, a), vy(lines, a)),
                       localToScreen(vx(lines, b), vy(lines, b)));
        }
 
        // Points
        p.setPen(QPen(line, 1));
        p.setBrush(highlight ? kFillSelected : kLineNormal);
        const double r = highlight ? 5.0 : 3.0;
        for (std::uint32_t idx : pts.indices) {
            if (isSelected(pts.featureIds[idx]) != highlight)
                continue;
            p.drawEllipse(localToScreen(vx(pts, idx), vy(pts, idx)), r, r);
        }
    }
}
 
void SelectionPreview::paintEvent(QPaintEvent *)
{
    if (m_cacheDirty || m_cache.size() != size())
        renderCache();
 
    QPainter p(this);
    p.drawPixmap(0, 0, m_cache);
    p.setRenderHint(QPainter::Antialiasing, false);
 
    if (!m_data) {
        p.setPen(Qt::gray);
        p.drawText(rect(), Qt::AlignCenter, "Choisissez une couche vecteur");
        return;
    }
 
    QRectF screenRect;
    if (m_dragging) {
        screenRect = QRectF(m_dragStart, m_dragCurrent).normalized();
    } else if (m_empriseVisible) {
        const QPointF a = realToScreen(m_emprise.left(), m_emprise.top());
        const QPointF b = realToScreen(m_emprise.right(), m_emprise.bottom());
        screenRect = QRectF(a, b).normalized();
    } else {
        return;
    }
 
    QPen pen(QColor(220, 30, 30), 2, Qt::DashLine);
    p.setPen(pen);
    p.setBrush(QColor(220, 30, 30, 30));
    p.drawRect(screenRect);
}
 
void SelectionPreview::mousePressEvent(QMouseEvent *event)
{
    if (!m_data || event->button() != Qt::LeftButton)
        return;
    m_dragging = true;
    m_dragStart = m_dragCurrent = event->pos();
}
 
void SelectionPreview::mouseMoveEvent(QMouseEvent *event)
{
    if (!m_dragging)
        return;
    m_dragCurrent = event->pos();
    update();
}
 
void SelectionPreview::mouseReleaseEvent(QMouseEvent *event)
{
    if (!m_dragging || event->button() != Qt::LeftButton)
        return;
    m_dragging = false;
    m_dragCurrent = event->pos();
 
    const QRectF s = QRectF(m_dragStart, m_dragCurrent).normalized();
    if (s.width() < 3 || s.height() < 3) { // simple clic : on ignore
        update();
        return;
    }
    // coin haut-gauche écran = (xmin, ymax) ; coin bas-droite = (xmax, ymin)
    const QPointF tl = screenToReal(s.topLeft());
    const QPointF br = screenToReal(s.bottomRight());
    emit empriseDrawn(QRectF(QPointF(tl.x(), br.y()), QPointF(br.x(), tl.y())).normalized());
}
 
// ===========================================================================
//  SelectLocalisationWindow
// ===========================================================================
SelectLocalisationWindow::SelectLocalisationWindow(QWidget *parent)
    : QWidget(parent)
{
    setWindowFlags(Qt::Window);
    setWindowTitle("Sélection par localisation");
    resize(640, 720);
 
    auto *layoutPrincipal = new QVBoxLayout(this);
    layoutPrincipal->setContentsMargins(10, 10, 10, 10);
    layoutPrincipal->setSpacing(8);
 
    // === 1. Couche vecteur ===
    auto *groupLayer = new QGroupBox("Couche vecteur (.shp)", this);
    auto *layoutLayer = new QHBoxLayout(groupLayer);
    m_comboLayer = new QComboBox(groupLayer);
    m_comboLayer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_comboLayer->addItem("(aucune couche)", QString());
    auto *buttonBrowse = new QPushButton("...", groupLayer);
    buttonBrowse->setMaximumWidth(30);
    layoutLayer->addWidget(m_comboLayer);
    layoutLayer->addWidget(buttonBrowse);
 
    // === 2. Emprise (juste sous la couche) ===
    auto *groupEmprise = new QGroupBox("Emprise", this);
    m_groupEmprise = groupEmprise;
    auto *gridEmprise = new QGridLayout(groupEmprise);
 
    auto makeSpin = [groupEmprise]() {
        auto *s = new QDoubleSpinBox(groupEmprise);
        s->setRange(-1e12, 1e12);
        s->setDecimals(6);
        s->setKeyboardTracking(false);
        return s;
    };
    m_spinXmin = makeSpin();
    m_spinYmin = makeSpin();
    m_spinXmax = makeSpin();
    m_spinYmax = makeSpin();
 
    gridEmprise->addWidget(new QLabel("X min", groupEmprise), 0, 0);
    gridEmprise->addWidget(m_spinXmin, 0, 1);
    gridEmprise->addWidget(new QLabel("X max", groupEmprise), 0, 2);
    gridEmprise->addWidget(m_spinXmax, 0, 3);
    gridEmprise->addWidget(new QLabel("Y min", groupEmprise), 1, 0);
    gridEmprise->addWidget(m_spinYmin, 1, 1);
    gridEmprise->addWidget(new QLabel("Y max", groupEmprise), 1, 2);
    gridEmprise->addWidget(m_spinYmax, 1, 3);
 
    auto *buttonFull = new QPushButton("Emprise de la couche", groupEmprise);
    auto *hint = new QLabel("ou dessinez un rectangle sur l'aperçu ci-dessous", groupEmprise);
    hint->setStyleSheet("color: gray;");
    gridEmprise->addWidget(buttonFull, 2, 0, 1, 2);
    gridEmprise->addWidget(hint, 2, 2, 1, 2);
    groupEmprise->setEnabled(false);
 
    // === 3. Aperçu avec surbrillance ===
    m_preview = new SelectionPreview(this);
    m_labelResult = new QLabel("Aucune couche chargée", this);
 
    auto *buttonClose = new QPushButton("Fermer", this);
 
    layoutPrincipal->addWidget(groupLayer);
    layoutPrincipal->addWidget(groupEmprise);
    layoutPrincipal->addWidget(m_preview, 1);
    layoutPrincipal->addWidget(m_labelResult);
    layoutPrincipal->addWidget(buttonClose, 0, Qt::AlignRight);
 
    // Recalcul de la sélection avec un léger délai (évite de recalculer à chaque frappe)
    m_timer = new QTimer(this);
    m_timer->setSingleShot(true);
    m_timer->setInterval(150);
    connect(m_timer, &QTimer::timeout, this, &SelectLocalisationWindow::updateSelection);
 
    connect(buttonBrowse, &QPushButton::clicked, this, &SelectLocalisationWindow::browseLayer);
    connect(m_comboLayer, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &SelectLocalisationWindow::onLayerChanged);
    for (QDoubleSpinBox *s : {m_spinXmin, m_spinYmin, m_spinXmax, m_spinYmax})
        connect(s, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
                this, &SelectLocalisationWindow::onEmpriseEdited);
    connect(buttonFull, &QPushButton::clicked, this, &SelectLocalisationWindow::useFullExtent);
    connect(m_preview, &SelectionPreview::empriseDrawn,
            this, &SelectLocalisationWindow::onEmpriseDrawn);
    connect(buttonClose, &QPushButton::clicked, this, &QWidget::close);
}
 
SelectLocalisationWindow::~SelectLocalisationWindow() = default;
 
void SelectLocalisationWindow::browseLayer()
{
    const QString file = QFileDialog::getOpenFileName(this, "Choisir une couche vecteur",
                                                      QString(), "Shapefile (*.shp)");
    if (!file.isEmpty())
        addLayer(file);
}
 
void SelectLocalisationWindow::addLayer(const QString &shpPath)
{
    int idx = m_comboLayer->findData(shpPath);
    if (idx < 0) {
        m_comboLayer->addItem(QFileInfo(shpPath).fileName(), shpPath);
        idx = m_comboLayer->count() - 1;
    }
    if (m_comboLayer->currentIndex() == idx)
        onLayerChanged(idx); // déjà sélectionnée : on recharge
    else
        m_comboLayer->setCurrentIndex(idx);
}
 
void SelectLocalisationWindow::clearLayer()
{
    m_timer->stop();
    m_preview->setData(nullptr);   // avant de supprimer les données du back
    m_data = nullptr;
    if (m_layerId != geoback::InvalidLayerId) {
        try { m_manager.removeLayer(m_layerId); } catch (const geoback::Error &) {}
        m_layerId = geoback::InvalidLayerId;
    }
    m_selected.clear();
    m_groupEmprise->setEnabled(false);
    m_labelResult->setText("Aucune couche chargée");
}
 
void SelectLocalisationWindow::onLayerChanged(int index)
{
    const QString path = m_comboLayer->itemData(index).toString();
    if (path.isEmpty()) {
        clearLayer();
        return;
    }
 
    geoback::LayerId newId = geoback::InvalidLayerId;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    try {
        newId = m_manager.importLayer(path.toStdString());
    } catch (const std::exception &e) {
        QApplication::restoreOverrideCursor();
        QMessageBox::warning(this, "Sélection par localisation",
                             QString("Impossible de charger la couche :\n%1")
                                 .arg(QString::fromUtf8(e.what())));
        m_comboLayer->blockSignals(true);
        m_comboLayer->setCurrentIndex(0);
        m_comboLayer->blockSignals(false);
        clearLayer();
        return;
    }
    QApplication::restoreOverrideCursor();
 
    // La nouvelle couche est chargée : on libère l'ancienne
    clearLayer();
    m_layerId = newId;
    m_data = &m_manager.getVectorData(m_layerId);
    m_selected.assign(m_data->table.rows.size(), 0);
    m_preview->setData(m_data);
    m_preview->setSelection(&m_selected);
 
    // Emprise de départ : moitié centrale de la couche
    const double cx = m_data->origin[0], cy = m_data->origin[1];
    const double hw = m_data->halfWidth, hh = m_data->halfHeight;
    const double step = std::max(hw, hh) / 100.0;
    for (QDoubleSpinBox *s : {m_spinXmin, m_spinYmin, m_spinXmax, m_spinYmax})
        s->setSingleStep(step > 0 ? step : 1.0);
 
    m_groupEmprise->setEnabled(true);
    setSpins(QRectF(QPointF(cx - hw / 2, cy - hh / 2), QPointF(cx + hw / 2, cy + hh / 2)));
    updateSelection();
}
 
void SelectLocalisationWindow::setSpins(const QRectF &r)
{
    const QRectF n = r.normalized();
    for (QDoubleSpinBox *s : {m_spinXmin, m_spinYmin, m_spinXmax, m_spinYmax})
        s->blockSignals(true);
    m_spinXmin->setValue(n.left());
    m_spinXmax->setValue(n.right());
    m_spinYmin->setValue(n.top());
    m_spinYmax->setValue(n.bottom());
    for (QDoubleSpinBox *s : {m_spinXmin, m_spinYmin, m_spinXmax, m_spinYmax})
        s->blockSignals(false);
}
 
QRectF SelectLocalisationWindow::currentEmprise() const
{
    const double x0 = std::min(m_spinXmin->value(), m_spinXmax->value());
    const double x1 = std::max(m_spinXmin->value(), m_spinXmax->value());
    const double y0 = std::min(m_spinYmin->value(), m_spinYmax->value());
    const double y1 = std::max(m_spinYmin->value(), m_spinYmax->value());
    return QRectF(QPointF(x0, y0), QPointF(x1, y1));
}
 
void SelectLocalisationWindow::onEmpriseEdited()
{
    m_timer->start();
}
 
void SelectLocalisationWindow::onEmpriseDrawn(const QRectF &realRect)
{
    setSpins(realRect);
    updateSelection();
}
 
void SelectLocalisationWindow::useFullExtent()
{
    if (!m_data)
        return;
    const double cx = m_data->origin[0], cy = m_data->origin[1];
    setSpins(QRectF(QPointF(cx - m_data->halfWidth, cy - m_data->halfHeight),
                    QPointF(cx + m_data->halfWidth, cy + m_data->halfHeight)));
    updateSelection();
}
 
// Marque dans m_selected les éléments de la couche qui touchent l'emprise
void SelectLocalisationWindow::updateSelection()
{
    m_timer->stop();
    if (!m_data)
        return;
 
    const QRectF e = currentEmprise();
    m_preview->setEmprise(e, true);
 
    // Emprise en coordonnées locales (les sommets sont stockés relativement à origin)
    const Box box{e.left() - m_data->origin[0], e.top() - m_data->origin[1],
                  e.right() - m_data->origin[0], e.bottom() - m_data->origin[1]};
 
    std::fill(m_selected.begin(), m_selected.end(), 0);
    auto mark = [this](std::uint32_t fid) {
        if (fid < m_selected.size())
            m_selected[fid] = 1;
    };
    auto X = [](const geoback::Mesh &m, std::uint32_t i) { return double(m.vertices[3 * i]); };
    auto Y = [](const geoback::Mesh &m, std::uint32_t i) { return double(m.vertices[3 * i + 1]); };
 
    const auto &pts = m_data->points;
    for (std::uint32_t i : pts.indices)
        if (inBox(X(pts, i), Y(pts, i), box))
            mark(pts.featureIds[i]);
 
    const auto &lines = m_data->lines;
    for (std::size_t k = 0; k + 1 < lines.indices.size(); k += 2) {
        const std::uint32_t a = lines.indices[k], b = lines.indices[k + 1];
        if (segmentHitsBox(X(lines, a), Y(lines, a), X(lines, b), Y(lines, b), box))
            mark(lines.featureIds[a]);
    }
 
    const auto &poly = m_data->polygons;
    for (std::size_t k = 0; k + 2 < poly.indices.size(); k += 3) {
        const std::uint32_t a = poly.indices[k], b = poly.indices[k + 1], c = poly.indices[k + 2];
        if (m_selected.size() > poly.featureIds[a] && m_selected[poly.featureIds[a]])
            continue; // déjà sélectionné
        if (triangleHitsBox(X(poly, a), Y(poly, a), X(poly, b), Y(poly, b),
                            X(poly, c), Y(poly, c), box))
            mark(poly.featureIds[a]);
    }
 
    const auto n = std::count(m_selected.begin(), m_selected.end(), char(1));
    m_labelResult->setText(QString("%1 élément(s) sélectionné(s) sur %2")
                               .arg(n).arg(m_selected.size()));
    m_preview->setSelection(&m_selected);
}
 