#pragma once

#include <QJsonObject>
#include <QObject>
#include <QString>

// Persists and restores the 6-zone studio docking layout via QSettings JSON
// (toJson() / fromJson()), supports 1-click workspace presets, and Reset Layout.
class LayoutManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString activePreset READ activePreset NOTIFY layoutChanged)
    Q_PROPERTY(int leftWidth READ leftWidth WRITE setLeftWidth NOTIFY layoutChanged)
    Q_PROPERTY(int rightWidth READ rightWidth WRITE setRightWidth NOTIFY layoutChanged)
    Q_PROPERTY(double leftTopRatio READ leftTopRatio WRITE setLeftTopRatio NOTIFY layoutChanged)
    Q_PROPERTY(int bottomHeight READ bottomHeight WRITE setBottomHeight NOTIFY layoutChanged)
    Q_PROPERTY(bool bottomOpen READ bottomOpen WRITE setBottomOpen NOTIFY layoutChanged)
    Q_PROPERTY(int bottomTab READ bottomTab WRITE setBottomTab NOTIFY layoutChanged)
    Q_PROPERTY(bool showLayers READ showLayers WRITE setShowLayers NOTIFY layoutChanged)
    Q_PROPERTY(bool showEffects READ showEffects WRITE setShowEffects NOTIFY layoutChanged)
    Q_PROPERTY(bool showInspector READ showInspector WRITE setShowInspector NOTIFY layoutChanged)
    Q_PROPERTY(bool cleanOutput READ cleanOutput WRITE setCleanOutput NOTIFY layoutChanged)
    Q_PROPERTY(bool alwaysOnTop READ alwaysOnTop WRITE setAlwaysOnTop NOTIFY layoutChanged)
    Q_PROPERTY(bool detachedViewport READ detachedViewport WRITE setDetachedViewport NOTIFY layoutChanged)
    Q_PROPERTY(QString cameraMode READ cameraMode WRITE setCameraMode NOTIFY layoutChanged)
    Q_PROPERTY(bool orbitEnabled READ orbitEnabled WRITE setOrbitEnabled NOTIFY layoutChanged)

public:
    explicit LayoutManager(QObject *parent = nullptr);

    QString activePreset() const { return m_activePreset; }
    int leftWidth() const { return m_leftWidth; }
    int rightWidth() const { return m_rightWidth; }
    double leftTopRatio() const { return m_leftTopRatio; }
    int bottomHeight() const { return m_bottomHeight; }
    bool bottomOpen() const { return m_bottomOpen; }
    int bottomTab() const { return m_bottomTab; }
    bool showLayers() const { return m_showLayers; }
    bool showEffects() const { return m_showEffects; }
    bool showInspector() const { return m_showInspector; }
    bool cleanOutput() const { return m_cleanOutput; }
    bool alwaysOnTop() const { return m_alwaysOnTop; }
    bool detachedViewport() const { return m_detachedViewport; }
    QString cameraMode() const { return m_cameraMode; }
    bool orbitEnabled() const { return m_orbitEnabled; }

    void setLeftWidth(int v);
    void setRightWidth(int v);
    void setLeftTopRatio(double v);
    void setBottomHeight(int v);
    void setBottomOpen(bool v);
    void setBottomTab(int v);
    void setShowLayers(bool v);
    void setShowEffects(bool v);
    void setShowInspector(bool v);
    void setCleanOutput(bool v);
    void setAlwaysOnTop(bool v);
    void setDetachedViewport(bool v);
    void setCameraMode(const QString &mode);
    void setOrbitEnabled(bool v);

    Q_INVOKABLE void applyPreset(const QString &presetName);
    Q_INVOKABLE void resetLayout();
    Q_INVOKABLE void toggleBottomDrawer();
    Q_INVOKABLE void openBottomTab(int tabIndex);
    Q_INVOKABLE void saveState() const;
    Q_INVOKABLE void loadState();

    Q_INVOKABLE QString toJson() const;
    Q_INVOKABLE bool fromJson(const QString &jsonText);

signals:
    void layoutChanged();

private:
    static constexpr const char *kSettingsKey = "studio/dockLayoutJson";

    QString m_activePreset = QStringLiteral("Standard");
    int m_leftWidth = 252;
    int m_rightWidth = 344;
    double m_leftTopRatio = 0.50;
    int m_bottomHeight = 256;
    bool m_bottomOpen = false;
    int m_bottomTab = 0; // 0=GLSL, 1=Content Browser, 2=Console, 3=Audio FFT
    bool m_showLayers = true;
    bool m_showEffects = true;
    bool m_showInspector = true;
    bool m_cleanOutput = false;
    bool m_alwaysOnTop = false;
    bool m_detachedViewport = false;
    QString m_cameraMode = QStringLiteral("2d");
    bool m_orbitEnabled = false;
};
