#pragma once

#include <QByteArray>
#include <QHash>
#include <QString>
#include <QStringList>

// Zero-extra-DLL cross-platform ZIP reader/writer backed by zlib (DEFLATE + CRC32).
// Produces standard PKZIP archives readable by Explorer, 7-Zip, Python zipfile,
// and macOS Archive Utility. Rejects zip-slip paths (absolute paths or "..").
class ZipArchive {
public:
    void clear();
    void setFile(const QString &entryPath, const QByteArray &data);
    bool removeFile(const QString &entryPath);
    bool contains(const QString &entryPath) const;
    QByteArray readFile(const QString &entryPath) const;
    QStringList listEntries() const;

    bool writeToFile(const QString &zipPath, QString *errorOut = nullptr) const;
    bool readFromFile(const QString &zipPath, QString *errorOut = nullptr);

    static QString normalizeEntryPath(const QString &raw);
    static bool isSafeEntryPath(const QString &normalized);

private:
    QHash<QString, QByteArray> m_entries;
};
