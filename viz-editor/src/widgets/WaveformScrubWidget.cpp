#include "WaveformScrubWidget.h"

#include <QMouseEvent>
#include <QPainter>
#include <algorithm>
#include <cmath>

WaveformScrubWidget::WaveformScrubWidget(QWidget *parent)
    : QWidget(parent) {
    setFixedHeight(26);
    setMinimumWidth(140);
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void WaveformScrubWidget::setProgress(double norm) {
    m_progress = std::clamp(norm, 0.0, 1.0);
    update();
}

void WaveformScrubWidget::setBeatEnergy(double beat) {
    m_beat = std::clamp(beat, 0.0, 1.0);
}

void WaveformScrubWidget::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QRectF r = rect().adjusted(0.5, 0.5, -0.5, -0.5);
    p.setPen(QPen(QColor(QStringLiteral("#222838")), 1.0));
    p.setBrush(QColor(QStringLiteral("#0c0f15")));
    p.drawRoundedRect(r, 4.0, 4.0);

    const int bars = 64;
    const double pad = 6.0;
    const double w = std::max(1.0, r.width() - pad * 2.0);
    const double step = w / bars;
    const double midY = r.center().y();
    const double playX = r.left() + pad + w * m_progress;

    p.setPen(Qt::NoPen);
    for (int i = 0; i < bars; ++i) {
        const double u = static_cast<double>(i) / bars;
        const double env = 0.25 + 0.58 * std::abs(std::sin(u * 19.0 + 0.4) * std::cos(u * 7.3))
                           + 0.17 * std::abs(std::sin(u * 43.0));
        const double amp = (r.height() * 0.38) * std::min(1.0, env * (0.92 + m_beat * 0.16));
        const double x = r.left() + pad + i * step;
        const bool played = (x <= playX);
        p.setBrush(played ? QColor(QStringLiteral("#00e5ff")) : QColor(QStringLiteral("#2e374d")));
        p.drawRoundedRect(QRectF(x, midY - amp, std::max(1.5, step - 1.5), amp * 2.0), 1.0, 1.0);
    }

    // Playhead
    p.setPen(QPen(QColor(QStringLiteral("#ffffff")), 1.5));
    p.drawLine(QPointF(playX, r.top() + 2), QPointF(playX, r.bottom() - 2));
}

void WaveformScrubWidget::mousePressEvent(QMouseEvent *e) {
    if (e->button() != Qt::LeftButton) return;
    m_dragging = true;
    emitFromX(e->position().x());
}

void WaveformScrubWidget::mouseMoveEvent(QMouseEvent *e) {
    if (m_dragging) emitFromX(e->position().x());
}

void WaveformScrubWidget::mouseReleaseEvent(QMouseEvent *e) {
    if (m_dragging && e->button() == Qt::LeftButton) {
        m_dragging = false;
    }
}

void WaveformScrubWidget::emitFromX(double x) {
    const double norm = std::clamp((x - 6.0) / std::max(1.0, static_cast<double>(width()) - 12.0), 0.0, 1.0);
    m_progress = norm;
    update();
    emit seekRequested(m_progress);
}
