#include "WaveformAnalyzer.h"
#include "AudioSource.h"
#include "DatabaseManager.h"

#include <QFileInfo>
#include <QMetaObject>
#include <QThread>

#include <algorithm>
#include <cmath>
#include <vector>

namespace {
constexpr int kBucketCount = 320;
constexpr float kMinHeight = 0.12f;
constexpr int kChunkFrames = 4096;
constexpr qsizetype kPackedByteSize = kBucketCount * static_cast<qsizetype>(sizeof(quint16));
} // namespace

// ============================================================================
// WaveformWorker
// ============================================================================

WaveformWorker::WaveformWorker(std::atomic<quint64> *latestRequestId, QObject *parent)
    : QObject(parent), m_latestRequestId(latestRequestId) {}

void WaveformWorker::analyze(quint64 requestId, const QString &filePath) {
    auto isCancelled = [this, requestId]() {
        return m_latestRequestId && m_latestRequestId->load(std::memory_order_acquire) != requestId;
    };

    if (filePath.isEmpty() || isCancelled()) {
        emit peaksReady(requestId, QByteArray(), 0);
        return;
    }

    auto source = createAudioSource(filePath);
    int sampleRate = 48000;
    qint64 durationMs = 0;
    QString err;
    if (!source->open(filePath, 0, sampleRate, durationMs, err)) {
        emit peaksReady(requestId, QByteArray(), 0);
        return;
    }

    const int effectiveRate = sampleRate > 0 ? sampleRate : 48000;
    const double chunkTarget = std::max(1.0, static_cast<double>(effectiveRate) / 100.0);
    int chunkDone = 0;
    float chunkPeak = 0.0f;
    qint64 totalFrames = 0;
    QVector<float> envelope;
    envelope.reserve(24000); // ~4 min track at 10 ms/bucket
    std::vector<float> buf(static_cast<size_t>(kChunkFrames) * 2, 0.0f);

    while (!isCancelled()) {
        const AudioReadResult res = source->readStereoFrames(buf.data(), kChunkFrames);
        if (res.status == AudioReadResult::Status::Ok && res.frames > 0) {
            totalFrames += res.frames;
            for (int f = 0; f < res.frames; ++f) {
                const float peak = std::max(std::abs(buf[static_cast<size_t>(f) * 2]),
                                            std::abs(buf[static_cast<size_t>(f) * 2 + 1]));
                if (peak > chunkPeak) chunkPeak = peak;
                if (++chunkDone >= chunkTarget) {
                    envelope.append(chunkPeak);
                    chunkPeak = 0.0f;
                    chunkDone = 0;
                }
            }
        } else if (res.status == AudioReadResult::Status::WouldBlock) {
            QThread::msleep(5);
        } else {
            break;
        }
    }

    source->close();
    source.reset();

    if (isCancelled()) return;
    if (chunkDone > 0) envelope.append(chunkPeak);

    const qint64 exactDurationMs = (totalFrames > 0 && effectiveRate > 0)
        ? (totalFrames * 1000LL) / effectiveRate
        : durationMs;

    const int n = static_cast<int>(envelope.size());
    if (n < 16) {
        emit peaksReady(requestId, QByteArray(), exactDurationMs);
        return;
    }

    QVector<float> buckets(kBucketCount, 0.0f);
    for (int b = 0; b < kBucketCount; ++b) {
        const int start = static_cast<int>((static_cast<qint64>(b) * n) / kBucketCount);
        int end = static_cast<int>((static_cast<qint64>(b + 1) * n) / kBucketCount);
        if (end <= start) end = start + 1;
        end = std::min(end, n);

        float mx = 0.0f;
        float sum = 0.0f;
        int cnt = 0;
        for (int i = start; i < end; ++i) {
            mx = std::max(mx, envelope[i]);
            sum += envelope[i];
            ++cnt;
        }
        buckets[b] = cnt > 0 ? 0.68f * mx + 0.32f * (sum / static_cast<float>(cnt)) : 0.0f;
    }

    QVector<float> sorted = buckets;
    std::sort(sorted.begin(), sorted.end());
    float ref = sorted[std::min(static_cast<int>(sorted.size()) - 1,
                                static_cast<int>(sorted.size() * 0.97))];
    if (ref < 0.0005f) ref = sorted.last();
    if (ref < 0.0005f) {
        emit peaksReady(requestId, QByteArray(), exactDurationMs);
        return;
    }

    QByteArray blob(kPackedByteSize, Qt::Uninitialized);
    auto *out = reinterpret_cast<quint16 *>(blob.data());
    for (int b = 0; b < kBucketCount; ++b) {
        const float x = std::clamp(buckets[b] / ref, 0.0f, 1.0f);
        const float h = kMinHeight + (1.0f - kMinHeight) * std::pow(x, 0.62f);
        out[b] = static_cast<quint16>(std::clamp(std::lround(h * 1000.0f), 0L, 1000L));
    }
    emit peaksReady(requestId, blob, exactDurationMs);
}

// ============================================================================
// WaveformAnalyzer (GUI facade)
// ============================================================================

QVariantList WaveformAnalyzer::unpackPeaks(const QByteArray &blob) {
    if (blob.size() != kPackedByteSize) return {};
    const auto *src = reinterpret_cast<const quint16 *>(blob.constData());
    QVariantList list;
    list.reserve(kBucketCount);
    for (int i = 0; i < kBucketCount; ++i) {
        list.append(static_cast<double>(src[i]) / 1000.0);
    }
    return list;
}

WaveformAnalyzer::WaveformAnalyzer(DatabaseManager *db, QObject *parent)
    : QObject(parent), m_db(db) {
    m_worker = new WaveformWorker(&m_latestRequestId);
    m_worker->moveToThread(&m_thread);
    connect(&m_thread, &QThread::finished, m_worker, &QObject::deleteLater);
    connect(m_worker, &WaveformWorker::peaksReady, this,
            [this](quint64 requestId, const QByteArray &packedPeaks, qint64 exactDurationMs) {
                if (requestId != m_latestRequestId.load(std::memory_order_acquire)) return;
                if (!packedPeaks.isEmpty() && m_db && m_trackId > 0) {
                    m_db->saveWaveform(m_trackId, m_fileSize, m_fileMtime, packedPeaks);
                }
                if (exactDurationMs > 0 && m_trackId > 0) {
                    emit durationDiscovered(m_trackId, exactDurationMs);
                }
                m_peaks = unpackPeaks(packedPeaks);
                emit peaksChanged();
            });
    m_thread.start();
}

WaveformAnalyzer::~WaveformAnalyzer() {
    m_latestRequestId.fetch_add(1, std::memory_order_release);
    if (m_thread.isRunning()) {
        m_thread.quit();
        m_thread.wait();
    }
    m_worker = nullptr;
}

void WaveformAnalyzer::analyze(int trackId, const QString &filePath) {
    const quint64 id = m_latestRequestId.fetch_add(1, std::memory_order_acq_rel) + 1;
    m_trackId = trackId;
    m_fileSize = 0;
    m_fileMtime = 0;

    if (filePath.isEmpty()) {
        m_peaks.clear();
        emit peaksChanged();
        return;
    }

    const QFileInfo fi(filePath);
    if (fi.exists()) {
        m_fileSize = fi.size();
        m_fileMtime = fi.lastModified().toMSecsSinceEpoch();
        if (m_db && trackId > 0) {
            const QByteArray cached = m_db->getCachedWaveform(trackId, m_fileSize, m_fileMtime);
            if (cached.size() == kPackedByteSize) {
                m_peaks = unpackPeaks(cached);
                emit peaksChanged();
                return;
            }
        }
    }

    m_peaks.clear();
    emit peaksChanged();

    if (!m_worker) return;
    WaveformWorker *worker = m_worker;
    QMetaObject::invokeMethod(worker,
                              [worker, id, filePath]() { worker->analyze(id, filePath); },
                              Qt::QueuedConnection);
}
