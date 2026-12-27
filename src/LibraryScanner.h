#pragma once

#include <QList>
#include <QObject>
#include <QStringList>
#include <QUrl>
#include <atomic>
#include <thread>

#include "DatabaseManager.h"

class LibraryScanner : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool scanning READ isScanning NOTIFY scanningChanged)
    Q_PROPERTY(int scannedCount READ scannedCount NOTIFY scannedCountChanged)
    Q_PROPERTY(QStringList watchFolders READ watchFolders NOTIFY watchFoldersChanged)

public:
    explicit LibraryScanner(DatabaseManager *db, QObject *parent = nullptr);
    ~LibraryScanner() override;

    bool isScanning() const { return m_scanning.load(); }
    int scannedCount() const { return m_scannedCount; }
    QStringList watchFolders() const;

    Q_INVOKABLE void addFolderFromUrl(const QUrl &folderUrl);
    Q_INVOKABLE void removeFolder(const QString &folderPath);
    Q_INVOKABLE void scanAllFolders();
    Q_INVOKABLE int importDroppedUrls(const QList<QUrl> &urls);

signals:
    void scanningChanged();
    void scannedCountChanged();
    void watchFoldersChanged();
    void libraryUpdated();

private:
    struct DiscoveredFile {
        QString filePath;
        QString title;
        QString artist;
        QString album;
        qint64 durationMs = 0;
        qint64 fileSize = 0;
        qint64 fileMtime = 0;
        QByteArray coverData;
        bool hasTags = false;
    };

    static bool isSupportedAudio(const QString &filePath);

    int applyFile(const DiscoveredFile &file);
    void applyBatch(const QVector<DiscoveredFile> &batch, int scannedSoFar);
    void scanWorker(QStringList folders, QHash<QString, FileStamp> known);
    void finishScan(int scannedSoFar, const QVector<int> &missingIds);
    void importWorker(QStringList filePaths);

    DatabaseManager *m_db;
    std::atomic<bool> m_scanning{false};
    std::atomic<bool> m_cancel{false};
    int m_scannedCount = 0;
    std::thread m_worker;
    std::thread m_importWorker;
};
