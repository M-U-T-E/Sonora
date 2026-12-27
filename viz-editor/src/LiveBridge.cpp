#include "LiveBridge.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include <QTimer>

LiveBridge::LiveBridge(QObject *parent)
    : QObject(parent),
      m_socket(new QLocalSocket(this)),
      m_retryTimer(new QTimer(this)) {
    connect(m_socket, &QLocalSocket::connected, this, [this]() {
        m_connected = true;
        m_retryTimer->stop();
        emit connectedChanged();
    });
    connect(m_socket, &QLocalSocket::disconnected, this, [this]() {
        const bool was = m_connected;
        m_connected = false;
        m_playing = false;
        if (was) emit connectedChanged();
        emit audioChanged();
        if (!m_retryTimer->isActive()) m_retryTimer->start();
    });
    connect(m_socket, &QLocalSocket::readyRead, this, &LiveBridge::onReadyRead);
    connect(m_socket, &QLocalSocket::errorOccurred, this, [this](QLocalSocket::LocalSocketError) {
        if (!m_connected && !m_retryTimer->isActive()) m_retryTimer->start();
    });

    m_retryTimer->setInterval(1500);
    connect(m_retryTimer, &QTimer::timeout, this, &LiveBridge::tryConnect);
    tryConnect();
}

LiveBridge::~LiveBridge() {
    if (m_connected) {
        sendLiveEnd();
        m_socket->flush();
    }
}

void LiveBridge::tryConnect() {
    if (m_connected) return;
    if (m_socket->state() == QLocalSocket::ConnectingState) return;
    m_socket->connectToServer(QString::fromLatin1(kServerName));
}

void LiveBridge::setLiveSyncEnabled(bool enabled) {
    if (m_liveSync == enabled) return;
    m_liveSync = enabled;
    if (!m_liveSync && m_connected) sendLiveEnd();
    emit liveSyncChanged();
}

void LiveBridge::sendJson(const QByteArray &compactJson) {
    if (!m_connected || m_socket->state() != QLocalSocket::ConnectedState) return;
    m_socket->write(compactJson);
    m_socket->write("\n", 1);
}

void LiveBridge::sendLivePreview(const QString &qsbPath, const QString &jsonPath,
                                 const QString &name,
                                 const QVariantList &floatSlots,
                                 const QVariantList &colorSlots) {
    if (!m_liveSync || !m_connected) return;
    QJsonObject obj;
    obj.insert(QStringLiteral("t"), QStringLiteral("live"));
    obj.insert(QStringLiteral("qsbPath"), qsbPath);
    obj.insert(QStringLiteral("jsonPath"), jsonPath);
    obj.insert(QStringLiteral("name"), name);
    obj.insert(QStringLiteral("p"), QJsonArray::fromVariantList(floatSlots));
    obj.insert(QStringLiteral("c"), QJsonArray::fromVariantList(colorSlots));
    sendJson(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

void LiveBridge::sendStateOnly(const QVariantList &floatSlots,
                               const QVariantList &colorSlots) {
    if (!m_liveSync || !m_connected) return;
    QJsonObject obj;
    obj.insert(QStringLiteral("t"), QStringLiteral("params"));
    obj.insert(QStringLiteral("p"), QJsonArray::fromVariantList(floatSlots));
    obj.insert(QStringLiteral("c"), QJsonArray::fromVariantList(colorSlots));
    sendJson(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

void LiveBridge::sendReloadAndSelect(const QString &presetId) {
    if (!m_connected) return;
    QJsonObject obj;
    obj.insert(QStringLiteral("t"), QStringLiteral("reload"));
    obj.insert(QStringLiteral("select"), presetId);
    sendJson(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

void LiveBridge::sendLiveEnd() {
    if (!m_connected) return;
    QJsonObject obj;
    obj.insert(QStringLiteral("t"), QStringLiteral("live_end"));
    sendJson(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

void LiveBridge::onReadyRead() {
    m_rxBuf.append(m_socket->readAll());
    while (true) {
        const qsizetype nl = m_rxBuf.indexOf('\n');
        if (nl < 0) break;
        const QByteArray line = m_rxBuf.left(nl).trimmed();
        m_rxBuf.remove(0, nl + 1);
        if (!line.isEmpty()) handleMessage(line);
    }
}

void LiveBridge::handleMessage(const QByteArray &line) {
    const QJsonDocument doc = QJsonDocument::fromJson(line);
    if (!doc.isObject()) return;
    const QJsonObject obj = doc.object();
    if (obj.value(QStringLiteral("t")).toString() != QLatin1String("audio")) return;

    m_playing = obj.value(QStringLiteral("playing")).toBool();
    m_title = obj.value(QStringLiteral("title")).toString();
    m_artist = obj.value(QStringLiteral("artist")).toString();
    const QString acc = obj.value(QStringLiteral("accent")).toString();
    if (!acc.isEmpty()) m_accent = acc;
    m_beat = obj.value(QStringLiteral("beat")).toDouble();
    m_bass = obj.value(QStringLiteral("bass")).toDouble();
    m_mid = obj.value(QStringLiteral("mid")).toDouble();
    m_treble = obj.value(QStringLiteral("treble")).toDouble();

    const QJsonArray arr = obj.value(QStringLiteral("bands")).toArray();
    for (int g = 0; g < 8; ++g) {
        const int b = g * 4;
        m_bandVecs[g] = QVector4D(
            static_cast<float>(arr.size() > b + 0 ? arr[b + 0].toDouble() : 0.0),
            static_cast<float>(arr.size() > b + 1 ? arr[b + 1].toDouble() : 0.0),
            static_cast<float>(arr.size() > b + 2 ? arr[b + 2].toDouble() : 0.0),
            static_cast<float>(arr.size() > b + 3 ? arr[b + 3].toDouble() : 0.0));
    }
    emit audioChanged();
}
