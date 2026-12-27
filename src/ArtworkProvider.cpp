#include "ArtworkProvider.h"

#include <QDir>
#include <QFile>
#include <QImageReader>
#include <QLinearGradient>
#include <QMutexLocker>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>

namespace {
constexpr size_t kMaxCacheBytes = 12u * 1024u * 1024u; // 12 MB RAM budget (~190 list thumbnails)

QByteArray sniffImageFormat(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return {};
    const QByteArray hdr = f.read(12);
    if (hdr.size() >= 3 && static_cast<unsigned char>(hdr[0]) == 0xFF
        && static_cast<unsigned char>(hdr[1]) == 0xD8
        && static_cast<unsigned char>(hdr[2]) == 0xFF) {
        return "jpeg";
    }
    if (hdr.size() >= 8 && hdr.startsWith("\x89PNG\r\n\x1a\n")) return "png";
    if (hdr.size() >= 2 && hdr[0] == 'B' && hdr[1] == 'M') return "bmp";
    return {};
}

QImage clipToCircle(const QImage &src) {
    QImage out(src.size(), QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    QPainterPath path;
    path.addEllipse(QRectF(0, 0, src.width(), src.height()));
    p.setClipPath(path);
    p.drawImage(0, 0, src);
    p.end();
    return out;
}
}

ArtworkProvider::ArtworkProvider(const QString &artworkDir)
    : QQuickImageProvider(QQuickImageProvider::Image),
      m_artworkDir(artworkDir) {}

bool ArtworkProvider::isSafeArtworkId(const QString &id) {
    static const QRegularExpression pattern(QStringLiteral("^(playlist_)?[0-9]+$"));
    return pattern.match(id).hasMatch();
}

QImage ArtworkProvider::makeFallback(int dim) {
    QImage fallback(dim, dim, QImage::Format_ARGB32_Premultiplied);
    QPainter p(&fallback);
    p.setRenderHint(QPainter::Antialiasing);
    QLinearGradient grad(0, 0, dim, dim);
    grad.setColorAt(0.0, QColor("#1E2433"));
    grad.setColorAt(1.0, QColor("#0E1118"));
    p.fillRect(fallback.rect(), grad);
    p.end();
    return fallback;
}

void ArtworkProvider::evictIfNeeded() {
    while (m_cachedBytes > kMaxCacheBytes && !m_lru.empty()) {
        auto last = std::prev(m_lru.end());
        m_cachedBytes -= last->bytes;
        m_index.remove(last->key);
        m_lru.pop_back();
    }
}

void ArtworkProvider::clearCache() {
    QMutexLocker locker(&m_cacheMutex);
    m_lru.clear();
    m_index.clear();
    m_cachedBytes = 0;
}

void ArtworkProvider::invalidateTrack(int trackId) {
    if (trackId <= 0) return;
    const QString prefix = QString::number(trackId) + QLatin1Char('@');
    QMutexLocker locker(&m_cacheMutex);
    for (auto it = m_lru.begin(); it != m_lru.end(); ) {
        if (it->key.startsWith(prefix)) {
            m_cachedBytes -= it->bytes;
            m_index.remove(it->key);
            it = m_lru.erase(it);
        } else {
            ++it;
        }
    }
}

QImage ArtworkProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize) {
    const qsizetype qPos = id.indexOf(QLatin1Char('?'));
    const QString cleanId = (qPos >= 0) ? id.left(qPos) : id;
    const QString query = (qPos >= 0) ? id.mid(qPos + 1) : QString();
    const bool circular = query.contains(QLatin1String("circle=1"));
    const int dim = (requestedSize.isValid() && requestedSize.width() > 0) ? requestedSize.width() : 256;

    if (!isSafeArtworkId(cleanId)) {
        QImage fallback = makeFallback(dim);
        if (circular) fallback = clipToCircle(fallback);
        if (size) *size = fallback.size();
        return fallback;
    }

    const QString cacheKey = cleanId + QStringLiteral("@%1x%2%3")
                                           .arg(requestedSize.width())
                                           .arg(requestedSize.height())
                                           .arg(circular ? QStringLiteral("@c") : QString());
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

    // Pass an explicit format hint sniffed from magic bytes so QImageReader
    // never blindly probes unrelated plugins (e.g. qpdf.dll -> Qt6Pdf.dll).
    const QString path = QDir(m_artworkDir).filePath(cleanId + QStringLiteral(".jpg"));
    const QByteArray fmt = sniffImageFormat(path);
    QImage img;
    if (!fmt.isEmpty()) {
        QImageReader reader(path, fmt);
        reader.setAutoTransform(true);
        const QSize srcSize = reader.size();
        const bool hasReqSize = requestedSize.isValid() && requestedSize.width() > 0 && requestedSize.height() > 0;
        if (hasReqSize && srcSize.isValid()) {
            const QSize scaled = srcSize.scaled(requestedSize, Qt::KeepAspectRatioByExpanding);
            if (scaled.width() < srcSize.width() || scaled.height() < srcSize.height()) {
                reader.setScaledSize(scaled);
            }
        }
        img = reader.read();
        if (!img.isNull() && hasReqSize && img.size() != requestedSize) {
            img = img.scaled(requestedSize, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        }
    }

    if (!img.isNull()) {
        if (circular) img = clipToCircle(img);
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

    QImage fallback = makeFallback(dim);
    if (circular) fallback = clipToCircle(fallback);
    if (size) *size = fallback.size();
    return fallback;
}
