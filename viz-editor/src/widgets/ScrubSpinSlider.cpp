#include "ScrubSpinSlider.h"

#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>

ScrubSpinSlider::ScrubSpinSlider(double minVal, double maxVal, double value,
                                 double defaultVal, double step, QWidget *parent)
    : QWidget(parent),
      m_min(minVal),
      m_max(maxVal > minVal ? maxVal : minVal + 1.0),
      m_value(std::clamp(value, m_min, m_max)),
      m_modValue(m_value),
      m_defaultVal(std::clamp(defaultVal, m_min, m_max)),
      m_step(step > 0.0 ? step : 0.01) {
    setCursor(Qt::SizeHorCursor);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setFixedHeight(22);
    setMouseTracking(true);
    if (m_step >= 1.0) m_decimals = 0;
    else if (m_step >= 0.1) m_decimals = 1;
    else if (m_step >= 0.01) m_decimals = 2;
    else m_decimals = 3;
}

void ScrubSpinSlider::setRange(double minVal, double maxVal) {
    m_min = minVal;
    m_max = maxVal > minVal ? maxVal : minVal + 1.0;
    m_value = std::clamp(m_value, m_min, m_max);
    update();
}

void ScrubSpinSlider::setValue(double v, bool emitSignal) {
    const double clamped = std::clamp(v, m_min, m_max);
    if (qFuzzyCompare(m_value + 1.0, clamped + 1.0)) return;
    m_value = clamped;
    if (!m_hasModPreview) m_modValue = clamped;
    update();
    if (emitSignal) emit valueChanged(m_value);
}

void ScrubSpinSlider::setModulatedValue(double v) {
    m_hasModPreview = true;
    m_modValue = std::clamp(v, m_min, m_max);
    update();
}

void ScrubSpinSlider::setAccentColor(const QColor &c) {
    if (c.isValid()) {
        m_accent = c;
        update();
    }
}

void ScrubSpinSlider::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QRectF r = rect().adjusted(0.5, 0.5, -0.5, -0.5);
    p.setPen(QPen(m_hovered || m_dragging ? QColor(QStringLiteral("#3a4560")) : QColor(QStringLiteral("#252c3d")), 1.0));
    p.setBrush(QColor(QStringLiteral("#0f1219")));
    p.drawRoundedRect(r, 4.0, 4.0);

    const double norm = (m_max > m_min) ? std::clamp((m_value - m_min) / (m_max - m_min), 0.0, 1.0) : 0.0;
    if (norm > 0.001) {
        const QRectF fillRect(r.left() + 1.0, r.top() + 1.0, (r.width() - 2.0) * norm, r.height() - 2.0);
        QColor fillCol = m_accent;
        fillCol.setAlpha(m_dragging ? 105 : (m_hovered ? 78 : 58));
        p.setPen(Qt::NoPen);
        p.setBrush(fillCol);
        p.drawRoundedRect(fillRect, 3.0, 3.0);

        // Crisp leading handle line
        QColor edge = m_accent;
        edge.setAlpha(m_dragging ? 255 : 195);
        p.setPen(QPen(edge, 1.5));
        const double hx = fillRect.right();
        p.drawLine(QPointF(hx, r.top() + 3.0), QPointF(hx, r.bottom() - 3.0));
    }

    // Live modulated indicator tick
    if (m_hasModPreview) {
        const double modNorm = std::clamp((m_modValue - m_min) / (m_max - m_min), 0.0, 1.0);
        const double mx = r.left() + 2.0 + (r.width() - 4.0) * modNorm;
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(QStringLiteral("#ff2a85")));
        p.drawEllipse(QPointF(mx, r.bottom() - 3.0), 2.2, 2.2);
    }

    // Value label
    p.setPen(m_hovered || m_dragging ? Qt::white : QColor(QStringLiteral("#dce2ee")));
    QFont f = font();
    f.setFamily(QStringLiteral("Consolas"));
    f.setPointSize(9);
    p.setFont(f);
    p.drawText(r.adjusted(7, 0, -7, 0), Qt::AlignVCenter | Qt::AlignRight,
               QString::number(m_value, 'f', m_decimals) + m_suffix);
}

void ScrubSpinSlider::mousePressEvent(QMouseEvent *e) {
    if (e->button() == Qt::RightButton || e->button() == Qt::MiddleButton) {
        openInlineEdit();
        e->accept();
        return;
    }
    if (e->button() == Qt::LeftButton) {
        m_dragging = true;
        m_dragStartX = e->position().x();
        m_dragStartVal = m_value;
        m_scrubMode = (e->modifiers() & Qt::ShiftModifier);
        emit gestureStarted();
        if (!m_scrubMode) updateFromPosition(e->position().x(), e->modifiers());
        update();
        e->accept();
    }
}

void ScrubSpinSlider::mouseMoveEvent(QMouseEvent *e) {
    if (!m_dragging) return;
    if (m_scrubMode || (e->modifiers() & Qt::ShiftModifier)) {
        const double dx = e->position().x() - m_dragStartX;
        const double factor = (e->modifiers() & Qt::ShiftModifier) ? 0.15 : 1.0;
        double next = m_dragStartVal + (dx / std::max(80.0, static_cast<double>(width()))) * (m_max - m_min) * factor;
        if (e->modifiers() & Qt::ControlModifier) next = std::round(next / m_step) * m_step;
        setValue(next, true);
    } else {
        updateFromPosition(e->position().x(), e->modifiers());
    }
    e->accept();
}

void ScrubSpinSlider::mouseReleaseEvent(QMouseEvent *e) {
    if (m_dragging && e->button() == Qt::LeftButton) {
        m_dragging = false;
        emit gestureEnded();
        update();
        e->accept();
    }
}

void ScrubSpinSlider::mouseDoubleClickEvent(QMouseEvent *e) {
    if (e->button() == Qt::LeftButton) {
        emit gestureStarted();
        setValue(m_defaultVal, true);
        emit gestureEnded();
        emit resetRequested();
        e->accept();
    }
}

void ScrubSpinSlider::enterEvent(QEnterEvent *) {
    m_hovered = true;
    update();
}

void ScrubSpinSlider::leaveEvent(QEvent *) {
    m_hovered = false;
    update();
}

void ScrubSpinSlider::wheelEvent(QWheelEvent *e) {
    if (!hasFocus() && !m_hovered) {
        e->ignore();
        return;
    }
    const double mult = (e->modifiers() & Qt::ShiftModifier) ? 0.1 : 1.0;
    const double dir = e->angleDelta().y() > 0 ? 1.0 : -1.0;
    emit gestureStarted();
    setValue(m_value + dir * m_step * mult, true);
    emit gestureEnded();
    e->accept();
}

void ScrubSpinSlider::updateFromPosition(double x, Qt::KeyboardModifiers mods) {
    const double w = std::max(1.0, static_cast<double>(width()) - 2.0);
    const double norm = std::clamp((x - 1.0) / w, 0.0, 1.0);
    double next = m_min + norm * (m_max - m_min);
    if (mods & Qt::ControlModifier) next = std::round(next / m_step) * m_step;
    setValue(next, true);
}

void ScrubSpinSlider::openInlineEdit() {
    if (!m_edit) {
        m_edit = new QLineEdit(this);
        m_edit->setAlignment(Qt::AlignRight);
        connect(m_edit, &QLineEdit::editingFinished, this, [this]() {
            if (!m_edit->isVisible()) return;
            bool ok = false;
            const double val = m_edit->text().toDouble(&ok);
            m_edit->hide();
            if (ok) {
                emit gestureStarted();
                setValue(val, true);
                emit gestureEnded();
            }
        });
    }
    m_edit->setGeometry(rect());
    m_edit->setText(QString::number(m_value, 'f', m_decimals));
    m_edit->selectAll();
    m_edit->show();
    m_edit->setFocus();
}
