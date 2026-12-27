#include "MetadataReader.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QStringDecoder>
#include <QtEndian>

namespace {
constexpr qsizetype kMaxFolderCoverBytes = 4 * 1024 * 1024;
constexpr qsizetype kMaxFolderCoverCacheEntries = 64;

quint32 readSynchsafe32(const unsigned char *b) {
    return ((static_cast<quint32>(b[0]) & 0x7Fu) << 21)
         | ((static_cast<quint32>(b[1]) & 0x7Fu) << 14)
         | ((static_cast<quint32>(b[2]) & 0x7Fu) << 7)
         |  (static_cast<quint32>(b[3]) & 0x7Fu);
}

quint32 readBE32(const unsigned char *b) {
    return (static_cast<quint32>(b[0]) << 24)
         | (static_cast<quint32>(b[1]) << 16)
         | (static_cast<quint32>(b[2]) << 8)
         |  static_cast<quint32>(b[3]);
}

quint32 readLE32(const unsigned char *b) {
    return  static_cast<quint32>(b[0])
         | (static_cast<quint32>(b[1]) << 8)
         | (static_cast<quint32>(b[2]) << 16)
         | (static_cast<quint32>(b[3]) << 24);
}
} // namespace

ParsedMetadata MetadataReader::readFile(const QString &filePath,
                                        QHash<QString, QByteArray> *folderCoverCache) {
    ParsedMetadata meta;
    const QFileInfo fi(filePath);
    const QString ext = fi.suffix().toLower();

    if (ext == "mp3") {
        parseId3v2(filePath, meta);
    } else if (ext == "flac") {
        parseFlac(filePath, meta);
    } else if (ext == "wav") {
        parseWav(filePath, meta);
    }

    // Fallback cover art from folder (cover.jpg, folder.jpg, etc.).
    // Uses a caller-scoped cache during batch scans so memory is freed immediately
    // when the scan finishes instead of staying pinned for the app lifetime.
    if (meta.coverData.isEmpty()) {
        const QString folderPath = fi.absolutePath();
        if (folderCoverCache) {
            auto cacheIt = folderCoverCache->constFind(folderPath);
            if (cacheIt == folderCoverCache->constEnd()) {
                QByteArray bytes;
                const QString folderArt = findFolderCover(filePath);
                if (!folderArt.isEmpty()) {
                    QFile f(folderArt);
                    if (f.open(QIODevice::ReadOnly)) bytes = f.read(kMaxFolderCoverBytes);
                }
                if (folderCoverCache->size() >= kMaxFolderCoverCacheEntries) {
                    folderCoverCache->clear();
                }
                cacheIt = folderCoverCache->insert(folderPath, bytes);
            }
            meta.coverData = cacheIt.value();
        } else {
            const QString folderArt = findFolderCover(filePath);
            if (!folderArt.isEmpty()) {
                QFile f(folderArt);
                if (f.open(QIODevice::ReadOnly)) meta.coverData = f.read(kMaxFolderCoverBytes);
            }
        }
    }

    // Fallback filename parsing when tags are absent
    if (meta.title.isEmpty()) {
        const QString base = fi.completeBaseName();
        const qsizetype dashIdx = base.indexOf(" - ");
        if (dashIdx > 0) {
            if (meta.artist.isEmpty()) {
                meta.artist = base.left(dashIdx).trimmed();
            }
            meta.title = base.mid(dashIdx + 3).trimmed();
        } else {
            meta.title = base.trimmed();
        }
    }
    if (meta.artist.isEmpty()) {
        meta.artist = "Unknown Artist";
    }
    if (meta.album.isEmpty()) {
        const QString parentDir = fi.dir().dirName();
        meta.album = parentDir.isEmpty() ? "Local Library" : parentDir;
    }

    return meta;
}

QString MetadataReader::decodeId3Text(quint8 encoding, const QByteArray &payload) {
    if (payload.isEmpty()) return {};

    QString out;
    if (encoding == 0) {
        out = QString::fromLatin1(payload);
    } else if (encoding == 1) {
        QStringDecoder dec(QStringDecoder::Utf16);
        out = dec.decode(payload);
    } else if (encoding == 2) {
        QStringDecoder dec(QStringDecoder::Utf16BE);
        out = dec.decode(payload);
    } else {
        out = QString::fromUtf8(payload);
    }

    // Strip embedded null terminators
    const qsizetype nulIdx = out.indexOf(QChar('\0'));
    if (nulIdx >= 0) {
        out = out.left(nulIdx);
    }
    return out.trimmed();
}

void MetadataReader::parseId3v2(const QString &filePath, ParsedMetadata &out) {
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) return;

    const QByteArray header = f.read(10);
    if (header.size() < 10 || !header.startsWith("ID3")) return;

    const quint8 majorVer = static_cast<quint8>(header[3]);
    if (majorVer != 3 && majorVer != 4) return;

    const quint8 flags = static_cast<quint8>(header[5]);
    const quint32 tagSize = readSynchsafe32(reinterpret_cast<const unsigned char *>(header.constData() + 6));
    if (tagSize == 0 || tagSize > 16u * 1024u * 1024u) return;

    const QByteArray data = f.read(static_cast<qint64>(tagSize));
    if (data.size() < 10) return;

    qsizetype pos = 0;
    // Skip extended header if present
    if (flags & 0x40) {
        if (pos + 4 > data.size()) return;
        const quint32 extSize = (majorVer == 4)
            ? readSynchsafe32(reinterpret_cast<const unsigned char *>(data.constData() + pos))
            : readBE32(reinterpret_cast<const unsigned char *>(data.constData() + pos)) + 4;
        pos += static_cast<qsizetype>(extSize);
    }

    while (pos + 10 <= data.size()) {
        if (data[pos] == '\0') break;

        const QByteArray frameId = data.mid(pos, 4);
        const quint32 frameSize = (majorVer == 4)
            ? readSynchsafe32(reinterpret_cast<const unsigned char *>(data.constData() + pos + 4))
            : readBE32(reinterpret_cast<const unsigned char *>(data.constData() + pos + 4));

        pos += 10;
        if (frameSize == 0 || pos + static_cast<qsizetype>(frameSize) > data.size()) break;

        const QByteArray payload = data.mid(pos, static_cast<qsizetype>(frameSize));
        pos += static_cast<qsizetype>(frameSize);

        if ((frameId == "TIT2" || frameId == "TPE1" || frameId == "TALB") && payload.size() >= 2) {
            const quint8 enc = static_cast<quint8>(payload[0]);
            const QString text = decodeId3Text(enc, payload.mid(1));
            if (!text.isEmpty()) {
                out.hasTags = true;
                if (frameId == "TIT2") out.title = text;
                else if (frameId == "TPE1") out.artist = text;
                else if (frameId == "TALB") out.album = text;
            }
        } else if (frameId == "APIC" && out.coverData.isEmpty() && payload.size() > 16) {
            const quint8 enc = static_cast<quint8>(payload[0]);
            qsizetype p = 1;
            // Skip MIME string (null-terminated)
            const qsizetype mimeEnd = payload.indexOf('\0', p);
            if (mimeEnd < 0 || mimeEnd + 2 >= payload.size()) continue;
            p = mimeEnd + 1;
            // Skip picture type byte
            p += 1;
            // Skip description string (1-byte or 2-byte null terminator depending on encoding)
            if (enc == 1 || enc == 2) {
                while (p + 1 < payload.size()) {
                    if (payload[p] == '\0' && payload[p + 1] == '\0') {
                        p += 2;
                        break;
                    }
                    p += 2;
                }
            } else {
                const qsizetype descEnd = payload.indexOf('\0', p);
                if (descEnd < 0) continue;
                p = descEnd + 1;
            }
            if (p < payload.size()) {
                out.coverData = payload.mid(p);
            }
        }
    }
}

void MetadataReader::parseFlac(const QString &filePath, ParsedMetadata &out) {
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) return;

    if (f.read(4) != "fLaC") return;

    bool lastBlock = false;
    while (!lastBlock && !f.atEnd()) {
        const QByteArray blkHdr = f.read(4);
        if (blkHdr.size() < 4) break;

        const quint8 first = static_cast<quint8>(blkHdr[0]);
        lastBlock = (first & 0x80) != 0;
        const quint8 blkType = first & 0x7F;
        const quint32 blkLen = (static_cast<quint32>(static_cast<quint8>(blkHdr[1])) << 16)
                             | (static_cast<quint32>(static_cast<quint8>(blkHdr[2])) << 8)
                             |  static_cast<quint32>(static_cast<quint8>(blkHdr[3]));

        if (blkLen > 16u * 1024u * 1024u) break;

        if (blkType == 0 && blkLen >= 18) {
            // STREAMINFO: sample rate (20 bits) + total samples (36 bits)
            const QByteArray info = f.read(static_cast<qint64>(blkLen));
            if (info.size() >= 18) {
                const auto *b = reinterpret_cast<const unsigned char *>(info.constData());
                const quint32 sampleRate = (static_cast<quint32>(b[10]) << 12)
                                         | (static_cast<quint32>(b[11]) << 4)
                                         | (static_cast<quint32>(b[12]) >> 4);
                const quint64 totalSamples = (static_cast<quint64>(b[13] & 0x0F) << 32)
                                           | (static_cast<quint64>(b[14]) << 24)
                                           | (static_cast<quint64>(b[15]) << 16)
                                           | (static_cast<quint64>(b[16]) << 8)
                                           |  static_cast<quint64>(b[17]);
                if (sampleRate > 0 && totalSamples > 0) {
                    out.durationMs = static_cast<qint64>((totalSamples * 1000ULL) / sampleRate);
                }
            }
        } else if (blkType == 4) {
            // VORBIS_COMMENT
            const QByteArray vc = f.read(static_cast<qint64>(blkLen));
            qsizetype pos = 0;
            if (pos + 4 > vc.size()) continue;
            const quint32 vendorLen = readLE32(reinterpret_cast<const unsigned char *>(vc.constData() + pos));
            pos += 4 + static_cast<qsizetype>(vendorLen);
            if (pos + 4 > vc.size()) continue;
            const quint32 count = readLE32(reinterpret_cast<const unsigned char *>(vc.constData() + pos));
            pos += 4;

            for (quint32 i = 0; i < count && pos + 4 <= vc.size(); ++i) {
                const quint32 cLen = readLE32(reinterpret_cast<const unsigned char *>(vc.constData() + pos));
                pos += 4;
                if (pos + static_cast<qsizetype>(cLen) > vc.size()) break;
                const QString comment = QString::fromUtf8(vc.mid(pos, static_cast<qsizetype>(cLen)));
                pos += static_cast<qsizetype>(cLen);

                const qsizetype eq = comment.indexOf('=');
                if (eq <= 0) continue;
                const QString key = comment.left(eq).toUpper();
                const QString val = comment.mid(eq + 1).trimmed();
                if (val.isEmpty()) continue;

                if (key == "TITLE") { out.title = val; out.hasTags = true; }
                else if (key == "ARTIST") { out.artist = val; out.hasTags = true; }
                else if (key == "ALBUM") { out.album = val; out.hasTags = true; }
            }
        } else if (blkType == 6 && out.coverData.isEmpty()) {
            // PICTURE block
            const QByteArray pic = f.read(static_cast<qint64>(blkLen));
            qsizetype pos = 4; // skip picture type
            if (pos + 4 > pic.size()) continue;
            const quint32 mimeLen = readBE32(reinterpret_cast<const unsigned char *>(pic.constData() + pos));
            pos += 4 + static_cast<qsizetype>(mimeLen);
            if (pos + 4 > pic.size()) continue;
            const quint32 descLen = readBE32(reinterpret_cast<const unsigned char *>(pic.constData() + pos));
            pos += 4 + static_cast<qsizetype>(descLen) + 16; // skip w, h, depth, colors
            if (pos + 4 > pic.size()) continue;
            const quint32 dataLen = readBE32(reinterpret_cast<const unsigned char *>(pic.constData() + pos));
            pos += 4;
            if (dataLen > 0 && pos + static_cast<qsizetype>(dataLen) <= pic.size()) {
                out.coverData = pic.mid(pos, static_cast<qsizetype>(dataLen));
            }
        } else {
            f.seek(f.pos() + static_cast<qint64>(blkLen));
        }
    }
}

// Reads duration from the fmt/data chunks and optional LIST INFO tags.
// Large data payloads are skipped with seek() so scanning stays fast.
void MetadataReader::parseWav(const QString &filePath, ParsedMetadata &out) {
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) return;

    const QByteArray riff = f.read(12);
    if (riff.size() < 12 || !riff.startsWith("RIFF") || riff.mid(8, 4) != "WAVE") return;

    quint32 byteRate = 0;
    quint32 dataBytes = 0;

    while (!f.atEnd()) {
        const QByteArray hdr = f.read(8);
        if (hdr.size() < 8) break;
        const auto *hb = reinterpret_cast<const unsigned char *>(hdr.constData());
        const quint32 chunkSize = readLE32(hb + 4);
        const QByteArray id = hdr.left(4);

        if (id == "fmt " && chunkSize >= 16) {
            const QByteArray fmt = f.read(static_cast<qint64>(chunkSize));
            if (fmt.size() >= 16) {
                byteRate = readLE32(reinterpret_cast<const unsigned char *>(fmt.constData() + 8));
            }
            if (chunkSize & 1) f.seek(f.pos() + 1);
        } else if (id == "data") {
            dataBytes = chunkSize;
            f.seek(f.pos() + static_cast<qint64>(chunkSize) + (chunkSize & 1));
        } else if (id == "LIST" && chunkSize >= 4 && chunkSize <= 1024u * 1024u) {
            const QByteArray list = f.read(static_cast<qint64>(chunkSize));
            if (list.size() >= 4 && list.left(4) == "INFO") {
                qsizetype pos = 4;
                while (pos + 8 <= list.size()) {
                    const QByteArray sid = list.mid(pos, 4);
                    const quint32 slen = readLE32(reinterpret_cast<const unsigned char *>(list.constData() + pos + 4));
                    pos += 8;
                    if (slen > static_cast<quint32>(list.size() - pos)) break;
                    QString val = QString::fromUtf8(list.mid(pos, static_cast<qsizetype>(slen)));
                    val = val.remove(QChar('\0')).trimmed();
                    pos += static_cast<qsizetype>(slen) + (slen & 1);
                    if (val.isEmpty()) continue;
                    if (sid == "INAM") { out.title = val; out.hasTags = true; }
                    else if (sid == "IART") { out.artist = val; out.hasTags = true; }
                    else if (sid == "IPRD" || sid == "IALB") { out.album = val; out.hasTags = true; }
                }
            }
            if (chunkSize & 1) f.seek(f.pos() + 1);
        } else {
            if (chunkSize > 64u * 1024u * 1024u) break;
            f.seek(f.pos() + static_cast<qint64>(chunkSize) + (chunkSize & 1));
        }
    }

    if (byteRate > 0 && dataBytes > 0) {
        out.durationMs = static_cast<qint64>((static_cast<quint64>(dataBytes) * 1000ULL) / byteRate);
    }
}

QString MetadataReader::findFolderCover(const QString &audioFilePath) {
    const QDir dir = QFileInfo(audioFilePath).dir();
    static const QStringList candidates = {
        "cover.jpg", "cover.jpeg", "cover.png",
        "folder.jpg", "folder.jpeg", "folder.png",
        "front.jpg", "front.png", "album.jpg", "album.png"
    };
    for (const QString &name : candidates) {
        const QString full = dir.filePath(name);
        if (QFileInfo::exists(full)) return full;
    }
    return {};
}

bool MetadataReader::saveCoverImage(const QImage &image, const QString &destJpgPath) {
    if (image.isNull()) return false;
    const QImage scaled = (image.width() > 512 || image.height() > 512)
        ? image.scaled(512, 512, Qt::KeepAspectRatio, Qt::SmoothTransformation)
        : image;
    return scaled.save(destJpgPath, "JPG", 88);
}
