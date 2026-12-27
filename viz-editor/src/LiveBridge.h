#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVector4D>

#include <array>

class QLocalSocket;
class QTimer;

// Connects sonora-viz-editor to a running SonoraApp instance via QLocalSocket
// (named pipe on Windows, Unix domain socket on Linux/macOS):
// - Receives live audio spectrum + beat + theme accent from SonoraApp
// - Sends live preview shader updates, instant zero-recompile knob tweaks,
//   and final library reload commands back to SonoraApp.
class LiveBridge : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool connected READ connected NOTIFY connectedChanged)
    Q_PROPERTY(bool liveSyncEnabled READ liveSyncEnabled WRITE setLiveSyncEnabled NOTIFY liveSyncChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY audioChanged)
    Q_PROPERTY(QString trackTitle READ trackTitle NOTIFY audioChanged)
    Q_PROPERTY(QString trackArtist READ trackArtist NOTIFY audioChanged)
    Q_PROPERTY(QString accentColor READ accentColor NOTIFY audioChanged)
    Q_PROPERTY(double beatEnergy READ beatEnergy NOTIFY audioChanged)
    Q_PROPERTY(double bassEnergy READ bassEnergy NOTIFY audioChanged)
    Q_PROPERTY(double midEnergy READ midEnergy NOTIFY audioChanged)
    Q_PROPERTY(double trebleEnergy READ trebleEnergy NOTIFY audioChanged)
    Q_PROPERTY(QVector4D bands0 READ bands0 NOTIFY audioChanged)
    Q_PROPERTY(QVector4D bands1 READ bands1 NOTIFY audioChanged)
    Q_PROPERTY(QVector4D bands2 READ bands2 NOTIFY audioChanged)
    Q_PROPERTY(QVector4D bands3 READ bands3 NOTIFY audioChanged)
    Q_PROPERTY(QVector4D bands4 READ bands4 NOTIFY audioChanged)
    Q_PROPERTY(QVector4D bands5 READ bands5 NOTIFY audioChanged)
    Q_PROPERTY(QVector4D bands6 READ bands6 NOTIFY audioChanged)
    Q_PROPERTY(QVector4D bands7 READ bands7 NOTIFY audioChanged)

public:
    static constexpr const char *kServerName = "SonoraAudio.VizBridge";

    explicit LiveBridge(QObject *parent = nullptr);
    ~LiveBridge() override;

    bool connected() const { return m_connected; }
    bool liveSyncEnabled() const { return m_liveSync; }
    bool playing() const { return m_playing; }
    QString trackTitle() const { return m_title; }
    QString trackArtist() const { return m_artist; }
    QString accentColor() const { return m_accent; }
    double beatEnergy() const { return m_beat; }
    double bassEnergy() const { return m_bass; }
    double midEnergy() const { return m_mid; }
    double trebleEnergy() const { return m_treble; }
    QVector4D bands0() const { return m_bandVecs[0]; }
    QVector4D bands1() const { return m_bandVecs[1]; }
    QVector4D bands2() const { return m_bandVecs[2]; }
    QVector4D bands3() const { return m_bandVecs[3]; }
    QVector4D bands4() const { return m_bandVecs[4]; }
    QVector4D bands5() const { return m_bandVecs[5]; }
    QVector4D bands6() const { return m_bandVecs[6]; }
    QVector4D bands7() const { return m_bandVecs[7]; }

    void setLiveSyncEnabled(bool enabled);

    Q_INVOKABLE void sendLivePreview(const QString &qsbPath, const QString &jsonPath,
                                     const QString &name,
                                     const QVariantList &floatSlots,
                                     const QVariantList &colorSlots);
    Q_INVOKABLE void sendStateOnly(const QVariantList &floatSlots,
                                   const QVariantList &colorSlots);
    Q_INVOKABLE void sendReloadAndSelect(const QString &presetId);
    Q_INVOKABLE void sendLiveEnd();

signals:
    void connectedChanged();
    void liveSyncChanged();
    void audioChanged();

private:
    void tryConnect();
    void sendJson(const QByteArray &compactJson);
    void onReadyRead();
    void handleMessage(const QByteArray &line);

    QLocalSocket *m_socket = nullptr;
    QTimer *m_retryTimer = nullptr;
    QByteArray m_rxBuf;

    bool m_connected = false;
    bool m_liveSync = true;
    bool m_playing = false;
    QString m_title;
    QString m_artist;
    QString m_accent = QStringLiteral("#8B5CF6");
    double m_beat = 0.0;
    double m_bass = 0.0;
    double m_mid = 0.0;
    double m_treble = 0.0;
    std::array<QVector4D, 8> m_bandVecs {};
};
