#include "LayoutManager.h"

#include <QJsonDocument>
#include <QSettings>
#include <algorithm>

LayoutManager::LayoutManager(QObject *parent)
    : QObject(parent) {
    loadState();
}

void LayoutManager::setLeftWidth(int v) {
    v = std::clamp(v, 180, 460);
    if (m_leftWidth == v) return;
    m_leftWidth = v;
    emit layoutChanged();
}

void LayoutManager::setRightWidth(int v) {
    v = std::clamp(v, 260, 560);
    if (m_rightWidth == v) return;
    m_rightWidth = v;
    emit layoutChanged();
}

void LayoutManager::setLeftTopRatio(double v) {
    v = std::clamp(v, 0.2, 0.8);
    if (qFuzzyCompare(m_leftTopRatio, v)) return;
    m_leftTopRatio = v;
    emit layoutChanged();
}

void LayoutManager::setBottomHeight(int v) {
    v = std::clamp(v, 150, 520);
    if (m_bottomHeight == v) return;
    m_bottomHeight = v;
    emit layoutChanged();
}

void LayoutManager::setBottomOpen(bool v) {
    if (m_bottomOpen == v) return;
    m_bottomOpen = v;
    emit layoutChanged();
}

void LayoutManager::setBottomTab(int v) {
    v = std::clamp(v, 0, 3);
    if (m_bottomTab == v) return;
    m_bottomTab = v;
    emit layoutChanged();
}

void LayoutManager::setShowLayers(bool v) {
    if (m_showLayers == v) return;
    m_showLayers = v;
    emit layoutChanged();
}

void LayoutManager::setShowEffects(bool v) {
    if (m_showEffects == v) return;
    m_showEffects = v;
    emit layoutChanged();
}

void LayoutManager::setShowInspector(bool v) {
    if (m_showInspector == v) return;
    m_showInspector = v;
    emit layoutChanged();
}

void LayoutManager::setCleanOutput(bool v) {
    if (m_cleanOutput == v) return;
    m_cleanOutput = v;
    emit layoutChanged();
}

void LayoutManager::setAlwaysOnTop(bool v) {
    if (m_alwaysOnTop == v) return;
    m_alwaysOnTop = v;
    emit layoutChanged();
}

void LayoutManager::setDetachedViewport(bool v) {
    if (m_detachedViewport == v) return;
    m_detachedViewport = v;
    emit layoutChanged();
}

void LayoutManager::setCameraMode(const QString &mode) {
    const QString m = (mode.toLower() == QLatin1String("3d")) ? QStringLiteral("3d") : QStringLiteral("2d");
    if (m_cameraMode == m) return;
    m_cameraMode = m;
    emit layoutChanged();
}

void LayoutManager::setOrbitEnabled(bool v) {
    if (m_orbitEnabled == v) return;
    m_orbitEnabled = v;
    emit layoutChanged();
}

void LayoutManager::toggleBottomDrawer() {
    m_bottomOpen = !m_bottomOpen;
    emit layoutChanged();
}

void LayoutManager::openBottomTab(int tabIndex) {
    m_bottomTab = std::clamp(tabIndex, 0, 3);
    m_bottomOpen = true;
    emit layoutChanged();
}

void LayoutManager::applyPreset(const QString &presetName) {
    m_activePreset = presetName;
    if (presetName == QLatin1String("Shader Coding")) {
        m_showLayers = false;
        m_showEffects = false;
        m_showInspector = true;
        m_rightWidth = 340;
        m_bottomOpen = true;
        m_bottomTab = 0; // GLSL Editor
        m_bottomHeight = 360;
        m_cleanOutput = false;
        m_detachedViewport = false;
    } else if (presetName == QLatin1String("Dual-Monitor")) {
        m_showLayers = true;
        m_showEffects = true;
        m_showInspector = true;
        m_leftWidth = 280;
        m_rightWidth = 380;
        m_bottomOpen = true;
        m_bottomTab = 1; // Content Browser
        m_bottomHeight = 290;
        m_cleanOutput = false;
        m_detachedViewport = true;
    } else if (presetName == QLatin1String("Live Output")) {
        m_showLayers = false;
        m_showEffects = false;
        m_showInspector = false;
        m_bottomOpen = false;
        m_cleanOutput = true;
        m_detachedViewport = false;
    } else {
        // Standard 6-zone studio layout
        m_activePreset = QStringLiteral("Standard");
        m_leftWidth = 252;
        m_rightWidth = 344;
        m_leftTopRatio = 0.50;
        m_bottomHeight = 256;
        m_bottomOpen = false;
        m_bottomTab = 0;
        m_showLayers = true;
        m_showEffects = true;
        m_showInspector = true;
        m_cleanOutput = false;
        m_detachedViewport = false;
    }
    saveState();
    emit layoutChanged();
}

void LayoutManager::resetLayout() {
    m_alwaysOnTop = false;
    m_cameraMode = QStringLiteral("2d");
    m_orbitEnabled = false;
    applyPreset(QStringLiteral("Standard"));
}

QString LayoutManager::toJson() const {
    const QJsonObject obj{
        { QStringLiteral("version"), 1 },
        { QStringLiteral("activePreset"), m_activePreset },
        { QStringLiteral("leftWidth"), m_leftWidth },
        { QStringLiteral("rightWidth"), m_rightWidth },
        { QStringLiteral("leftTopRatio"), m_leftTopRatio },
        { QStringLiteral("bottomHeight"), m_bottomHeight },
        { QStringLiteral("bottomOpen"), m_bottomOpen },
        { QStringLiteral("bottomTab"), m_bottomTab },
        { QStringLiteral("showLayers"), m_showLayers },
        { QStringLiteral("showEffects"), m_showEffects },
        { QStringLiteral("showInspector"), m_showInspector },
        { QStringLiteral("cleanOutput"), m_cleanOutput },
        { QStringLiteral("alwaysOnTop"), m_alwaysOnTop },
        { QStringLiteral("cameraMode"), m_cameraMode },
        { QStringLiteral("orbitEnabled"), m_orbitEnabled }
    };
    return QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

bool LayoutManager::fromJson(const QString &jsonText) {
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(jsonText.toUtf8(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) return false;
    const QJsonObject obj = doc.object();
    m_activePreset = obj.value(QStringLiteral("activePreset")).toString(QStringLiteral("Standard"));
    m_leftWidth = std::clamp(obj.value(QStringLiteral("leftWidth")).toInt(252), 180, 460);
    m_rightWidth = std::clamp(obj.value(QStringLiteral("rightWidth")).toInt(344), 260, 560);
    m_leftTopRatio = std::clamp(obj.value(QStringLiteral("leftTopRatio")).toDouble(0.50), 0.2, 0.8);
    m_bottomHeight = std::clamp(obj.value(QStringLiteral("bottomHeight")).toInt(256), 150, 520);
    m_bottomOpen = obj.value(QStringLiteral("bottomOpen")).toBool(false);
    m_bottomTab = std::clamp(obj.value(QStringLiteral("bottomTab")).toInt(0), 0, 3);
    m_showLayers = obj.value(QStringLiteral("showLayers")).toBool(true);
    m_showEffects = obj.value(QStringLiteral("showEffects")).toBool(true);
    m_showInspector = obj.value(QStringLiteral("showInspector")).toBool(true);
    m_cleanOutput = obj.value(QStringLiteral("cleanOutput")).toBool(false);
    m_alwaysOnTop = obj.value(QStringLiteral("alwaysOnTop")).toBool(false);
    m_cameraMode = (obj.value(QStringLiteral("cameraMode")).toString() == QLatin1String("3d"))
        ? QStringLiteral("3d") : QStringLiteral("2d");
    m_orbitEnabled = obj.value(QStringLiteral("orbitEnabled")).toBool(false);
    m_detachedViewport = false; // always launch docked safely
    emit layoutChanged();
    return true;
}

void LayoutManager::saveState() const {
    QSettings s;
    s.setValue(QString::fromLatin1(kSettingsKey), toJson());
}

void LayoutManager::loadState() {
    QSettings s;
    const QString raw = s.value(QString::fromLatin1(kSettingsKey)).toString();
    if (!raw.isEmpty()) fromJson(raw);
}
