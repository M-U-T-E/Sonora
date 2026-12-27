#pragma once

#include <QObject>
#include <QString>
#include <QVector4D>

class AppSettings;
class QLocalServer;
class QLocalSocket;
class ShaderPresetManager;
class SpectrumAnalyzer;

// Lightweight cross-platform IPC bridge (QLocalServer — named pipe on Windows,
// Unix domain socket on Linux/macOS) connecting SonoraApp to sonora-viz-editor.
// Zero CPU overhead when no editor is connected; Qt6Network is already loaded by Qt6Qml.
class VizLiveServer : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool editorConnected READ editorConnected NOTIFY editorConnectedChanged)

public:
    static constexpr const char *kServerName = "SonoraAudio.VizBridge";

    VizLiveServer(ShaderPresetManager *presets,
                  SpectrumAnalyzer *analyzer,
                  AppSettings *settings,
                  QObject *parent = nullptr);
    ~VizLiveServer() override;

    bool editorConnected() const { return m_client != nullptr; }
    void updateNowPlayingMeta(const QString &title, const QString &artist, bool playing);

signals:
    void editorConnectedChanged();
    void livePreviewRequested();

private:
    void onNewConnection();
    void onClientReadyRead();
    void onClientDisconnected();
    void handleMessage(const QByteArray &line);
    void sendAudioSnapshot();

    ShaderPresetManager *m_presets = nullptr;
    SpectrumAnalyzer *m_analyzer = nullptr;
    AppSettings *m_settings = nullptr;
    QLocalServer *m_server = nullptr;
    QLocalSocket *m_client = nullptr;
    QByteArray m_rxBuf;

    QString m_title;
    QString m_artist;
    bool m_playing = false;
};
