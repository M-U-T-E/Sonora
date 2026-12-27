#include "MediaKeysFilter.h"

#ifdef Q_OS_WIN
#include <windows.h>

namespace {
constexpr int kHotkeyPlayPause = 1001;
constexpr int kHotkeyNext      = 1002;
constexpr int kHotkeyPrev      = 1003;
constexpr int kHotkeyStop      = 1004;
}
#endif

MediaKeysFilter::MediaKeysFilter(QObject *parent)
    : QObject(parent) {
#ifdef Q_OS_WIN
    const bool ok1 = RegisterHotKey(nullptr, kHotkeyPlayPause, MOD_NOREPEAT, VK_MEDIA_PLAY_PAUSE) != 0;
    const bool ok2 = RegisterHotKey(nullptr, kHotkeyNext,      MOD_NOREPEAT, VK_MEDIA_NEXT_TRACK) != 0;
    const bool ok3 = RegisterHotKey(nullptr, kHotkeyPrev,      MOD_NOREPEAT, VK_MEDIA_PREV_TRACK) != 0;
    const bool ok4 = RegisterHotKey(nullptr, kHotkeyStop,      MOD_NOREPEAT, VK_MEDIA_STOP)       != 0;
    m_active = ok1 || ok2 || ok3 || ok4;
#endif
}

MediaKeysFilter::~MediaKeysFilter() {
#ifdef Q_OS_WIN
    UnregisterHotKey(nullptr, kHotkeyPlayPause);
    UnregisterHotKey(nullptr, kHotkeyNext);
    UnregisterHotKey(nullptr, kHotkeyPrev);
    UnregisterHotKey(nullptr, kHotkeyStop);
#endif
}

bool MediaKeysFilter::nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result) {
    Q_UNUSED(result);
#ifdef Q_OS_WIN
    if (eventType == "windows_generic_MSG" || eventType == "windows_dispatcher_MSG") {
        auto *msg = static_cast<MSG *>(message);
        if (msg && msg->message == WM_HOTKEY) {
            switch (static_cast<int>(msg->wParam)) {
            case kHotkeyPlayPause: emit playPausePressed(); return true;
            case kHotkeyNext:      emit nextPressed();      return true;
            case kHotkeyPrev:      emit previousPressed();  return true;
            case kHotkeyStop:      emit stopPressed();      return true;
            default: break;
            }
        }
    }
#else
    Q_UNUSED(eventType);
    Q_UNUSED(message);
#endif
    return false;
}
