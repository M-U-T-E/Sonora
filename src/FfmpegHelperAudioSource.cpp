#include "FfmpegHelperAudioSource.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QProcess>
#include <algorithm>
#include <cstring>

namespace {
constexpr qsizetype kBytesPerStereoFloatFrame = 8; // 2 * sizeof(float)
constexpr int kStartTimeoutMs = 4000;
constexpr int kHeaderTimeoutMs = 5000;
} // namespace

FfmpegHelperAudioSource::FfmpegHelperAudioSource() = default;

FfmpegHelperAudioSource::~FfmpegHelperAudioSource() {
    close();
}

QString FfmpegHelperAudioSource::helperPath() {
    const QString dir = QCoreApplication::applicationDirPath();
#ifdef Q_OS_WIN
    return QDir(dir).filePath(QStringLiteral("sonora-ffmpeg-helper.exe"));
#else
    return QDir(dir).filePath(QStringLiteral("sonora-ffmpeg-helper"));
#endif
}

bool FfmpegHelperAudioSource::isAvailable() {
    return QFileInfo::exists(helperPath());
}

void FfmpegHelperAudioSource::close() {
    if (m_proc) {
        if (m_proc->state() != QProcess::NotRunning) {
            m_proc->closeReadChannel(QProcess::StandardOutput);
            m_proc->terminate();
            if (!m_proc->waitForFinished(120)) {
                m_proc->kill();
                m_proc->waitForFinished(500);
            }
        }
        m_proc.reset();
    }
    m_pending.clear();
    m_receivedAnyFrames = false;
}

bool FfmpegHelperAudioSource::readExactHeader(FfmpegHelperHeader &header, int timeoutMs) {
    QElapsedTimer timer;
    timer.start();
    const qsizetype need = static_cast<qsizetype>(sizeof(FfmpegHelperHeader));

    while (m_pending.size() < need) {
        if (m_proc->bytesAvailable() > 0) {
            m_pending.append(m_proc->readAllStandardOutput());
            if (m_pending.size() >= need) break;
        }
        const int remaining = timeoutMs - static_cast<int>(timer.elapsed());
        if (remaining <= 0) return false;
        if (m_proc->state() == QProcess::NotRunning) {
            m_pending.append(m_proc->readAllStandardOutput());
            return m_pending.size() >= need;
        }
        m_proc->waitForReadyRead(std::min(remaining, 50));
    }

    std::memcpy(&header, m_pending.constData(), static_cast<size_t>(need));
    m_pending.remove(0, need);
    return true;
}

bool FfmpegHelperAudioSource::open(const QString &filePath, qint64 startMs,
                                   int &outSampleRate, qint64 &outDurationMs,
                                   QString &outError) {
    close();
    m_lastError.clear();

    const QString exe = helperPath();
    if (!QFileInfo::exists(exe)) {
        outError = QStringLiteral("Extended audio formats pack (sonora-ffmpeg-helper) is not installed.");
        m_lastError = outError;
        return false;
    }

    m_proc = std::make_unique<QProcess>();
    m_proc->setProcessChannelMode(QProcess::SeparateChannels);
    m_proc->start(exe, { filePath, QString::number(std::max<qint64>(0, startMs)) },
                  QIODevice::ReadOnly);
    if (!m_proc->waitForStarted(kStartTimeoutMs)) {
        outError = QStringLiteral("Failed to launch extended audio decoder helper.");
        m_lastError = outError;
        close();
        return false;
    }

    FfmpegHelperHeader header {};
    if (!readExactHeader(header, kHeaderTimeoutMs)) {
        outError = QStringLiteral("Extended audio decoder helper timed out.");
        m_lastError = outError;
        close();
        return false;
    }

    if (std::memcmp(header.magic, "SNRM", 4) != 0) {
        outError = QStringLiteral("Invalid stream header from extended audio decoder helper.");
        m_lastError = outError;
        close();
        return false;
    }

    if (header.status != 0) {
        if (m_proc->state() != QProcess::NotRunning) m_proc->waitForFinished(500);
        m_pending.append(m_proc->readAllStandardOutput());
        const QString msg = QString::fromUtf8(m_pending).trimmed();
        outError = msg.isEmpty() ? QStringLiteral("Could not decode audio file.") : msg;
        m_lastError = outError;
        close();
        return false;
    }

    outSampleRate = static_cast<int>(header.sampleRate > 0 ? header.sampleRate : 48000);
    outDurationMs = std::max<qint64>(0, header.durationMs);
    return true;
}

AudioReadResult FfmpegHelperAudioSource::readStereoFrames(float *outInterleavedStereo, int maxFrames) {
    if (!m_proc || !outInterleavedStereo || maxFrames <= 0) {
        return { AudioReadResult::Status::Eof, 0 };
    }

    const qsizetype maxBytes = static_cast<qsizetype>(maxFrames) * kBytesPerStereoFloatFrame;
    if (m_pending.size() < maxBytes && m_proc->bytesAvailable() > 0) {
        m_pending.append(m_proc->read(maxBytes - m_pending.size()));
    }

    if (m_pending.size() < kBytesPerStereoFloatFrame) {
        if (m_proc->state() != QProcess::NotRunning) {
            if (m_proc->waitForReadyRead(0) && m_proc->bytesAvailable() > 0) {
                m_pending.append(m_proc->read(maxBytes - m_pending.size()));
            }
        } else if (m_proc->bytesAvailable() > 0) {
            m_pending.append(m_proc->readAllStandardOutput());
        }
    }

    const int availableFrames = static_cast<int>(m_pending.size() / kBytesPerStereoFloatFrame);
    if (availableFrames > 0) {
        const int take = std::min(availableFrames, maxFrames);
        const qsizetype bytes = static_cast<qsizetype>(take) * kBytesPerStereoFloatFrame;
        std::memcpy(outInterleavedStereo, m_pending.constData(), static_cast<size_t>(bytes));
        m_pending.remove(0, bytes);
        m_receivedAnyFrames = true;
        return { AudioReadResult::Status::Ok, take };
    }

    if (m_proc->state() != QProcess::NotRunning) {
        return { AudioReadResult::Status::WouldBlock, 0 };
    }
    if (!m_receivedAnyFrames && m_proc->exitCode() != 0) {
        m_lastError = QStringLiteral("Extended audio decoder failed.");
        return { AudioReadResult::Status::Error, 0 };
    }
    return { AudioReadResult::Status::Eof, 0 };
}
