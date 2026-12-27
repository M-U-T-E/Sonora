#include "AudioFftWidget.h"
#include "AudioPipeline.h"

#include <QLinearGradient>
#include <QPainter>
#include <algorithm>

AudioFftWidget::AudioFftWidget(AudioPipeline *pipeline, bool compact, QWidget *parent)
    : QWidget(parent),
      m_pipeline(pipeline),
      m_compact(compact) {
    if (m_compact) {
        setFixedSize(96, 22);
    } else {
        setMinimumHeight(92);
    }
}

void AudioFftWidget::tick(double dtSec) {
    if (!m_pipeline) return;
    const float drop = static_cast<float>(dtSec * 0.55);
    for (int i = 0; i < 32; ++i) {
        const float v = static_cast<float>(m_pipeline->bandAt(i));
        m_peaks[i] = std::max(v, m_peaks[i] - drop);
    }
    update();
}

void AudioFftWidget::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QRectF r = rect().adjusted(0.5, 0.5, -0.5, -0.5);
    if (!m_compact) {
        p.setPen(QPen(QColor(QStringLiteral("#222838")), 1.0));
        p.setBrush(QColor(QStringLiteral("#0d1017")));
        p.drawRoundedRect(r, 5.0, 5.0);

        // Horizontal dB grid lines
        p.setPen(QPen(QColor(QStringLiteral("#1a2030")), 1.0));
        for (int i = 1; i < 4; ++i) {
            const double y = r.top() + (r.height() - 22.0) * (i / 4.0) + 6.0;
            p.drawLine(QPointF(r.left() + 8, y), QPointF(r.right() - 8, y));
        }
    }

    if (!m_pipeline) return;

    const int n = m_compact ? 16 : 32;
    const double padX = m_compact ? 2.0 : 12.0;
    const double padTop = m_compact ? 2.0 : 10.0;
    const double padBot = m_compact ? 2.0 : 22.0;
    const double plotW = std::max(1.0, r.width() - padX * 2.0);
    const double plotH = std::max(1.0, r.height() - padTop - padBot);
    const double gap = m_compact ? 2.0 : 3.0;
    const double bw = std::max(1.5, (plotW - gap * (n - 1)) / n);

    QLinearGradient grad(0, r.top() + padTop, 0, r.top() + padTop + plotH);
    grad.setColorAt(0.0, QColor(QStringLiteral("#ff2a85")));
    grad.setColorAt(0.42, QColor(QStringLiteral("#00e5ff")));
    grad.setColorAt(1.0, QColor(QStringLiteral("#7c5cff")));

    p.setPen(Qt::NoPen);
    for (int i = 0; i < n; ++i) {
        const int srcIdx = m_compact ? (i * 2) : i;
        const float val = std::clamp(static_cast<float>(m_pipeline->bandAt(srcIdx)), 0.0f, 1.0f);
        const float pk = std::clamp(m_peaks[srcIdx], val, 1.0f);
        const double x = r.left() + padX + i * (bw + gap);
        const double h = std::max(2.0, plotH * val);
        const double y = r.top() + padTop + plotH - h;

        p.setBrush(grad);
        p.drawRoundedRect(QRectF(x, y, bw, h), 1.5, 1.5);

        if (!m_compact) {
            const double py = r.top() + padTop + plotH - plotH * pk - 2.0;
            p.setBrush(QColor(255, 255, 255, 190));
            p.drawRect(QRectF(x, py, bw, 1.8));
        }
    }

    if (!m_compact) {
        QFont f = font();
        f.setFamily(QStringLiteral("Consolas"));
        f.setPointSize(8);
        p.setFont(f);
        p.setPen(QColor(QStringLiteral("#7d89a0")));
        p.drawText(QRectF(r.left() + 12, r.bottom() - 18, r.width() - 24, 15), Qt::AlignVCenter | Qt::AlignLeft,
                   QStringLiteral("20 Hz          SUB / BASS              250 Hz              MIDS              4 kHz              HIGHS          20 kHz"));

        // Beat flash + AGC badge
        const double beat = std::clamp(m_pipeline->beat(), 0.0, 1.0);
        const QString stats = QStringLiteral("BASS %1  MID %2  HIGH %3  AGC %4")
                                  .arg(m_pipeline->bass(), 0, 'f', 2)
                                  .arg(m_pipeline->mid(), 0, 'f', 2)
                                  .arg(m_pipeline->high(), 0, 'f', 2)
                                  .arg(m_pipeline->agcPeak(), 0, 'f', 2);
        p.setPen(beat > 0.35 ? QColor(QStringLiteral("#ff2a85")) : QColor(QStringLiteral("#9aa5ba")));
        p.drawText(QRectF(r.left() + 12, r.top() + 5, r.width() - 24, 15), Qt::AlignVCenter | Qt::AlignRight, stats);
    }
}
