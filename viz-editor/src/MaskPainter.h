#pragma once

#include <QImage>
#include <QObject>
#include <QString>

// Zero-extra-DLL 2D Masking Engine (Wallpaper Engine style):
// - Holds an active 512x512 Grayscale8 mask QImage uploaded directly to QRhiWidget
// - Supports interactive Brush / Eraser painting (size, hardness, opacity)
// - Generates vector shape masks (circle, rect) with feather & expansion
// - Loads external PNG/image masks and exports painted masks to /assets/masks/
class MaskPainter : public QObject {
    Q_OBJECT
    Q_PROPERTY(int revision READ revision NOTIFY maskChanged)
    Q_PROPERTY(bool paintMode READ paintMode WRITE setPaintMode NOTIFY toolChanged)
    Q_PROPERTY(bool eraserMode READ eraserMode WRITE setEraserMode NOTIFY toolChanged)
    Q_PROPERTY(bool invertMask READ invertMask WRITE setInvertMask NOTIFY maskChanged)
    Q_PROPERTY(bool hasActiveMask READ hasActiveMask NOTIFY maskChanged)
    Q_PROPERTY(QString maskMode READ maskMode WRITE setMaskMode NOTIFY maskChanged)
    Q_PROPERTY(double brushSize READ brushSize WRITE setBrushSize NOTIFY toolChanged)
    Q_PROPERTY(double brushHardness READ brushHardness WRITE setBrushHardness NOTIFY toolChanged)
    Q_PROPERTY(double brushOpacity READ brushOpacity WRITE setBrushOpacity NOTIFY toolChanged)
    Q_PROPERTY(double shapeFeather READ shapeFeather WRITE setShapeFeather NOTIFY maskChanged)
    Q_PROPERTY(double shapeExpansion READ shapeExpansion WRITE setShapeExpansion NOTIFY maskChanged)

public:
    static constexpr int kMaskSize = 512;

    explicit MaskPainter(QObject *parent = nullptr);

    const QImage *imagePtr() const { return &m_mask; }

    int revision() const { return m_revision; }
    bool paintMode() const { return m_paintMode; }
    bool eraserMode() const { return m_eraserMode; }
    bool invertMask() const { return m_invertMask; }
    bool hasActiveMask() const { return m_maskMode != QLatin1String("none"); }
    QString maskMode() const { return m_maskMode; }
    double brushSize() const { return m_brushSize; }
    double brushHardness() const { return m_brushHardness; }
    double brushOpacity() const { return m_brushOpacity; }
    double shapeFeather() const { return m_shapeFeather; }
    double shapeExpansion() const { return m_shapeExpansion; }

    void setPaintMode(bool v);
    void setEraserMode(bool v);
    void setInvertMask(bool v);
    void setMaskMode(const QString &mode);
    void setBrushSize(double v);
    void setBrushHardness(double v);
    void setBrushOpacity(double v);
    void setShapeFeather(double v);
    void setShapeExpansion(double v);

    Q_INVOKABLE void paintAt(double normX, double normY);
    Q_INVOKABLE void clearMask(int fillValue = 255);
    Q_INVOKABLE void applyVectorShape(const QString &shape);
    Q_INVOKABLE bool loadMaskImage(const QString &localPath);
    Q_INVOKABLE bool saveMaskPng(const QString &destPath) const;
    Q_INVOKABLE int pixelValueAt(int x, int y) const;

signals:
    void maskChanged();
    void toolChanged();

private:
    void bump();

    QImage m_mask;
    int m_revision = 1;
    bool m_paintMode = false;
    bool m_eraserMode = false;
    bool m_invertMask = false;
    QString m_maskMode = QStringLiteral("none"); // none | paint | circle | rect | image
    double m_brushSize = 0.09;
    double m_brushHardness = 0.45;
    double m_brushOpacity = 0.85;
    double m_shapeFeather = 0.14;
    double m_shapeExpansion = 0.0;
};
