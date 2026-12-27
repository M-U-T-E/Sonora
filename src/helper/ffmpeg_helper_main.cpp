#include "../AudioSource.h"

#include <QAudioBuffer>
#include <QAudioDecoder>
#include <QAudioFormat>
#include <QCoreApplication>
#include <QTimer>
#include <QUrl>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#ifdef Q_OS_WIN
#include <fcntl.h>
#include <io.h>
#endif

namespace {

bool writeAll(const void *data, size_t bytes) {
    return std::fwrite(data, 1, bytes, stdout) == bytes;
}

void writeErrorAndExit(const QString &message) {
    FfmpegHelperHeader hdr {};
    std::memcpy(hdr.magic, "SNRM", 4);
    hdr.status = 1;
    hdr.durationMs = 0;
    hdr.sampleRate = 0;
    hdr.channels = 0;
    writeAll(&hdr, sizeof(hdr));
    const QByteArray utf8 = message.toUtf8();
    if (!utf8.isEmpty()) writeAll(utf8.constData(), static_cast<size_t>(utf8.size()));
    std::fflush(stdout);
    QCoreApplication::exit(1);
}

class HelperDecoder final : public QObject {
    Q_OBJECT
public:
    HelperDecoder(const QString &filePath, qint64 startMs, QObject *parent = nullptr)
        : QObject(parent),
          m_startMs(std::max<qint64>(0, startMs)) {
        m_decoder = new QAudioDecoder(this);
        connect(m_decoder, &QAudioDecoder::bufferReady, this, &HelperDecoder::onBufferReady);
        connect(m_decoder, &QAudioDecoder::finished, this, &HelperDecoder::onFinished);
        connect(m_decoder, qOverload<QAudioDecoder::Error>(&QAudioDecoder::error),
                this, &HelperDecoder::onError);

        if (!m_decoder->isSupported()) {
            QTimer::singleShot(0, this, []() {
                writeErrorAndExit(QStringLiteral("FFmpeg audio decoding is not available."));
            });
            return;
        }

        m_decoder->setSource(QUrl::fromLocalFile(filePath));
        m_decoder->start();
    }

private:
    void sendHeaderIfNeeded(int sampleRate) {
        if (m_headerSent) return;
        m_headerSent = true;
        qint64 dur = m_decoder->duration();
        // Normalize Qt 6 FFmpeg ms/us duration quirks.
        constexpr qint64 kMaxMs = 12LL * 3600 * 1000;
        if (dur > kMaxMs) dur /= 1000;
        if (dur < 0) dur = 0;

        FfmpegHelperHeader hdr {};
        std::memcpy(hdr.magic, "SNRM", 4);
        hdr.status = 0;
        hdr.durationMs = dur;
        hdr.sampleRate = static_cast<quint32>(sampleRate > 0 ? sampleRate : 48000);
        hdr.channels = 2;
        if (!writeAll(&hdr, sizeof(hdr)) || std::fflush(stdout) != 0) {
            QCoreApplication::exit(0);
        }
    }

    void processBuffer(const QAudioBuffer &buffer) {
        const QAudioFormat fmt = buffer.format();
        const int channels = std::max(1, fmt.channelCount());
        const int frames = static_cast<int>(buffer.frameCount());
        const int sampleRate = fmt.sampleRate();
        if (frames <= 0 || sampleRate < 1000) return;

        sendHeaderIfNeeded(sampleRate);

        if (m_skipFramesRemaining < 0) {
            m_skipFramesRemaining = static_cast<qint64>(
                std::llround(static_cast<double>(m_startMs) * sampleRate / 1000.0));
        }

        int start = 0;
        if (m_skipFramesRemaining > 0) {
            const qint64 skip = std::min<qint64>(m_skipFramesRemaining, frames);
            start = static_cast<int>(skip);
            m_skipFramesRemaining -= skip;
        }
        const int kept = frames - start;
        if (kept <= 0) return;

        const size_t needed = static_cast<size_t>(kept) * 2;
        if (m_stereo.size() < needed) m_stereo.resize(needed);

        auto fill = [&](auto reader) {
            if (channels == 1) {
                for (int f = 0; f < kept; ++f) {
                    const float v = static_cast<float>(reader(start + f));
                    m_stereo[static_cast<size_t>(f) * 2] = v;
                    m_stereo[static_cast<size_t>(f) * 2 + 1] = v;
                }
            } else {
                for (int f = 0; f < kept; ++f) {
                    const int base = (start + f) * channels;
                    m_stereo[static_cast<size_t>(f) * 2] = static_cast<float>(reader(base));
                    m_stereo[static_cast<size_t>(f) * 2 + 1] = static_cast<float>(reader(base + 1));
                }
            }
        };

        switch (fmt.sampleFormat()) {
        case QAudioFormat::Float: {
            const float *p = buffer.constData<float>();
            fill([p](int i) { return p[i]; });
            break;
        }
        case QAudioFormat::Int16: {
            const qint16 *p = buffer.constData<qint16>();
            fill([p](int i) { return static_cast<float>(p[i]) / 32768.0f; });
            break;
        }
        case QAudioFormat::Int32: {
            const qint32 *p = buffer.constData<qint32>();
            fill([p](int i) { return static_cast<float>(static_cast<double>(p[i]) / 2147483648.0); });
            break;
        }
        case QAudioFormat::UInt8: {
            const quint8 *p = buffer.constData<quint8>();
            fill([p](int i) { return (static_cast<float>(p[i]) - 128.0f) / 128.0f; });
            break;
        }
        default:
            return;
        }

        const size_t bytes = needed * sizeof(float);
        if (!writeAll(m_stereo.data(), bytes) || std::fflush(stdout) != 0) {
            // Parent closed the pipe (pause, stop, seek, or switched track).
            QCoreApplication::exit(0);
        }
    }

    void onBufferReady() {
        while (m_decoder && m_decoder->bufferAvailable()) {
            const QAudioBuffer buffer = m_decoder->read();
            if (buffer.isValid() && buffer.frameCount() > 0) processBuffer(buffer);
        }
    }

    void onFinished() {
        onBufferReady();
        if (!m_headerSent) {
            writeErrorAndExit(QStringLiteral("Audio stream ended before producing samples."));
            return;
        }
        std::fflush(stdout);
        QCoreApplication::exit(0);
    }

    void onError(QAudioDecoder::Error err) {
        if (err == QAudioDecoder::NoError) return;
        const QString msg = m_decoder ? m_decoder->errorString() : QString();
        if (!m_headerSent) {
            writeErrorAndExit(msg.isEmpty() ? QStringLiteral("Could not decode audio file.") : msg);
        } else {
            QCoreApplication::exit(1);
        }
    }

    QAudioDecoder *m_decoder = nullptr;
    qint64 m_startMs = 0;
    qint64 m_skipFramesRemaining = -1;
    bool m_headerSent = false;
    std::vector<float> m_stereo;
};

} // namespace

int main(int argc, char *argv[]) {
    // Force Qt Multimedia's FFmpeg backend strictly inside this disposable helper.
    qputenv("QT_MEDIA_BACKEND", "ffmpeg");

#ifdef Q_OS_WIN
    _setmode(_fileno(stdout), _O_BINARY);
#endif

    QCoreApplication app(argc, argv);
    const QStringList args = app.arguments();
    if (args.size() < 2) {
        writeErrorAndExit(QStringLiteral("Missing audio file path."));
        return 1;
    }

    const QString filePath = args.at(1);
    const qint64 startMs = (args.size() >= 3) ? args.at(2).toLongLong() : 0;

    HelperDecoder decoder(filePath, startMs);
    return app.exec();
}

#include "ffmpeg_helper_main.moc"
