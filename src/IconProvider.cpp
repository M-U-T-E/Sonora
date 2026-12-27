#include "IconProvider.h"
#include "IconData.h"

#include <QColor>
#include <QMutexLocker>
#include <QPainter>
#include <QSvgRenderer>

namespace {
constexpr size_t kMaxCacheBytes = 2u * 1024u * 1024u; // 2 MB RAM budget
}

IconProvider::IconProvider()
    : QQuickImageProvider(QQuickImageProvider::Image) {}

void IconProvider::clearCache() {
    QMutexLocker locker(&m_cacheMutex);
    m_lru.clear();
    m_index.clear();
    m_cachedBytes = 0;
}

void IconProvider::evictIfNeeded() {
    while (m_cachedBytes > kMaxCacheBytes && !m_lru.empty()) {
        auto last = std::prev(m_lru.end());
        m_cachedBytes -= last->bytes;
        m_index.remove(last->key);
        m_lru.pop_back();
    }
}

QImage IconProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize) {
    const int w = (requestedSize.isValid() && requestedSize.width() > 0) ? requestedSize.width() : 48;
    const int h = (requestedSize.isValid() && requestedSize.height() > 0) ? requestedSize.height() : 48;
    const QString cacheKey = id + QStringLiteral("@%1x%2").arg(w).arg(h);

    {
        QMutexLocker locker(&m_cacheMutex);
        const auto found = m_index.constFind(cacheKey);
        if (found != m_index.constEnd()) {
            m_lru.splice(m_lru.begin(), m_lru, found.value());
            const QImage img = found.value()->image;
            if (size) *size = img.size();
            return img;
        }
    }

    const QStringList parts = id.split(QLatin1Char('/'));
    const QString name = parts.value(0);
    const QString rawHex = parts.value(1, QStringLiteral("f5f7fa"));

    QColor col(QLatin1Char('#') + rawHex);
    if (!col.isValid()) col = QColor(QStringLiteral("#F5F7FA"));
    const QString rgbHex = col.name(QColor::HexRgb);
    const QString alphaStr = QString::number(col.alphaF(), 'f', 3);

    const auto &bodies = iconSvgBodies();
    QString body = bodies.value(name, bodies.value(QStringLiteral("music")));
    body.replace(QStringLiteral("COLOR"), rgbHex);
    body.replace(QStringLiteral("ALPHA"), alphaStr);

    const QString svg = QStringLiteral("<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 24 24\">")
                        + body + QStringLiteral("</svg>");

    QImage img(w, h, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QSvgRenderer renderer(svg.toUtf8());
    QPainter p(&img);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    renderer.render(&p, QRectF(0, 0, w, h));
    p.end();

    const size_t entryBytes = static_cast<size_t>(std::max<qsizetype>(0, img.sizeInBytes()));
    {
        QMutexLocker locker(&m_cacheMutex);
        const auto existing = m_index.constFind(cacheKey);
        if (existing != m_index.constEnd()) {
            m_cachedBytes -= existing.value()->bytes;
            m_lru.erase(existing.value());
            m_index.remove(cacheKey);
        }
        if (entryBytes <= kMaxCacheBytes) {
            m_lru.push_front({ cacheKey, img, entryBytes });
            m_index.insert(cacheKey, m_lru.begin());
            m_cachedBytes += entryBytes;
            evictIfNeeded();
        }
    }
    if (size) *size = img.size();
    return img;
}
