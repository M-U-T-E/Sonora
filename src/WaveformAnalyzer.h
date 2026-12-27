#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QThread>
#include <QVariantList>
#include <QVector>

#include <atomic>

class DatabaseManager;

// Worker living on its own thread. Decodes MP3/FLAC/WAV directly via dr_libs
// (zero FFmpeg) and uses sonora-ffmpeg-helper.exe only for extended formats.
class WaveformWorker : public QObject {
    Q_OBJECT

public:
    explicit WaveformWorker(std::atomic<quint64> *latestRequestId, QObject *parent = nullptr);

public slots:
    void analyze(quint64 requestId, const QString &filePath);

signals:
    void peaksReady(quint64 requestId, const QByteArray &packedPeaks, qint64 exactDurationMs);

private:
    std::atomic<quint64> *m_latestRequestId = nullptr;
};

// GUI-thread facade exposed to QML. Checks the SQLite waveform cache before
// decoding so re-played tracks render their waveform instantaneously.
class WaveformAnalyzer : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList peaks READ peaks NOTIFY peaksChanged)
    Q_PROPERTY(int trackId READ trackId NOTIFY peaksChanged)

public:
    explicit WaveformAnalyzer(DatabaseManager *db = nullptr, QObject *parent = nullptr);
    ~WaveformAnalyzer() override;

    QVariantList peaks() const { return m_peaks; }
    int trackId() const { return m_trackId; }

    Q_INVOKABLE void analyze(int trackId, const QString &filePath);

signals:
    void peaksChanged();
    void durationDiscovered(int trackId, qint64 durationMs);

private:
    static QVariantList unpackPeaks(const QByteArray &blob);

    DatabaseManager *m_db = nullptr;
    std::atomic<quint64> m_latestRequestId{0};
    QThread m_thread;
    WaveformWorker *m_worker = nullptr;
    QVariantList m_peaks;
    int m_trackId = 0;
    qint64 m_fileSize = 0;
    qint64 m_fileMtime = 0;
};
