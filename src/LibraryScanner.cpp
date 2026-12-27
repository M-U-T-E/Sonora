#include "LibraryScanner.h"
#include "MetadataReader.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QMetaObject>
#include <QSet>

namespace {
constexpr int kBatchSize = 8;
} // namespace

LibraryScanner::LibraryScanner(DatabaseManager *db, QObject *parent)
    : QObject(parent), m_db(db) {}

LibraryScanner::~LibraryScanner() {
    m_cancel.store(true);
    if (m_worker.joinable()) m_worker.join();
    if (m_importWorker.joinable()) m_importWorker.join();
}

bool LibraryScanner::isSupportedAudio(const QString &filePath) {
    static const QSet<QString> audioExts = {
        "mp3", "flac", "wav", "ogg", "m4a", "aac", "opus", "wma", "aiff"
    };
    return audioExts.contains(QFileInfo(filePath).suffix().toLower());
}

QStringList LibraryScanner::watchFolders() const {
    return m_db->getWatchFolders();
}

void LibraryScanner::addFolderFromUrl(const QUrl &folderUrl) {
    const QString localPath = folderUrl.isLocalFile() ? folderUrl.toLocalFile() : folderUrl.toString();
    if (localPath.isEmpty() || !QDir(localPath).exists()) return;

    if (m_db->addWatchFolder(localPath)) {
        emit watchFoldersChanged();
        scanAllFolders();
    }
}

void LibraryScanner::removeFolder(const QString &folderPath) {
    if (m_db->removeWatchFolder(folderPath)) {
        emit watchFoldersChanged();
        scanAllFolders();
    }
}

int LibraryScanner::applyFile(const DiscoveredFile &file) {
    const int id = m_db->upsertTrack(file.filePath, file.title, file.artist, file.album,
                                     file.durationMs, file.fileSize, file.fileMtime);
    if (id <= 0) return -1;
    if (file.hasTags || file.durationMs > 0) {
        m_db->updateTrackMetadata(id, file.title, file.artist, file.album, file.durationMs);
    }
    m_db->updateFileStamp(id, file.fileSize, file.fileMtime);
    if (!file.coverData.isEmpty() && !m_db->hasArtwork(id)) {
        m_db->saveTrackArtwork(id, file.coverData);
    }
    return id;
}

int LibraryScanner::importDroppedUrls(const QList<QUrl> &urls) {
    int firstImportedTrackId = -1;
    bool folderAdded = false;
    QStringList deferredFiles;

    for (const QUrl &url : urls) {
        if (!url.isLocalFile()) continue;
        const QFileInfo fi(url.toLocalFile());
        if (!fi.exists()) continue;

        if (fi.isDir()) {
            if (m_db->addWatchFolder(fi.absoluteFilePath())) folderAdded = true;
            continue;
        }
        if (!fi.isFile() || !isSupportedAudio(fi.absoluteFilePath())) continue;

        const QString absPath = fi.absoluteFilePath();
        // Import only the first file synchronously so drop-to-play starts immediately;
        // parse and import all remaining files on a background thread.
        if (firstImportedTrackId < 0) {
            const ParsedMetadata meta = MetadataReader::readFile(absPath);
            DiscoveredFile file;
            file.filePath = absPath;
            file.title = meta.title;
            file.artist = meta.artist;
            file.album = meta.album;
            file.durationMs = meta.durationMs;
            file.fileSize = fi.size();
            file.fileMtime = fi.lastModified().toMSecsSinceEpoch();
            file.coverData = meta.coverData;
            file.hasTags = meta.hasTags;
            const int id = applyFile(file);
            if (id > 0) firstImportedTrackId = id;
        } else {
            deferredFiles.append(absPath);
        }
    }

    if (!deferredFiles.isEmpty()) {
        if (m_importWorker.joinable()) m_importWorker.join();
        m_importWorker = std::thread(&LibraryScanner::importWorker, this, std::move(deferredFiles));
    }

    if (folderAdded) {
        emit watchFoldersChanged();
        scanAllFolders();
    }
    if (firstImportedTrackId > 0) emit libraryUpdated();
    return firstImportedTrackId;
}

void LibraryScanner::importWorker(QStringList filePaths) {
    QHash<QString, QByteArray> localFolderCovers;
    QVector<DiscoveredFile> batch;
    batch.reserve(filePaths.size());

    for (const QString &absPath : std::as_const(filePaths)) {
        if (m_cancel.load()) break;
        const QFileInfo fi(absPath);
        if (!fi.exists()) continue;

        const ParsedMetadata meta = MetadataReader::readFile(absPath, &localFolderCovers);
        DiscoveredFile df;
        df.filePath = absPath;
        df.title = meta.title;
        df.artist = meta.artist;
        df.album = meta.album;
        df.durationMs = meta.durationMs;
        df.fileSize = fi.size();
        df.fileMtime = fi.lastModified().toMSecsSinceEpoch();
        df.coverData = meta.coverData;
        df.hasTags = meta.hasTags;
        batch.push_back(std::move(df));
    }

    if (!batch.isEmpty()) {
        QMetaObject::invokeMethod(this, [this, outgoing = std::move(batch)]() {
            const bool inTx = m_db->beginTransaction();
            for (const DiscoveredFile &file : outgoing) applyFile(file);
            if (inTx) {
                if (!m_db->commitTransaction()) m_db->rollbackTransaction();
            }
            emit libraryUpdated();
        }, Qt::QueuedConnection);
    }
}

void LibraryScanner::scanAllFolders() {
    bool expected = false;
    if (!m_scanning.compare_exchange_strong(expected, true)) return;
    if (m_worker.joinable()) m_worker.join();

    m_cancel.store(false);
    m_scannedCount = 0;
    emit scannedCountChanged();
    emit scanningChanged();

    QStringList folders = m_db->getWatchFolders();
    QHash<QString, FileStamp> known = m_db->fetchStoredFiles();
    m_worker = std::thread(&LibraryScanner::scanWorker, this, std::move(folders), std::move(known));
}

void LibraryScanner::scanWorker(QStringList folders, QHash<QString, FileStamp> known) {
    int scanned = 0;
    QVector<DiscoveredFile> batch;
    batch.reserve(kBatchSize);
    QHash<QString, QByteArray> localFolderCovers;

    auto flushBatch = [this, &batch, &scanned]() {
        if (batch.isEmpty()) return;
        QVector<DiscoveredFile> outgoing = std::move(batch);
        batch = QVector<DiscoveredFile>();
        batch.reserve(kBatchSize);
        const int snapshot = scanned;
        QMetaObject::invokeMethod(this, [this, outgoing = std::move(outgoing), snapshot]() {
            applyBatch(outgoing, snapshot);
        }, Qt::QueuedConnection);
    };

    for (const QString &folder : folders) {
        if (m_cancel.load()) break;
        if (!QDir(folder).exists()) continue;
        QDirIterator it(folder, QDir::Files | QDir::Readable, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            if (m_cancel.load()) break;
            const QString path = it.next();
            if (!isSupportedAudio(path)) continue;

            const QFileInfo fi(path);
            const QString absPath = fi.absoluteFilePath();
            const qint64 size = fi.size();
            const qint64 mtime = fi.lastModified().toMSecsSinceEpoch();
            ++scanned;

            // Incremental scan: unchanged files skip tag parsing and cover reads entirely.
            const auto knownIt = known.constFind(absPath);
            if (knownIt != known.constEnd() && knownIt->size == size && knownIt->mtime == mtime && size > 0) {
                continue;
            }

            const ParsedMetadata meta = MetadataReader::readFile(absPath, &localFolderCovers);
            DiscoveredFile df;
            df.filePath = absPath;
            df.title = meta.title;
            df.artist = meta.artist;
            df.album = meta.album;
            df.durationMs = meta.durationMs;
            df.fileSize = size;
            df.fileMtime = mtime;
            df.coverData = meta.coverData;
            df.hasTags = meta.hasTags;
            batch.push_back(std::move(df));

            if (batch.size() >= kBatchSize) flushBatch();
        }
    }
    flushBatch();

    // Check for deleted/missing files on the worker thread so the GUI thread
    // never stalls on thousands of filesystem stat() calls.
    QVector<int> missingIds;
    if (!m_cancel.load()) {
        for (auto it = known.constBegin(); it != known.constEnd(); ++it) {
            if (m_cancel.load()) break;
            if (!QFileInfo::exists(it.key())) missingIds.push_back(it.value().trackId);
        }
    }

    const int totalScanned = scanned;
    QMetaObject::invokeMethod(this, [this, totalScanned, missingIds = std::move(missingIds)]() {
        finishScan(totalScanned, missingIds);
    }, Qt::QueuedConnection);
}

void LibraryScanner::applyBatch(const QVector<DiscoveredFile> &batch, int scannedSoFar) {
    const bool inTx = m_db->beginTransaction();
    for (const DiscoveredFile &file : batch) applyFile(file);
    if (inTx) {
        if (!m_db->commitTransaction()) m_db->rollbackTransaction();
    }
    m_scannedCount = scannedSoFar;
    emit scannedCountChanged();
}

void LibraryScanner::finishScan(int scannedSoFar, const QVector<int> &missingIds) {
    if (m_worker.joinable()) m_worker.join();
    m_db->deleteTracksByIds(missingIds);
    m_scannedCount = scannedSoFar;
    m_scanning.store(false);
    emit scannedCountChanged();
    emit scanningChanged();
    emit libraryUpdated();
}
