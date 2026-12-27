#include "ZipArchive.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <zlib.h>

#include <algorithm>
#include <cstdint>
#include <vector>

namespace {
constexpr uint32_t kSigLocalHeader = 0x04034B50u;
constexpr uint32_t kSigCentralDir  = 0x02014B50u;
constexpr uint32_t kSigEndCentral  = 0x06054B50u;
constexpr uint16_t kMethodStore    = 0u;
constexpr uint16_t kMethodDeflate  = 8u;
constexpr uint16_t kFlagUtf8       = 0x0800u;

void appendU16(QByteArray &out, uint16_t v) {
    out.append(static_cast<char>(v & 0xFFu));
    out.append(static_cast<char>((v >> 8) & 0xFFu));
}

void appendU32(QByteArray &out, uint32_t v) {
    out.append(static_cast<char>(v & 0xFFu));
    out.append(static_cast<char>((v >> 8) & 0xFFu));
    out.append(static_cast<char>((v >> 16) & 0xFFu));
    out.append(static_cast<char>((v >> 24) & 0xFFu));
}

uint16_t readU16(const unsigned char *p) {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

uint32_t readU32(const unsigned char *p) {
    return static_cast<uint32_t>(p[0])
           | (static_cast<uint32_t>(p[1]) << 8)
           | (static_cast<uint32_t>(p[2]) << 16)
           | (static_cast<uint32_t>(p[3]) << 24);
}

uint32_t computeCrc32(const QByteArray &data) {
    uLong crc = ::crc32(0L, Z_NULL, 0);
    if (!data.isEmpty()) {
        crc = ::crc32(crc, reinterpret_cast<const Bytef *>(data.constData()),
                      static_cast<uInt>(data.size()));
    }
    return static_cast<uint32_t>(crc);
}

bool deflateRaw(const QByteArray &input, QByteArray &output) {
    z_stream zs{};
    if (deflateInit2(&zs, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY) != Z_OK) {
        return false;
    }
    zs.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(input.constData()));
    zs.avail_in = static_cast<uInt>(input.size());

    output.clear();
    output.reserve(std::max<qsizetype>(64, input.size() / 2));
    char buf[16384];
    int ret = Z_OK;
    do {
        zs.next_out = reinterpret_cast<Bytef *>(buf);
        zs.avail_out = sizeof(buf);
        ret = deflate(&zs, Z_FINISH);
        const auto produced = static_cast<qsizetype>(sizeof(buf) - zs.avail_out);
        if (produced > 0) output.append(buf, produced);
    } while (ret == Z_OK);

    deflateEnd(&zs);
    return ret == Z_STREAM_END;
}

bool inflateRaw(const unsigned char *src, uint32_t srcSize, uint32_t expectedSize, QByteArray &output) {
    z_stream zs{};
    if (inflateInit2(&zs, -MAX_WBITS) != Z_OK) return false;

    zs.next_in = const_cast<Bytef *>(src);
    zs.avail_in = srcSize;
    output.clear();
    if (expectedSize > 0 && expectedSize < 64u * 1024u * 1024u) {
        output.reserve(static_cast<qsizetype>(expectedSize));
    }

    char buf[16384];
    int ret = Z_OK;
    do {
        zs.next_out = reinterpret_cast<Bytef *>(buf);
        zs.avail_out = sizeof(buf);
        ret = inflate(&zs, Z_NO_FLUSH);
        const auto produced = static_cast<qsizetype>(sizeof(buf) - zs.avail_out);
        if (produced > 0) output.append(buf, produced);
        if (output.size() > 256 * 1024 * 1024) {
            inflateEnd(&zs);
            return false; // guard against zip bombs
        }
    } while (ret == Z_OK);

    inflateEnd(&zs);
    return ret == Z_STREAM_END;
}
} // namespace

QString ZipArchive::normalizeEntryPath(const QString &raw) {
    QString p = raw;
    p.replace(QLatin1Char('\\'), QLatin1Char('/'));
    while (p.startsWith(QLatin1Char('/'))) p.remove(0, 1);
    while (p.contains(QLatin1String("//"))) p.replace(QLatin1String("//"), QStringLiteral("/"));
    return p;
}

bool ZipArchive::isSafeEntryPath(const QString &normalized) {
    if (normalized.isEmpty()) return false;
    if (normalized.endsWith(QLatin1Char('/'))) return false;
    if (normalized.contains(QLatin1Char(':'))) return false;
    const QStringList parts = normalized.split(QLatin1Char('/'));
    for (const QString &part : parts) {
        if (part.isEmpty() || part == QLatin1String(".") || part == QLatin1String("..")) {
            return false;
        }
    }
    return true;
}

void ZipArchive::clear() { m_entries.clear(); }

void ZipArchive::setFile(const QString &entryPath, const QByteArray &data) {
    const QString norm = normalizeEntryPath(entryPath);
    if (!isSafeEntryPath(norm)) return;
    m_entries.insert(norm, data);
}

bool ZipArchive::removeFile(const QString &entryPath) {
    return m_entries.remove(normalizeEntryPath(entryPath)) > 0;
}

bool ZipArchive::contains(const QString &entryPath) const {
    return m_entries.contains(normalizeEntryPath(entryPath));
}

QByteArray ZipArchive::readFile(const QString &entryPath) const {
    return m_entries.value(normalizeEntryPath(entryPath));
}

QStringList ZipArchive::listEntries() const {
    QStringList keys = m_entries.keys();
    keys.sort();
    return keys;
}

bool ZipArchive::writeToFile(const QString &zipPath, QString *errorOut) const {
    const QString parentDir = QFileInfo(zipPath).absolutePath();
    if (!parentDir.isEmpty()) QDir().mkpath(parentDir);

    QStringList keys = listEntries();
    QByteArray out;
    QByteArray central;

    struct Rec {
        QByteArray nameUtf8;
        uint16_t method = kMethodDeflate;
        uint32_t crc = 0;
        uint32_t compSize = 0;
        uint32_t rawSize = 0;
        uint32_t offset = 0;
    };
    std::vector<Rec> records;
    records.reserve(static_cast<size_t>(keys.size()));

    for (const QString &key : keys) {
        if (!isSafeEntryPath(key)) continue;
        const QByteArray raw = m_entries.value(key);
        const uint32_t crc = computeCrc32(raw);

        QByteArray payload = raw;
        uint16_t method = kMethodStore;
        if (!raw.isEmpty()) {
            QByteArray deflated;
            if (deflateRaw(raw, deflated) && deflated.size() < raw.size()) {
                payload = std::move(deflated);
                method = kMethodDeflate;
            }
        }

        Rec r;
        r.nameUtf8 = key.toUtf8();
        r.method = method;
        r.crc = crc;
        r.compSize = static_cast<uint32_t>(payload.size());
        r.rawSize = static_cast<uint32_t>(raw.size());
        r.offset = static_cast<uint32_t>(out.size());

        // Local File Header
        appendU32(out, kSigLocalHeader);
        appendU16(out, 20u);                 // version needed (2.0)
        appendU16(out, kFlagUtf8);           // UTF-8 filename flag
        appendU16(out, r.method);
        appendU16(out, 0u);                  // mod time
        appendU16(out, 0x0021u);             // mod date (1980-01-01)
        appendU32(out, r.crc);
        appendU32(out, r.compSize);
        appendU32(out, r.rawSize);
        appendU16(out, static_cast<uint16_t>(r.nameUtf8.size()));
        appendU16(out, 0u);                  // extra length
        out.append(r.nameUtf8);
        out.append(payload);

        records.push_back(std::move(r));
    }

    const uint32_t cdOffset = static_cast<uint32_t>(out.size());
    for (const Rec &r : records) {
        appendU32(central, kSigCentralDir);
        appendU16(central, 20u);             // version made by
        appendU16(central, 20u);             // version needed
        appendU16(central, kFlagUtf8);
        appendU16(central, r.method);
        appendU16(central, 0u);              // mod time
        appendU16(central, 0x0021u);         // mod date
        appendU32(central, r.crc);
        appendU32(central, r.compSize);
        appendU32(central, r.rawSize);
        appendU16(central, static_cast<uint16_t>(r.nameUtf8.size()));
        appendU16(central, 0u);              // extra
        appendU16(central, 0u);              // comment
        appendU16(central, 0u);              // disk start
        appendU16(central, 0u);              // internal attrs
        appendU32(central, 0u);              // external attrs
        appendU32(central, r.offset);
        central.append(r.nameUtf8);
    }

    const uint32_t cdSize = static_cast<uint32_t>(central.size());
    out.append(central);

    // End of Central Directory Record
    appendU32(out, kSigEndCentral);
    appendU16(out, 0u);
    appendU16(out, 0u);
    appendU16(out, static_cast<uint16_t>(records.size()));
    appendU16(out, static_cast<uint16_t>(records.size()));
    appendU32(out, cdSize);
    appendU32(out, cdOffset);
    appendU16(out, 0u);

    // Write atomically via temp file + rename.
    const QString tmpPath = zipPath + QStringLiteral(".tmp");
    QFile f(tmpPath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (errorOut) *errorOut = QStringLiteral("Cannot open %1 for writing").arg(zipPath);
        return false;
    }
    if (f.write(out) != out.size()) {
        f.close();
        QFile::remove(tmpPath);
        if (errorOut) *errorOut = QStringLiteral("Short write saving %1").arg(zipPath);
        return false;
    }
    f.close();
    QFile::remove(zipPath);
    if (!QFile::rename(tmpPath, zipPath)) {
        QFile::remove(tmpPath);
        if (errorOut) *errorOut = QStringLiteral("Failed to replace %1").arg(zipPath);
        return false;
    }
    return true;
}

bool ZipArchive::readFromFile(const QString &zipPath, QString *errorOut) {
    m_entries.clear();
    QFile f(zipPath);
    if (!f.open(QIODevice::ReadOnly)) {
        if (errorOut) *errorOut = QStringLiteral("Cannot open %1").arg(zipPath);
        return false;
    }
    const QByteArray blob = f.readAll();
    if (blob.size() < 22) {
        if (errorOut) *errorOut = QStringLiteral("Archive is too small or corrupted");
        return false;
    }
    const auto *data = reinterpret_cast<const unsigned char *>(blob.constData());
    const qsizetype size = blob.size();

    // Locate EOCD signature scanning backwards (up to 65535-byte comment + 22 bytes).
    qsizetype eocdPos = -1;
    const qsizetype minPos = std::max<qsizetype>(0, size - 65557);
    for (qsizetype i = size - 22; i >= minPos; --i) {
        if (readU32(data + i) == kSigEndCentral) {
            eocdPos = i;
            break;
        }
    }
    if (eocdPos < 0) {
        if (errorOut) *errorOut = QStringLiteral("Not a valid .sonoraviz ZIP archive");
        return false;
    }

    const uint16_t entryCount = readU16(data + eocdPos + 10);
    const uint32_t cdSize = readU32(data + eocdPos + 12);
    const uint32_t cdOffset = readU32(data + eocdPos + 16);
    if (static_cast<qsizetype>(cdOffset) + static_cast<qsizetype>(cdSize) > size) {
        if (errorOut) *errorOut = QStringLiteral("Corrupted ZIP central directory");
        return false;
    }

    qsizetype pos = cdOffset;
    for (uint16_t i = 0; i < entryCount; ++i) {
        if (pos + 46 > size || readU32(data + pos) != kSigCentralDir) {
            if (errorOut) *errorOut = QStringLiteral("Malformed ZIP central directory entry");
            return false;
        }
        const uint16_t method = readU16(data + pos + 10);
        const uint32_t expectedCrc = readU32(data + pos + 16);
        const uint32_t compSize = readU32(data + pos + 20);
        const uint32_t rawSize = readU32(data + pos + 24);
        const uint16_t nameLen = readU16(data + pos + 28);
        const uint16_t extraLen = readU16(data + pos + 30);
        const uint16_t commentLen = readU16(data + pos + 32);
        const uint32_t localOffset = readU32(data + pos + 42);
        if (pos + 46 + nameLen + extraLen + commentLen > size) break;

        const QString rawName = QString::fromUtf8(blob.constData() + pos + 46, nameLen);
        pos += 46 + nameLen + extraLen + commentLen;

        const QString normName = normalizeEntryPath(rawName);
        if (!isSafeEntryPath(normName)) continue; // skip dirs & reject zip-slip

        if (static_cast<qsizetype>(localOffset) + 30 > size
            || readU32(data + localOffset) != kSigLocalHeader) {
            if (errorOut) *errorOut = QStringLiteral("Corrupted ZIP local header for %1").arg(normName);
            return false;
        }
        const uint16_t lhNameLen = readU16(data + localOffset + 26);
        const uint16_t lhExtraLen = readU16(data + localOffset + 28);
        const qsizetype dataStart = static_cast<qsizetype>(localOffset) + 30 + lhNameLen + lhExtraLen;
        if (dataStart + static_cast<qsizetype>(compSize) > size) {
            if (errorOut) *errorOut = QStringLiteral("Truncated ZIP entry %1").arg(normName);
            return false;
        }

        QByteArray extracted;
        if (method == kMethodStore) {
            extracted = blob.mid(dataStart, static_cast<qsizetype>(compSize));
        } else if (method == kMethodDeflate) {
            if (!inflateRaw(data + dataStart, compSize, rawSize, extracted)) {
                if (errorOut) *errorOut = QStringLiteral("Failed decompressing %1").arg(normName);
                return false;
            }
        } else {
            if (errorOut) *errorOut = QStringLiteral("Unsupported ZIP compression method %1").arg(method);
            return false;
        }

        if (computeCrc32(extracted) != expectedCrc) {
            if (errorOut) *errorOut = QStringLiteral("CRC32 mismatch on %1").arg(normName);
            return false;
        }
        m_entries.insert(normName, std::move(extracted));
    }

    return true;
}
