#include "MaskPainter.h"

#include <QDir>
#include <QFileInfo>
#include <QPainter>
#include <QRadialGradient>
#include <algorithm>
#include <cmath>

MaskPainter::MaskPainter(QObject *parent)
    : QObject(parent),
      m_mask(kMaskSize, kMaskSize, QImage::Format_Grayscale8) {
    m_mask.fill(255);
}

void MaskPainter::bump() {
    ++m_revision;
    emit maskChanged();
}

void MaskPainter::setPaintMode(bool v) {
    if (m_paintMode == v) return;
    m_paintMode = v;
    if (v && m_maskMode == QLatin1String("none")) {
        m_maskMode = QStringLiteral("paint");
        emit maskChanged();
    }
    emit toolChanged();
}

void MaskPainter::setEraserMode(bool v) {
    if (m_eraserMode == v) return;
    m_eraserMode = v;
    emit toolChanged();
}

void MaskPainter::setInvertMask(bool v) {
    if (m_invertMask == v) return;
    m_invertMask = v;
    emit maskChanged();
}

void MaskPainter::setMaskMode(const QString &mode) {
    const QString m = mode.toLower();
    if (m_maskMode == m) return;
    m_maskMode = m;
    if (m == QLatin1String("none")) {
        m_paintMode = false;
        emit toolChanged();
    } else if (m == QLatin1String("circle") || m == QLatin1String("rect")) {
        applyVectorShape(m);
        return;
    }
    emit maskChanged();
}

void MaskPainter::setBrushSize(double v) {
    v = std::clamp(v, 0.01, 0.45);
    if (qFuzzyCompare(m_brushSize, v)) return;
    m_brushSize = v;
    emit toolChanged();
}

void MaskPainter::setBrushHardness(double v) {
    v = std::clamp(v, 0.0, 0.98);
    if (qFuzzyCompare(m_brushHardness, v)) return;
    m_brushHardness = v;
    emit toolChanged();
}

void MaskPainter::setBrushOpacity(double v) {
    v = std::clamp(v, 0.05, 1.0);
    if (qFuzzyCompare(m_brushOpacity, v)) return;
    m_brushOpacity = v;
    emit toolChanged();
}

void MaskPainter::setShapeFeather(double v) {
    v = std::clamp(v, 0.0, 0.5);
    if (qFuzzyCompare(m_shapeFeather, v)) return;
    m_shapeFeather = v;
    if (m_maskMode == QLatin1String("circle") || m_maskMode == QLatin1String("rect")) {
        applyVectorShape(m_maskMode);
    } else {
        emit maskChanged();
    }
}

void MaskPainter::setShapeExpansion(double v) {
    v = std::clamp(v, -0.4, 0.4);
    if (qFuzzyCompare(m_shapeExpansion, v)) return;
    m_shapeExpansion = v;
    if (m_maskMode == QLatin1String("circle") || m_maskMode == QLatin1String("rect")) {
        applyVectorShape(m_maskMode);
    } else {
        emit maskChanged();
    }
}

void MaskPainter::paintAt(double normX, double normY) {
    if (m_mask.isNull()) return;
    const double cx = std::clamp(normX, 0.0, 1.0) * kMaskSize;
    const double cy = std::clamp(normY, 0.0, 1.0) * kMaskSize;
    const double radius = std::max(2.0, m_brushSize * kMaskSize);
    const int target = m_eraserMode ? 0 : 255;

    QRadialGradient grad(cx, cy, radius);
    const int alpha = static_cast<int>(std::clamp(m_brushOpacity, 0.05, 1.0) * 255.0);
    const QColor inner(target, target, target, alpha);
    const QColor outer(target, target, target, 0);
    grad.setColorAt(0.0, inner);
    grad.setColorAt(std::clamp(m_brushHardness, 0.0, 0.98), inner);
    grad.setColorAt(1.0, outer);

    QPainter p(&m_mask);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);
    p.setBrush(grad);
    p.drawEllipse(QPointF(cx, cy), radius, radius);
    p.end();

    m_maskMode = QStringLiteral("paint");
    bump();
}

void MaskPainter::clearMask(int fillValue) {
    m_mask.fill(std::clamp(fillValue, 0, 255));
    bump();
}

void MaskPainter::applyVectorShape(const QString &shape) {
    m_maskMode = shape.toLower();
    const float halfSize = static_cast<float>(std::clamp(0.36 + m_shapeExpansion, 0.05, 0.65));
    const float feather = static_cast<float>(std::max(0.005, m_shapeFeather));

    for (int y = 0; y < kMaskSize; ++y) {
        uchar *row = m_mask.scanLine(y);
        const float ny = (static_cast<float>(y) + 0.5f) / static_cast<float>(kMaskSize) - 0.5f;
        for (int x = 0; x < kMaskSize; ++x) {
            const float nx = (static_cast<float>(x) + 0.5f) / static_cast<float>(kMaskSize) - 0.5f;
            float dist = 0.0f;
            if (m_maskMode == QLatin1String("rect")) {
                dist = std::max(std::abs(nx), std::abs(ny));
            } else {
                dist = std::sqrt(nx * nx + ny * ny);
            }
            const float t = std::clamp((halfSize + feather - dist) / (2.0f * feather), 0.0f, 1.0f);
            const float smooth = t * t * (3.0f - 2.0f * t);
            row[x] = static_cast<uchar>(smooth * 255.0f);
        }
    }
    bump();
}

bool MaskPainter::loadMaskImage(const QString &localPath) {
    if (localPath.isEmpty() || !QFileInfo::exists(localPath)) return false;
    QImage loaded(localPath);
    if (loaded.isNull()) return false;
    m_mask = loaded.scaled(kMaskSize, kMaskSize, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                   .convertToFormat(QImage::Format_Grayscale8);
    m_maskMode = QStringLiteral("image");
    bump();
    return true;
}

bool MaskPainter::saveMaskPng(const QString &destPath) const {
    if (destPath.isEmpty() || m_mask.isNull()) return false;
    QDir().mkpath(QFileInfo(destPath).absolutePath());
    return m_mask.save(destPath, "PNG");
}

int MaskPainter::pixelValueAt(int x, int y) const {
    if (x < 0 || y < 0 || x >= m_mask.width() || y >= m_mask.height()) return 0;
    return m_mask.scanLine(y)[x];
}
