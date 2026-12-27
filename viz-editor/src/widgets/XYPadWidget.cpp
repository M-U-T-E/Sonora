#include "XYPadWidget.h"

#include <QMouseEvent>
#include <QPainter>
#include <algorithm>
#include <cmath>

XYPadWidget::XYPadWidget(double minVal, double maxVal, QWidget *parent)
    : QWidget(parent),
      m_min(minVal),
      m_max(maxVal > minVal ? maxVal : minVal + 1.0) {
    setMinimumHeight(76);
    setMaximumHeight(98);
    setCursor(Qt::CrossCursor);
}

void XYPadWidget::setRange(double minVal, double maxVal) {
    m_min = minVal;
    m_max = maxVal > minVal ? maxVal : minVal + 1.0;
    m_x = std::clamp(m_x, m_min, m_max);
    m_y = std::clamp(m_y, m_min, m_max);
    update();
}

void XYPadWidget::setXY(double x, double y, bool emitSignal) {
    const double cx = std::clamp(x, m_min, m_max);
    const double cy = std::clamp(y, m_min, m_max);
    if (qFuzzyCompare(m_x + 1.0, cx + 1.0) && qFuzzyCompare(m_y + 1.0, cy + 1.0)) return;
    m_x = cx;
    m_y = cy;
    update();
    if (emitSignal) emit valueChanged(m_x, m_y);
}

void XYPadWidget::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRectF r = rect().adjusted(1.0, 1.0, -1.0, -1.0);

    p.setPen(QPen(m_dragging ? QColor(QStringLiteral("#00b8d4")) : QColor(QStringLiteral("#252c3d")), 1.0));
    p.setBrush(QColor(QStringLiteral("#0d1017")));
    p.drawRoundedRect(r, 5.0, 5.0);

    // Grid & axes
    p.setPen(QPen(QColor(QStringLiteral("#1d2332")), 1.0));
    for (int i = 1; i < 4; ++i) {
        const double gx = r.left() + r.width() * (i / 4.0);
        const double gy = r.top() + r.height() * (i / 4.0);
        p.drawLine(QPointF(gx, r.top() + 1), QPointF(gx, r.bottom() - 1));
        p.drawLine(QPointF(r.left() + 1, gy), QPointF(r.right() - 1, gy));
    }

    const double nx = (m_x - m_min) / (m_max - m_min);
    const double ny = 1.0 - (m_y - m_min) / (m_max - m_min);
    const QPointF pt(r.left() + nx * r.width(), r.top() + ny * r.height());

    // Crosshair lines to puck
    p.setPen(QPen(QColor(0, 229, 255, 70), 1.0, Qt::DashLine));
    p.drawLine(QPointF(pt.x(), r.top() + 2), QPointF(pt.x(), r.bottom() - 2));
    p.drawLine(QPointF(r.left() + 2, pt.y()), QPointF(r.right() - 2, pt.y()));

    // Glow puck
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 229, 255, 55));
    p.drawEllipse(pt, 9.0, 9.0);
    p.setPen(QPen(QColor(QStringLiteral("#00e5ff")), 1.5));
    p.setBrush(QColor(QStringLiteral("#0b0d12")));
    p.drawEllipse(pt, 4.5, 4.5);

    // Coordinates readout
    QFont f = font();
    f.setFamily(QStringLiteral("Consolas"));
    f.setPointSize(8);
    p.setFont(f);
    p.setPen(QColor(QStringLiteral("#7b879d")));
    p.drawText(r.adjusted(6, 0, -6, -4), Qt::AlignLeft | Qt::AlignBottom,
               QStringLiteral("%1, %2").arg(m_x, 0, 'f', 2).arg(m_y, 0, 'f', 2));
}

void XYPadWidget::mousePressEvent(QMouseEvent *e) {
    if (e->button() != Qt::LeftButton) return;
    m_dragging = true;
    m_startX = m_x;
    m_startY = m_y;
    emit gestureStarted();
    updateFromPos(e->position(), e->modifiers());
    e->accept();
}

void XYPadWidget::mouseMoveEvent(QMouseEvent *e) {
    if (!m_dragging) return;
    updateFromPos(e->position(), e->modifiers());
    e->accept();
}

void XYPadWidget::mouseReleaseEvent(QMouseEvent *e) {
    if (m_dragging && e->button() == Qt::LeftButton) {
        m_dragging = false;
        emit gestureEnded();
        update();
        e->accept();
    }
}

void XYPadWidget::mouseDoubleClickEvent(QMouseEvent *e) {
    if (e->button() == Qt::LeftButton) {
        emit gestureStarted();
        setXY((m_min + m_max) * 0.5, (m_min + m_max) * 0.5, true);
        emit gestureEnded();
        e->accept();
    }
}

void XYPadWidget::updateFromPos(const QPointF &pos, Qt::KeyboardModifiers mods) {
    const double nx = std::clamp(pos.x() / std::max(1.0, static_cast<double>(width())), 0.0, 1.0);
    const double ny = std::clamp(1.0 - pos.y() / std::max(1.0, static_cast<double>(height())), 0.0, 1.0);
    double vx = m_min + nx * (m_max - m_min);
    double vy = m_min + ny * (m_max - m_min);
    if (mods & Qt::ShiftModifier) {
        if (std::abs(vx - m_startX) >= std::abs(vy - m_startY)) vy = m_startY;
        else vx = m_startX;
    }
    setXY(vx, vy, true);
}
