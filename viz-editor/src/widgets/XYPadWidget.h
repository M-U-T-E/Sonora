#pragma once

#include <QWidget>

// Interactive 2D vector pad ([-1..1] or custom range) with crosshair, gridlines,
// Shift axis-lock, double-click reset, and Undo gesture coalescing.
class XYPadWidget : public QWidget {
    Q_OBJECT

public:
    explicit XYPadWidget(double minVal = -1.0, double maxVal = 1.0, QWidget *parent = nullptr);

    void setRange(double minVal, double maxVal);
    void setXY(double x, double y, bool emitSignal = false);
    double valueX() const { return m_x; }
    double valueY() const { return m_y; }

signals:
    void gestureStarted();
    void valueChanged(double x, double y);
    void gestureEnded();

protected:
    QSize sizeHint() const override { return { 130, 82 }; }
    void paintEvent(QPaintEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;

private:
    void updateFromPos(const QPointF &pos, Qt::KeyboardModifiers mods);

    double m_min = -1.0;
    double m_max = 1.0;
    double m_x = 0.0;
    double m_y = 0.0;
    double m_startX = 0.0;
    double m_startY = 0.0;
    bool m_dragging = false;
};
