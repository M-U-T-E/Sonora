#include "StudioIcons.h"

#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPolygonF>
#include <cmath>

namespace {

void drawIconGlyph(QPainter &p, const QString &name, const QColor &col, float s) {
    QPen pen(col, std::max(1.3f, s * 0.095f), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);

    const float m = s * 0.16f;
    const float c = s * 0.5f;
    const float w = s - 2.0f * m;

    if (name == QLatin1String("play")) {
        QPainterPath path;
        path.moveTo(s * 0.30f, s * 0.22f);
        path.lineTo(s * 0.78f, c);
        path.lineTo(s * 0.30f, s * 0.78f);
        path.closeSubpath();
        p.setBrush(col);
        p.setPen(Qt::NoPen);
        p.drawPath(path);
    } else if (name == QLatin1String("pause")) {
        p.setBrush(col);
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(QRectF(s * 0.26f, s * 0.22f, s * 0.17f, s * 0.56f), 1.5, 1.5);
        p.drawRoundedRect(QRectF(s * 0.57f, s * 0.22f, s * 0.17f, s * 0.56f), 1.5, 1.5);
    } else if (name == QLatin1String("loop")) {
        p.drawRoundedRect(QRectF(m, s * 0.28f, w, s * 0.44f), s * 0.14f, s * 0.14f);
        p.drawLine(QPointF(s * 0.64f, s * 0.18f), QPointF(s * 0.75f, s * 0.28f));
        p.drawLine(QPointF(s * 0.64f, s * 0.38f), QPointF(s * 0.75f, s * 0.28f));
    } else if (name == QLatin1String("eye")) {
        QPainterPath path;
        path.moveTo(m, c);
        path.quadTo(c, s * 0.18f, s - m, c);
        path.quadTo(c, s * 0.82f, m, c);
        p.drawPath(path);
        p.setBrush(col);
        p.drawEllipse(QPointF(c, c), s * 0.10f, s * 0.10f);
    } else if (name == QLatin1String("eye-off")) {
        QPainterPath path;
        path.moveTo(m, c);
        path.quadTo(c, s * 0.20f, s - m, c);
        path.quadTo(c, s * 0.80f, m, c);
        p.drawPath(path);
        p.drawLine(QPointF(m, s - m), QPointF(s - m, m));
    } else if (name == QLatin1String("lock")) {
        p.drawRoundedRect(QRectF(s * 0.24f, s * 0.46f, s * 0.52f, s * 0.38f), 2.0, 2.0);
        QPainterPath arc;
        arc.moveTo(s * 0.34f, s * 0.46f);
        arc.lineTo(s * 0.34f, s * 0.32f);
        arc.arcTo(QRectF(s * 0.34f, s * 0.18f, s * 0.32f, s * 0.28f), 180, -180);
        arc.lineTo(s * 0.66f, s * 0.46f);
        p.drawPath(arc);
    } else if (name == QLatin1String("mask")) {
        p.drawRoundedRect(QRectF(m, m, w, w), 2.5, 2.5);
        p.setBrush(col);
        p.drawEllipse(QPointF(c, c), s * 0.17f, s * 0.17f);
    } else if (name == QLatin1String("code")) {
        p.drawLine(QPointF(s * 0.34f, s * 0.28f), QPointF(s * 0.16f, c));
        p.drawLine(QPointF(s * 0.16f, c), QPointF(s * 0.34f, s * 0.72f));
        p.drawLine(QPointF(s * 0.66f, s * 0.28f), QPointF(s * 0.84f, c));
        p.drawLine(QPointF(s * 0.84f, c), QPointF(s * 0.66f, s * 0.72f));
        p.drawLine(QPointF(s * 0.56f, s * 0.24f), QPointF(s * 0.44f, s * 0.76f));
    } else if (name == QLatin1String("undo")) {
        p.drawLine(QPointF(s * 0.24f, s * 0.40f), QPointF(s * 0.40f, s * 0.24f));
        p.drawLine(QPointF(s * 0.24f, s * 0.40f), QPointF(s * 0.40f, s * 0.56f));
        QPainterPath path;
        path.moveTo(s * 0.24f, s * 0.40f);
        path.lineTo(s * 0.62f, s * 0.40f);
        path.quadTo(s * 0.82f, s * 0.40f, s * 0.82f, s * 0.60f);
        path.quadTo(s * 0.82f, s * 0.78f, s * 0.60f, s * 0.78f);
        p.drawPath(path);
    } else if (name == QLatin1String("redo")) {
        p.drawLine(QPointF(s * 0.76f, s * 0.40f), QPointF(s * 0.60f, s * 0.24f));
        p.drawLine(QPointF(s * 0.76f, s * 0.40f), QPointF(s * 0.60f, s * 0.56f));
        QPainterPath path;
        path.moveTo(s * 0.76f, s * 0.40f);
        path.lineTo(s * 0.38f, s * 0.40f);
        path.quadTo(s * 0.18f, s * 0.40f, s * 0.18f, s * 0.60f);
        path.quadTo(s * 0.18f, s * 0.78f, s * 0.40f, s * 0.78f);
        p.drawPath(path);
    } else if (name == QLatin1String("plus")) {
        p.drawLine(QPointF(c, s * 0.22f), QPointF(c, s * 0.78f));
        p.drawLine(QPointF(s * 0.22f, c), QPointF(s * 0.78f, c));
    } else if (name == QLatin1String("minus")) {
        p.drawLine(QPointF(s * 0.22f, c), QPointF(s * 0.78f, c));
    } else if (name == QLatin1String("trash")) {
        p.drawLine(QPointF(s * 0.20f, s * 0.30f), QPointF(s * 0.80f, s * 0.30f));
        p.drawLine(QPointF(s * 0.38f, s * 0.20f), QPointF(s * 0.62f, s * 0.20f));
        p.drawRoundedRect(QRectF(s * 0.28f, s * 0.30f, s * 0.44f, s * 0.52f), 1.8, 1.8);
        p.drawLine(QPointF(s * 0.43f, s * 0.44f), QPointF(s * 0.43f, s * 0.68f));
        p.drawLine(QPointF(s * 0.57f, s * 0.44f), QPointF(s * 0.57f, s * 0.68f));
    } else if (name == QLatin1String("save")) {
        p.drawRoundedRect(QRectF(m, m, w, w), 2.0, 2.0);
        p.drawRect(QRectF(s * 0.30f, m, s * 0.38f, s * 0.24f));
        p.drawRect(QRectF(s * 0.28f, s * 0.56f, s * 0.44f, s * 0.28f));
    } else if (name == QLatin1String("folder")) {
        QPainterPath path;
        path.moveTo(m, s * 0.28f);
        path.lineTo(s * 0.42f, s * 0.28f);
        path.lineTo(s * 0.50f, s * 0.38f);
        path.lineTo(s - m, s * 0.38f);
        path.lineTo(s - m, s * 0.78f);
        path.lineTo(m, s * 0.78f);
        path.closeSubpath();
        p.drawPath(path);
    } else if (name == QLatin1String("new")) {
        QPainterPath path;
        path.moveTo(s * 0.24f, m);
        path.lineTo(s * 0.60f, m);
        path.lineTo(s * 0.76f, s * 0.32f);
        path.lineTo(s * 0.76f, s - m);
        path.lineTo(s * 0.24f, s - m);
        path.closeSubpath();
        p.drawPath(path);
        p.drawLine(QPointF(c, s * 0.46f), QPointF(c, s * 0.68f));
        p.drawLine(QPointF(s * 0.39f, s * 0.57f), QPointF(s * 0.61f, s * 0.57f));
    } else if (name == QLatin1String("detach")) {
        p.drawRoundedRect(QRectF(m, s * 0.30f, s * 0.50f, s * 0.50f), 1.8, 1.8);
        p.drawLine(QPointF(s * 0.48f, s * 0.52f), QPointF(s * 0.82f, s * 0.18f));
        p.drawLine(QPointF(s * 0.58f, s * 0.18f), QPointF(s * 0.82f, s * 0.18f));
        p.drawLine(QPointF(s * 0.82f, s * 0.18f), QPointF(s * 0.82f, s * 0.42f));
    } else if (name == QLatin1String("fullscreen")) {
        const float l = s * 0.22f;
        p.drawLine(QPointF(m, m + l), QPointF(m, m));
        p.drawLine(QPointF(m, m), QPointF(m + l, m));
        p.drawLine(QPointF(s - m - l, m), QPointF(s - m, m));
        p.drawLine(QPointF(s - m, m), QPointF(s - m, m + l));
        p.drawLine(QPointF(m, s - m - l), QPointF(m, s - m));
        p.drawLine(QPointF(m, s - m), QPointF(m + l, s - m));
        p.drawLine(QPointF(s - m - l, s - m), QPointF(s - m, s - m));
        p.drawLine(QPointF(s - m, s - m - l), QPointF(s - m, s - m));
    } else if (name == QLatin1String("grid")) {
        p.drawRoundedRect(QRectF(m, m, w, w), 1.2, 1.2);
        p.drawLine(QPointF(c, m), QPointF(c, s - m));
        p.drawLine(QPointF(m, c), QPointF(s - m, c));
    } else if (name == QLatin1String("layers")) {
        QPolygonF top;
        top << QPointF(c, s * 0.20f) << QPointF(s * 0.84f, s * 0.36f)
            << QPointF(c, s * 0.52f) << QPointF(s * 0.16f, s * 0.36f);
        p.drawPolygon(top);
        p.drawLine(QPointF(s * 0.18f, s * 0.53f), QPointF(c, s * 0.68f));
        p.drawLine(QPointF(c, s * 0.68f), QPointF(s * 0.82f, s * 0.53f));
        p.drawLine(QPointF(s * 0.18f, s * 0.68f), QPointF(c, s * 0.83f));
        p.drawLine(QPointF(c, s * 0.83f), QPointF(s * 0.82f, s * 0.68f));
    } else if (name == QLatin1String("cube")) {
        QPolygonF hex;
        hex << QPointF(c, s * 0.15f) << QPointF(s * 0.82f, s * 0.33f) << QPointF(s * 0.82f, s * 0.67f)
            << QPointF(c, s * 0.85f) << QPointF(s * 0.18f, s * 0.67f) << QPointF(s * 0.18f, s * 0.33f);
        p.drawPolygon(hex);
        p.drawLine(QPointF(c, c), QPointF(s * 0.82f, s * 0.33f));
        p.drawLine(QPointF(c, c), QPointF(s * 0.18f, s * 0.33f));
        p.drawLine(QPointF(c, c), QPointF(c, s * 0.85f));
    } else if (name == QLatin1String("sparkle")) {
        QPainterPath star;
        star.moveTo(c, s * 0.14f);
        star.quadTo(c, c, s * 0.86f, c);
        star.quadTo(c, c, c, s * 0.86f);
        star.quadTo(c, c, s * 0.14f, c);
        star.quadTo(c, c, c, s * 0.14f);
        p.setBrush(col);
        p.drawPath(star);
    } else if (name == QLatin1String("sliders")) {
        p.drawLine(QPointF(s * 0.25f, m), QPointF(s * 0.25f, s - m));
        p.drawLine(QPointF(c, m), QPointF(c, s - m));
        p.drawLine(QPointF(s * 0.75f, m), QPointF(s * 0.75f, s - m));
        p.setBrush(col);
        p.drawEllipse(QPointF(s * 0.25f, s * 0.38f), s * 0.08f, s * 0.08f);
        p.drawEllipse(QPointF(c, s * 0.64f), s * 0.08f, s * 0.08f);
        p.drawEllipse(QPointF(s * 0.75f, s * 0.44f), s * 0.08f, s * 0.08f);
    } else if (name == QLatin1String("star")) {
        QPolygonF poly;
        for (int i = 0; i < 10; ++i) {
            const double ang = -1.5707963 + i * 0.6283185;
            const double rad = (i % 2 == 0) ? (s * 0.36) : (s * 0.16);
            poly << QPointF(c + std::cos(ang) * rad, c + std::sin(ang) * rad);
        }
        p.setBrush(col);
        p.drawPolygon(poly);
    } else if (name == QLatin1String("star-outline")) {
        QPolygonF poly;
        for (int i = 0; i < 10; ++i) {
            const double ang = -1.5707963 + i * 0.6283185;
            const double rad = (i % 2 == 0) ? (s * 0.36) : (s * 0.16);
            poly << QPointF(c + std::cos(ang) * rad, c + std::sin(ang) * rad);
        }
        p.drawPolygon(poly);
    } else if (name == QLatin1String("upload")) {
        p.drawLine(QPointF(c, s * 0.68f), QPointF(c, s * 0.22f));
        p.drawLine(QPointF(s * 0.32f, s * 0.40f), QPointF(c, s * 0.22f));
        p.drawLine(QPointF(s * 0.68f, s * 0.40f), QPointF(c, s * 0.22f));
        p.drawLine(QPointF(s * 0.22f, s * 0.80f), QPointF(s * 0.78f, s * 0.80f));
    } else if (name == QLatin1String("brush")) {
        p.drawLine(QPointF(s * 0.30f, s * 0.70f), QPointF(s * 0.78f, s * 0.22f));
        p.setBrush(col);
        p.drawEllipse(QPointF(s * 0.26f, s * 0.74f), s * 0.10f, s * 0.10f);
    } else if (name == QLatin1String("eraser")) {
        p.save();
        p.translate(c, c);
        p.rotate(-35.0);
        p.drawRoundedRect(QRectF(-s * 0.24f, -s * 0.14f, s * 0.48f, s * 0.28f), 2.0, 2.0);
        p.drawLine(QPointF(0, -s * 0.14f), QPointF(0, s * 0.14f));
        p.restore();
    } else if (name == QLatin1String("search")) {
        p.drawEllipse(QPointF(s * 0.44f, s * 0.44f), s * 0.22f, s * 0.22f);
        p.drawLine(QPointF(s * 0.60f, s * 0.60f), QPointF(s * 0.82f, s * 0.82f));
    } else if (name == QLatin1String("reset")) {
        p.drawArc(QRectF(m, m, w, w), 45 * 16, 280 * 16);
        p.drawLine(QPointF(s * 0.72f, s * 0.20f), QPointF(s * 0.82f, s * 0.36f));
        p.drawLine(QPointF(s * 0.64f, s * 0.36f), QPointF(s * 0.82f, s * 0.36f));
    } else if (name == QLatin1String("audio")) {
        p.drawLine(QPointF(s * 0.22f, s * 0.45f), QPointF(s * 0.22f, s * 0.65f));
        p.drawLine(QPointF(s * 0.40f, s * 0.24f), QPointF(s * 0.40f, s * 0.80f));
        p.drawLine(QPointF(s * 0.58f, s * 0.36f), QPointF(s * 0.58f, s * 0.72f));
        p.drawLine(QPointF(s * 0.76f, s * 0.28f), QPointF(s * 0.76f, s * 0.76f));
    } else if (name == QLatin1String("image")) {
        p.drawRoundedRect(QRectF(m, s * 0.22f, w, s * 0.56f), 1.8, 1.8);
        p.drawEllipse(QPointF(s * 0.36f, s * 0.40f), s * 0.06f, s * 0.06f);
        p.drawLine(QPointF(s * 0.20f, s * 0.70f), QPointF(s * 0.46f, s * 0.50f));
        p.drawLine(QPointF(s * 0.46f, s * 0.50f), QPointF(s * 0.62f, s * 0.62f));
        p.drawLine(QPointF(s * 0.62f, s * 0.62f), QPointF(s * 0.80f, s * 0.45f));
    } else if (name == QLatin1String("pin")) {
        p.drawLine(QPointF(s * 0.32f, s * 0.24f), QPointF(s * 0.68f, s * 0.24f));
        p.drawLine(QPointF(s * 0.36f, s * 0.24f), QPointF(s * 0.36f, s * 0.52f));
        p.drawLine(QPointF(s * 0.64f, s * 0.24f), QPointF(s * 0.64f, s * 0.52f));
        p.drawLine(QPointF(s * 0.24f, s * 0.52f), QPointF(s * 0.76f, s * 0.52f));
        p.drawLine(QPointF(c, s * 0.52f), QPointF(c, s * 0.84f));
    } else if (name == QLatin1String("dup")) {
        p.drawRoundedRect(QRectF(s * 0.30f, s * 0.18f, s * 0.52f, s * 0.52f), 1.5, 1.5);
        p.drawRoundedRect(QRectF(s * 0.18f, s * 0.30f, s * 0.52f, s * 0.52f), 1.5, 1.5);
    } else if (name == QLatin1String("up")) {
        p.drawLine(QPointF(s * 0.24f, s * 0.62f), QPointF(c, s * 0.34f));
        p.drawLine(QPointF(c, s * 0.34f), QPointF(s * 0.76f, s * 0.62f));
    } else if (name == QLatin1String("down")) {
        p.drawLine(QPointF(s * 0.24f, s * 0.38f), QPointF(c, s * 0.66f));
        p.drawLine(QPointF(c, s * 0.66f), QPointF(s * 0.76f, s * 0.38f));
    } else if (name == QLatin1String("mutate")) {
        p.drawRoundedRect(QRectF(m, m, w, w), 2.5, 2.5);
        p.setBrush(col);
        p.drawEllipse(QPointF(s * 0.35f, s * 0.35f), s * 0.06f, s * 0.06f);
        p.drawEllipse(QPointF(c, c), s * 0.06f, s * 0.06f);
        p.drawEllipse(QPointF(s * 0.65f, s * 0.65f), s * 0.06f, s * 0.06f);
    } else if (name == QLatin1String("bolt")) {
        QPolygonF z;
        z << QPointF(s * 0.56f, s * 0.14f) << QPointF(s * 0.26f, s * 0.54f) << QPointF(s * 0.50f, s * 0.54f)
          << QPointF(s * 0.42f, s * 0.86f) << QPointF(s * 0.74f, s * 0.44f) << QPointF(s * 0.50f, s * 0.44f);
        p.setBrush(col);
        p.setPen(Qt::NoPen);
        p.drawPolygon(z);
    } else if (name == QLatin1String("warn")) {
        QPolygonF tri;
        tri << QPointF(c, s * 0.16f) << QPointF(s * 0.86f, s * 0.82f) << QPointF(s * 0.14f, s * 0.82f);
        p.drawPolygon(tri);
        p.drawLine(QPointF(c, s * 0.40f), QPointF(c, s * 0.60f));
        p.setBrush(col);
        p.drawEllipse(QPointF(c, s * 0.70f), s * 0.04f, s * 0.04f);
    } else if (name == QLatin1String("error")) {
        p.drawEllipse(QPointF(c, c), s * 0.34f, s * 0.34f);
        p.drawLine(QPointF(s * 0.36f, s * 0.36f), QPointF(s * 0.64f, s * 0.64f));
        p.drawLine(QPointF(s * 0.64f, s * 0.36f), QPointF(s * 0.36f, s * 0.64f));
    } else if (name == QLatin1String("info")) {
        p.drawEllipse(QPointF(c, c), s * 0.34f, s * 0.34f);
        p.drawLine(QPointF(c, s * 0.46f), QPointF(c, s * 0.70f));
        p.setBrush(col);
        p.drawEllipse(QPointF(c, s * 0.32f), s * 0.04f, s * 0.04f);
    } else if (name == QLatin1String("check")) {
        p.drawLine(QPointF(s * 0.22f, c), QPointF(s * 0.42f, s * 0.72f));
        p.drawLine(QPointF(s * 0.42f, s * 0.72f), QPointF(s * 0.80f, s * 0.28f));
    } else if (name == QLatin1String("clock")) {
        p.drawEllipse(QPointF(c, c), s * 0.34f, s * 0.34f);
        p.drawLine(QPointF(c, c), QPointF(c, s * 0.28f));
        p.drawLine(QPointF(c, c), QPointF(s * 0.68f, s * 0.56f));
    } else if (name == QLatin1String("clear")) {
        p.drawLine(QPointF(s * 0.24f, s * 0.24f), QPointF(s * 0.76f, s * 0.76f));
        p.drawLine(QPointF(s * 0.76f, s * 0.24f), QPointF(s * 0.24f, s * 0.76f));
    } else if (name == QLatin1String("camera")) {
        p.drawRoundedRect(QRectF(m, s * 0.28f, s * 0.46f, s * 0.44f), 2.0, 2.0);
        QPolygonF lens;
        lens << QPointF(s * 0.62f, s * 0.42f) << QPointF(s * 0.86f, s * 0.30f)
             << QPointF(s * 0.86f, s * 0.70f) << QPointF(s * 0.62f, s * 0.58f);
        p.drawPolygon(lens);
    } else if (name == QLatin1String("font")) {
        p.drawLine(QPointF(s * 0.26f, s * 0.78f), QPointF(c, s * 0.22f));
        p.drawLine(QPointF(c, s * 0.22f), QPointF(s * 0.74f, s * 0.78f));
        p.drawLine(QPointF(s * 0.36f, s * 0.58f), QPointF(s * 0.64f, s * 0.58f));
    } else {
        p.drawEllipse(QPointF(c, c), s * 0.28f, s * 0.28f);
    }
}

} // namespace

namespace StudioIcons {

QIcon get(const QString &name, const QColor &color, int size) {
    QIcon icon;
    for (const int dpr : { 1, 2 }) {
        QPixmap pm(size * dpr, size * dpr);
        pm.fill(Qt::transparent);
        pm.setDevicePixelRatio(dpr);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing, true);
        drawIconGlyph(p, name, color, static_cast<float>(size));
        p.end();
        icon.addPixmap(pm);
    }
    return icon;
}

QIcon appLogo(int size) {
    QIcon icon;
    for (const int dpr : { 1, 2 }) {
        QPixmap pm(size * dpr, size * dpr);
        pm.fill(Qt::transparent);
        pm.setDevicePixelRatio(dpr);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing, true);
        const float s = static_cast<float>(size);
        QLinearGradient grad(0, 0, s, s);
        grad.setColorAt(0.0, QColor(QStringLiteral("#00e5ff")));
        grad.setColorAt(0.55, QColor(QStringLiteral("#7c5cff")));
        grad.setColorAt(1.0, QColor(QStringLiteral("#ff2a85")));
        p.setPen(Qt::NoPen);
        p.setBrush(grad);
        p.drawRoundedRect(QRectF(1, 1, s - 2, s - 2), s * 0.26f, s * 0.26f);

        p.setBrush(QColor(QStringLiteral("#0d0f14")));
        p.drawRoundedRect(QRectF(s * 0.14f, s * 0.14f, s * 0.72f, s * 0.72f), s * 0.18f, s * 0.18f);

        p.setBrush(grad);
        p.drawRoundedRect(QRectF(s * 0.26f, s * 0.44f, s * 0.10f, s * 0.26f), 1.5, 1.5);
        p.drawRoundedRect(QRectF(s * 0.45f, s * 0.27f, s * 0.10f, s * 0.46f), 1.5, 1.5);
        p.drawRoundedRect(QRectF(s * 0.64f, s * 0.36f, s * 0.10f, s * 0.36f), 1.5, 1.5);
        p.end();
        icon.addPixmap(pm);
    }
    return icon;
}

} // namespace StudioIcons
