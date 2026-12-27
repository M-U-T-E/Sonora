#pragma once

#include <QChar>
#include <QString>
#include <QtGlobal>

namespace TimeFormat {

inline QString format(qint64 ms, const QString &zeroLabel = QStringLiteral("0:00")) {
    if (ms <= 0) return zeroLabel;
    const qint64 totalSec = ms / 1000;
    const qint64 mins = totalSec / 60;
    const qint64 secs = totalSec % 60;
    return QStringLiteral("%1:%2").arg(mins).arg(secs, 2, 10, QChar('0'));
}

} // namespace TimeFormat
