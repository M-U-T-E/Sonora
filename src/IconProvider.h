#pragma once

#include <QHash>
#include <QImage>
#include <QMutex>
#include <QQuickImageProvider>

#include <cstddef>
#include <list>

class IconProvider : public QQuickImageProvider {
public:
    IconProvider();

    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
    void clearCache();

private:
    struct CacheEntry {
        QString key;
        QImage image;
        size_t bytes = 0;
    };

    void evictIfNeeded(); // caller must hold m_cacheMutex

    QMutex m_cacheMutex;
    std::list<CacheEntry> m_lru; // front = most recently used
    QHash<QString, std::list<CacheEntry>::iterator> m_index;
    size_t m_cachedBytes = 0;
};
