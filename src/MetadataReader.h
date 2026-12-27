#pragma once

#include <QByteArray>
#include <QHash>
#include <QImage>
#include <QString>

struct ParsedMetadata {
    QString title;
    QString artist;
    QString album;
    qint64 durationMs = 0;
    QByteArray coverData;
    bool hasTags = false;
};

class MetadataReader {
public:
    static ParsedMetadata readFile(const QString &filePath,
                                   QHash<QString, QByteArray> *folderCoverCache = nullptr);
    static bool saveCoverImage(const QImage &image, const QString &destJpgPath);
    static QString findFolderCover(const QString &audioFilePath);

private:
    static void parseId3v2(const QString &filePath, ParsedMetadata &out);
    static void parseFlac(const QString &filePath, ParsedMetadata &out);
    static void parseWav(const QString &filePath, ParsedMetadata &out);
    static QString decodeId3Text(quint8 encoding, const QByteArray &payload);
};
