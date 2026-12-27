#pragma once

#include <QColor>
#include <QWidget>

class QLineEdit;

// Blender / Unreal / After Effects style numeric scrub slider:
// - Drag horizontally anywhere on the track to change value (Shift = 0.1x fine, Ctrl = snap)
// - Double-click to reset to default value
// - Middle-click or right-click to type an exact number
// - Emits gestureStarted/gestureEnded so Undo coalesces drags into 1 step
class ScrubSpinSlider : public QWidget {
    Q_OBJECT

public:
    explicit ScrubSpinSlider(double minVal = 0.0, double maxVal = 1.0,
                             double value = 0.5, double defaultVal = 0.5,
                             double step = 0.01, QWidget *parent = nullptr);

    void setRange(double minVal, double maxVal);
    void setStep(double step) { m_step = step > 0.0 ? step : 0.01; }
    void setDefaultValue(double def) { m_defaultVal = def; }
    void setValue(double v, bool emitSignal = false);
    void setModulatedValue(double v); // optional visual indicator dot/bar
    void setAccentColor(const QColor &c);
    void setDecimals(int d) { m_decimals = d; update(); }
    void setSuffix(const QString &s) { m_suffix = s; update(); }

    double value() const { return m_value; }
    double defaultValue() const { return m_defaultVal; }

signals:
    void gestureStarted();
    void valueChanged(double value);
    void gestureEnded();
    void resetRequested();

protected:
    QSize sizeHint() const override { return { 140, 22 }; }
    QSize minimumSizeHint() const override { return { 80, 22 }; }
    void paintEvent(QPaintEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void enterEvent(QEnterEvent *e) override;
    void leaveEvent(QEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;

private:
    void updateFromPosition(double x, Qt::KeyboardModifiers mods);
    void openInlineEdit();

    double m_min = 0.0;
    double m_max = 1.0;
    double m_value = 0.5;
    double m_modValue = 0.5;
    bool m_hasModPreview = false;
    double m_defaultVal = 0.5;
    double m_step = 0.01;
    int m_decimals = 2;
    QString m_suffix;
    QColor m_accent = QColor(QStringLiteral("#00e5ff"));
    bool m_hovered = false;
    bool m_dragging = false;
    double m_dragStartX = 0.0;
    double m_dragStartVal = 0.0;
    bool m_scrubMode = false;
    QLineEdit *m_edit = nullptr;
};
