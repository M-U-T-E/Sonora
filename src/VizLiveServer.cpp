#include "VizLiveServer.h"
#include "AppSettings.h"
#include "ShaderPresetManager.h"
#include "SpectrumAnalyzer.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>

VizLiveServer::VizLiveServer(ShaderPresetManager *presets,
                             SpectrumAnalyzer *analyzer,
                             AppSettings *settings,
                             QObject *parent)
    : QObject(parent),
      m_presets(presets),
      m_analyzer(analyzer),
      m_settings(settings),
      m_server(new QLocalServer(this)) {
    QLocalServer::removeServer(QString::fromLatin1(kServerName));
    connect(m_server, &QLocalServer::newConnection, this, &VizLiveServer::onNewConnection);
    m_server->listen(QString::fromLatin1(kServerName));

    // Only serializes/sends while an editor client is actively connected.
    connect(m_analyzer, &SpectrumAnalyzer::spectrumChanged, this, [this]() {
        if (m_client) sendAudioSnapshot();
    });
}

VizLiveServer::~VizLiveServer() {
    if (m_client) {
        m_client->disconnect(this);
        m_client->close();
        m_client = nullptr;
    }
    if (m_server) {
        m_server->close();
    }
}

void VizLiveServer::updateNowPlayingMeta(const QString &title, const QString &artist, bool playing) {
    m_title = title;
    m_artist = artist;
    m_playing = playing;
    if (m_client) sendAudioSnapshot();
}

void VizLiveServer::onNewConnection() {
    while (m_server->hasPendingConnections()) {
        QLocalSocket *sock = m_server->nextPendingConnection();
        if (m_client) {
            m_client->disconnect(this);
            m_client->abort();
            m_client->deleteLater();
        }
        m_client = sock;
        m_rxBuf.clear();
        connect(m_client, &QLocalSocket::readyRead, this, &VizLiveServer::onClientReadyRead);
        connect(m_client, &QLocalSocket::disconnected, this, &VizLiveServer::onClientDisconnected);
        emit editorConnectedChanged();
        sendAudioSnapshot();
    }
}

void VizLiveServer::onClientReadyRead() {
    if (!m_client) return;
    m_rxBuf.append(m_client->readAll());
    while (true) {
        const qsizetype nl = m_rxBuf.indexOf('\n');
        if (nl < 0) break;
        const QByteArray line = m_rxBuf.left(nl).trimmed();
        m_rxBuf.remove(0, nl + 1);
        if (!line.isEmpty()) handleMessage(line);
    }
}

void VizLiveServer::onClientDisconnected() {
    if (m_client) {
        m_client->deleteLater();
        m_client = nullptr;
    }
    m_rxBuf.clear();
    if (m_presets) m_presets->clearLivePreview();
    emit editorConnectedChanged();
}

void VizLiveServer::handleMessage(const QByteArray &line) {
    const QJsonDocument doc = QJsonDocument::fromJson(line);
    if (!doc.isObject()) return;
    const QJsonObject obj = doc.object();
    const QString type = obj.value(QStringLiteral("t")).toString();

    if (type == QLatin1String("live") || type == QLatin1String("params")) {
        std::array<float, ShaderPresetManager::kMaxFloatSlots> floatSlots {};
        std::array<QColor, ShaderPresetManager::kColorSlots> colorSlots {
            QColor(QStringLiteral("#8B5CF6")),
            QColor(QStringLiteral("#22D3EE")),
            QColor(QStringLiteral("#F472B6")),
            QColor(QStringLiteral("#070812"))
        };
        const QJsonArray pa = obj.contains(QStringLiteral("p"))
            ? obj.value(QStringLiteral("p")).toArray()
            : obj.value(QStringLiteral("params")).toArray();
        for (int i = 0; i < pa.size() && i < ShaderPresetManager::kMaxFloatSlots; ++i) {
            floatSlots[i] = static_cast<float>(pa[i].toDouble(0.0));
        }
        const QJsonArray ca = obj.value(QStringLiteral("c")).toArray();
        for (int i = 0; i < ca.size() && i < ShaderPresetManager::kColorSlots; ++i) {
            const QColor c(ca[i].toString());
            if (c.isValid()) colorSlots[i] = c;
        }
        if (type == QLatin1String("live")) {
            const QString qsbPath = obj.value(QStringLiteral("qsbPath")).toString();
            const QString jsonPath = obj.value(QStringLiteral("jsonPath")).toString();
            const QString name = obj.value(QStringLiteral("name")).toString(QStringLiteral("Live Preview"));
            if (m_presets && !qsbPath.isEmpty()) {
                m_presets->applyLivePreview(qsbPath, jsonPath, name, floatSlots, colorSlots);
                emit livePreviewRequested();
            }
        } else if (m_presets) {
            m_presets->setLiveState(floatSlots, colorSlots);
        }
    } else if (type == QLatin1String("reload")) {
        const QString selectId = obj.value(QStringLiteral("select")).toString();
        if (m_presets) {
            m_presets->clearLivePreview();
            m_presets->refreshPresets();
        }
        if (m_settings && !selectId.isEmpty()) {
            m_settings->setVisualizerShaderId(selectId);
            emit livePreviewRequested();
        }
    } else if (type == QLatin1String("live_end")) {
        if (m_presets) m_presets->clearLivePreview();
    } else if (type == QLatin1String("ping")) {
        sendAudioSnapshot();
    }
}

void VizLiveServer::sendAudioSnapshot() {
    if (!m_client || m_client->state() != QLocalSocket::ConnectedState) return;

    std::array<float, SpectrumAnalyzer::kBandCount> bands {};
    float beat = 0.0f;
    m_analyzer->copySnapshot(bands, beat);

    QJsonArray bandArr;
    for (float v : bands) bandArr.append(static_cast<double>(qRound(v * 1000.0f)) / 1000.0);

    QJsonObject msg;
    msg.insert(QStringLiteral("t"), QStringLiteral("audio"));
    msg.insert(QStringLiteral("playing"), m_playing);
    msg.insert(QStringLiteral("title"), m_title);
    msg.insert(QStringLiteral("artist"), m_artist);
    msg.insert(QStringLiteral("beat"), static_cast<double>(qRound(beat * 1000.0f)) / 1000.0);
    msg.insert(QStringLiteral("bass"), static_cast<double>(qRound(m_analyzer->bassEnergy() * 1000.0)) / 1000.0);
    msg.insert(QStringLiteral("mid"), static_cast<double>(qRound(m_analyzer->midEnergy() * 1000.0)) / 1000.0);
    msg.insert(QStringLiteral("treble"), static_cast<double>(qRound(m_analyzer->trebleEnergy() * 1000.0)) / 1000.0);
    if (m_settings) {
        msg.insert(QStringLiteral("accent"), m_settings->accentColor());
    }
    msg.insert(QStringLiteral("bands"), bandArr);

    m_client->write(QJsonDocument(msg).toJson(QJsonDocument::Compact));
    m_client->write("\n", 1);
}
