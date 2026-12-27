#include "ColorSwatchButton.h"

#include <QColorDialog>
#include <QMouseEvent>
#include <QPainter>

ColorSwatchButton::ColorSwatchButton(const QColor &color, QWidget *parent)
    : QWidget(parent),
      m_color(color.isValid() ? color : QColor(QStringLiteral("#8B5CF6"))) {
    setFixedHeight(22);
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void ColorSwatchButton::setColor(const QColor &c, bool emitSignal) {
    if (!c.isValid() || m_color == c) return;
    m_color = c;
    update();
    if (emitSignal) emit colorChanged(m_color);
}

void ColorSwatchButton::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRectF r = rect().adjusted(0.5, 0.5, -0.5, -0.5);

    p.setPen(QPen(m_hovered ? QColor(QStringLiteral("#3a4560")) : QColor(QStringLiteral("#252c3d")), 1.0));
    p.setBrush(QColor(QStringLiteral("#0f1219")));
    p.drawRoundedRect(r, 4.0, 4.0);

    // Checkerboard under chip + swatch
    const QRectF chip(r.left() + 3.0, r.top() + 3.0, 26.0, r.height() - 6.0);
    p.setPen(QPen(QColor(255, 255, 255, 45), 1.0));
    p.setBrush(m_color);
    p.drawRoundedRect(chip, 3.0, 3.0);

    QFont f = font();
    f.setFamily(QStringLiteral("Consolas"));
    f.setPointSize(9);
    p.setFont(f);
    p.setPen(m_hovered ? Qt::white : QColor(QStringLiteral("#dce2ee")));
    p.drawText(r.adjusted(36, 0, -6, 0), Qt::AlignVCenter | Qt::AlignLeft,
               m_color.name(QColor::HexRgb).toUpper());
}

void ColorSwatchButton::mousePressEvent(QMouseEvent *e) {
    if (e->button() != Qt::LeftButton) return;
    const QColor picked = QColorDialog::getColor(m_color, window(), QStringLiteral("Pick Color"));
    if (picked.isValid()) {
        setColor(picked, true);
    }
    e->accept();
}

void ColorSwatchButton::enterEvent(QEnterEvent *) {
    m_hovered = true;
    update();
}

void ColorSwatchButton::leaveEvent(QEvent *) {
    m_hovered = false;
    update();
}
