#pragma once

#include <QColor>
#include <QIcon>
#include <QString>

namespace StudioIcons {

// Crisp HiDPI procedural vector icons drawn with QPainter (zero external PNG/SVG bloat).
QIcon get(const QString &name, const QColor &color = QColor(QStringLiteral("#cbd5e1")), int size = 18);

QIcon appLogo(int size = 24);

} // namespace StudioIcons
