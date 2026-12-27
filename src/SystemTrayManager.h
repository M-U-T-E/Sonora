#pragma once

#include <QIcon>
#include <QObject>
#include <QString>

#ifdef Q_OS_WIN
#include <cstdint>
#endif

// Native Win32 system tray icon + context menu (eliminates Qt6::Widgets ~7.2 MB
// and styles/qmodernwindowsstyle.dll from SonoraApp).
class SystemTrayManager : public QObject {
    Q_OBJECT
public:
    explicit SystemTrayManager(QObject *parent = nullptr);
    ~SystemTrayManager() override;

    static QIcon createAppIcon();
    static constexpr const wchar_t *kTrayClassName = L"SonoraTrayHiddenWindow";
    static constexpr const wchar_t *kTrayWindowTitle = L"SonoraTray";
    static constexpr const wchar_t *kActivateMsgName = L"SonoraAudio.ActivateInstance";
    static constexpr const wchar_t *kSingleInstanceMutexName = L"Local\\SonoraAudio.SingleInstance.Mutex";
    void updateNowPlaying(const QString &title, const QString &artist, bool isPlaying);
    void removeIcon();

signals:
    void showWindowRequested();
    void togglePlayPauseRequested();
    void nextRequested();
    void previousRequested();
    void quitRequested();

private:
#ifdef Q_OS_WIN
    static std::intptr_t __stdcall wndProc(void *hwnd, unsigned int msg,
                                           std::uintptr_t wParam, std::intptr_t lParam);
    void registerTrayIcon();
    void removeTrayIcon();
    void updateTooltip();
    void showContextMenu();

    void *m_hwnd = nullptr;
    void *m_hIcon = nullptr;
    unsigned int m_taskbarCreatedMsg = 0;
    unsigned int m_activateMsg = 0;
    bool m_iconAdded = false;
    QString m_nowPlayingText = QStringLiteral("Sonora — Idle");
    QString m_tooltipText = QStringLiteral("Sonora — Local Music Player");
    bool m_isPlaying = false;
#endif
};
