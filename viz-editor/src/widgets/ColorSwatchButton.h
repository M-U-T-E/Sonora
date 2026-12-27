#pragma once

#include <QColor>
#include <QWidget>

// Compact Photoshop/Unreal color swatch pill showing color chip + uppercase hex.
class ColorSwatchButton : public QWidget {
    Q_OBJECT

public:
    explicit ColorSwatchButton(const QColor &color = QColor(QStringLiteral("#8B5CF6")), QWidget *parent = nullptr);

    void setColor(const QColor &c, bool emitSignal = false);
    QColor color() const { return m_color; }

signals:
    void colorChanged(const QColor &color);

protected:
    QSize sizeHint() const override { return { 112, 22 }; }
    void paintEvent(QPaintEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void enterEvent(QEnterEvent *e) override;
    void leaveEvent(QEvent *e) override;

private:
    QColor m_color;
    bool m_hovered = false;
};
