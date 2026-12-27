#include "SystemTrayManager.h"

#include <QImage>
#include <QMetaObject>
#include <QPixmap>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#include <algorithm>
#include <cstring>

namespace {
constexpr UINT kTrayIconId = 1;
constexpr UINT kTrayCallbackMsg = WM_APP + 101;

constexpr UINT kCmdShow = 1001;
constexpr UINT kCmdPlayPause = 1002;
constexpr UINT kCmdPrev = 1003;
constexpr UINT kCmdNext = 1004;
constexpr UINT kCmdQuit = 1005;

SystemTrayManager *g_trayInstance = nullptr;
} // namespace
#endif

QIcon SystemTrayManager::createAppIcon() {
    const QImage base(QStringLiteral(":/assets/sonora-logo.png"));
    if (!base.isNull()) {
        QIcon icon;
        for (int sz : {16, 20, 24, 32, 40, 48, 64, 128, 256}) {
            icon.addPixmap(QPixmap::fromImage(
                base.scaled(sz, sz, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
        }
        return icon;
    }
    return QIcon();
}

#ifdef Q_OS_WIN
std::intptr_t __stdcall SystemTrayManager::wndProc(void *hwndPtr, unsigned int msg,
                                                   std::uintptr_t wParam, std::intptr_t lParam) {
    HWND hwnd = static_cast<HWND>(hwndPtr);
    if (g_trayInstance) {
        if (msg == kTrayCallbackMsg) {
            const UINT event = LOWORD(static_cast<DWORD>(lParam));
            switch (event) {
            case WM_LBUTTONUP:
            case WM_LBUTTONDBLCLK:
                QMetaObject::invokeMethod(g_trayInstance, &SystemTrayManager::showWindowRequested,
                                          Qt::QueuedConnection);
                return 0;
            case WM_RBUTTONUP:
            case WM_CONTEXTMENU:
                QMetaObject::invokeMethod(g_trayInstance, &SystemTrayManager::showContextMenu,
                                          Qt::QueuedConnection);
                return 0;
            default:
                break;
            }
        } else if (g_trayInstance->m_activateMsg != 0
                   && msg == g_trayInstance->m_activateMsg) {
            QMetaObject::invokeMethod(g_trayInstance, &SystemTrayManager::showWindowRequested,
                                      Qt::QueuedConnection);
            return 0;
        } else if (g_trayInstance->m_taskbarCreatedMsg != 0
                   && msg == g_trayInstance->m_taskbarCreatedMsg) {
            g_trayInstance->m_iconAdded = false;
            g_trayInstance->registerTrayIcon();
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

SystemTrayManager::SystemTrayManager(QObject *parent)
    : QObject(parent) {
    g_trayInstance = this;
    m_taskbarCreatedMsg = RegisterWindowMessageW(L"TaskbarCreated");
    m_activateMsg = RegisterWindowMessageW(kActivateMsgName);

    HINSTANCE hInst = GetModuleHandleW(nullptr);
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = reinterpret_cast<WNDPROC>(&SystemTrayManager::wndProc);
    wc.hInstance = hInst;
    wc.lpszClassName = kTrayClassName;
    RegisterClassExW(&wc);

    // Top-level unshown window (not HWND_MESSAGE) so TaskbarCreated broadcasts arrive.
    HWND hwnd = CreateWindowExW(
        0, kTrayClassName, kTrayWindowTitle, WS_OVERLAPPED,
        0, 0, 0, 0, nullptr, nullptr, hInst, nullptr);
    if (!hwnd) return;
    m_hwnd = hwnd;

    const int cx = GetSystemMetrics(SM_CXSMICON);
    const int cy = GetSystemMetrics(SM_CYSMICON);
    m_hIcon = LoadImageW(hInst, L"IDI_ICON1", IMAGE_ICON, cx, cy, LR_DEFAULTCOLOR);
    if (!m_hIcon) {
        m_hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    }

    registerTrayIcon();
}

SystemTrayManager::~SystemTrayManager() {
    removeTrayIcon();
    if (m_hIcon) {
        DestroyIcon(static_cast<HICON>(m_hIcon));
        m_hIcon = nullptr;
    }
    if (m_hwnd) {
        DestroyWindow(static_cast<HWND>(m_hwnd));
        m_hwnd = nullptr;
    }
    if (g_trayInstance == this) {
        g_trayInstance = nullptr;
    }
}

void SystemTrayManager::registerTrayIcon() {
    if (!m_hwnd) return;
    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = static_cast<HWND>(m_hwnd);
    nid.uID = kTrayIconId;
    nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    nid.uCallbackMessage = kTrayCallbackMsg;
    nid.hIcon = static_cast<HICON>(m_hIcon);
    const int copyLen = std::min<int>(static_cast<int>(m_tooltipText.size()),
                                      static_cast<int>(std::size(nid.szTip)) - 1);
    if (copyLen > 0) {
        std::memcpy(nid.szTip, m_tooltipText.utf16(), static_cast<size_t>(copyLen) * sizeof(wchar_t));
    }
    nid.szTip[copyLen] = L'\0';
    m_iconAdded = Shell_NotifyIconW(NIM_ADD, &nid) != FALSE;
}

void SystemTrayManager::removeIcon() {
#ifdef Q_OS_WIN
    removeTrayIcon();
#endif
}

void SystemTrayManager::removeTrayIcon() {
    if (!m_hwnd || !m_iconAdded) return;
    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = static_cast<HWND>(m_hwnd);
    nid.uID = kTrayIconId;
    Shell_NotifyIconW(NIM_DELETE, &nid);
    m_iconAdded = false;
}

void SystemTrayManager::updateTooltip() {
    if (!m_hwnd || !m_iconAdded) return;
    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = static_cast<HWND>(m_hwnd);
    nid.uID = kTrayIconId;
    nid.uFlags = NIF_TIP;
    const int copyLen = std::min<int>(static_cast<int>(m_tooltipText.size()),
                                      static_cast<int>(std::size(nid.szTip)) - 1);
    if (copyLen > 0) {
        std::memcpy(nid.szTip, m_tooltipText.utf16(), static_cast<size_t>(copyLen) * sizeof(wchar_t));
    }
    nid.szTip[copyLen] = L'\0';
    Shell_NotifyIconW(NIM_MODIFY, &nid);
}

void SystemTrayManager::showContextMenu() {
    if (!m_hwnd) return;
    HMENU menu = CreatePopupMenu();
    if (!menu) return;

    AppendMenuW(menu, MF_STRING | MF_DISABLED | MF_GRAYED, 0,
                reinterpret_cast<LPCWSTR>(m_nowPlayingText.utf16()));
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, kCmdShow, L"Show Sonora");
    AppendMenuW(menu, MF_STRING, kCmdPlayPause, m_isPlaying ? L"Pause" : L"Play");
    AppendMenuW(menu, MF_STRING, kCmdPrev, L"Previous Track");
    AppendMenuW(menu, MF_STRING, kCmdNext, L"Next Track");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, kCmdQuit, L"Quit");

    POINT pt{};
    GetCursorPos(&pt);
    HWND hwnd = static_cast<HWND>(m_hwnd);
    SetForegroundWindow(hwnd);
    // TPM_RETURNCMD avoids nested WM_COMMAND re-entrancy inside wndProc so
    // QCoreApplication::quit() always exits the Qt event loop reliably.
    const UINT cmd = static_cast<UINT>(TrackPopupMenuEx(
        menu,
        TPM_RIGHTBUTTON | TPM_BOTTOMALIGN | TPM_RETURNCMD | TPM_NONOTIFY,
        pt.x, pt.y, hwnd, nullptr));
    PostMessageW(hwnd, WM_NULL, 0, 0);
    DestroyMenu(menu);

    switch (cmd) {
    case kCmdShow:
        emit showWindowRequested();
        break;
    case kCmdPlayPause:
        emit togglePlayPauseRequested();
        break;
    case kCmdPrev:
        emit previousRequested();
        break;
    case kCmdNext:
        emit nextRequested();
        break;
    case kCmdQuit:
        removeTrayIcon();
        emit quitRequested();
        break;
    default:
        break;
    }
}

void SystemTrayManager::updateNowPlaying(const QString &title, const QString &artist, bool isPlaying) {
    m_isPlaying = isPlaying;
    m_nowPlayingText = title + QStringLiteral(" — ") + artist;
    m_tooltipText = QStringLiteral("Sonora: ") + m_nowPlayingText;
    updateTooltip();
}
#else
SystemTrayManager::SystemTrayManager(QObject *parent) : QObject(parent) {}
SystemTrayManager::~SystemTrayManager() = default;
void SystemTrayManager::updateNowPlaying(const QString &, const QString &, bool) {}
#endif
