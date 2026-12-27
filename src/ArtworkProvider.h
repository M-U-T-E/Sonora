#pragma once

#include <QHash>
#include <QImage>
#include <QMutex>
#include <QQuickImageProvider>

#include <cstddef>
#include <list>

class ArtworkProvider : public QQuickImageProvider {
public:
    explicit ArtworkProvider(const QString &artworkDir);

    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
    void invalidateTrack(int trackId);
    void clearCache();

private:
    struct CacheEntry {
        QString key;
        QImage image;
        size_t bytes = 0;
    };

    static bool isSafeArtworkId(const QString &id);
    static QImage makeFallback(int dim);
    void evictIfNeeded(); // caller must hold m_cacheMutex

    QString m_artworkDir;
    QMutex m_cacheMutex;
    std::list<CacheEntry> m_lru; // front = most recently used
    QHash<QString, std::list<CacheEntry>::iterator> m_index;
    size_t m_cachedBytes = 0;
};
