#include "SystemMediaControls.h"
#include "AppSettings.h"
#include "AudioEngine.h"

#include <QDir>
#include <QFileInfo>
#include <QMetaObject>
#include <QWindow>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <eventtoken.h>
#include <inspectable.h>
#include <objbase.h>
#include <roapi.h>
#include <winstring.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <mutex>

// ============================================================================
// Minimal Windows Runtime ABI declarations (avoids C++/WinRT / SDK headers so
// the MinGW build stays self-contained). Method order mirrors Windows.Media.
//
// IMPORTANT: these interfaces must have external linkage (not an anonymous
// namespace). GCC treats types in an anonymous namespace as impossible to
// derive from, devirtualizes their calls and emits __cxa_pure_virtual stubs.
// ============================================================================
namespace winrt_abi {

struct IUnknownAbi {
    virtual HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppvObject) = 0;
    virtual ULONG STDMETHODCALLTYPE AddRef() = 0;
    virtual ULONG STDMETHODCALLTYPE Release() = 0;
};

struct IAsyncInfo : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_Id(UINT32 *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Status(int *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_ErrorCode(HRESULT *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE Cancel() = 0;
    virtual HRESULT STDMETHODCALLTYPE Close() = 0;
};

template <typename T>
struct IAsyncOperation : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE put_Completed(IUnknownAbi *handler) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Completed(IUnknownAbi **handler) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetResults(T *results) = 0;
};

struct ISystemMediaTransportControlsDisplayUpdater;
struct IMusicDisplayProperties;
struct IRandomAccessStreamReference;
struct ISystemMediaTransportControlsTimelineProperties;
struct ISystemMediaTransportControlsButtonPressedEventArgs;
struct IPlaybackPositionChangeRequestedEventArgs;

struct ISystemMediaTransportControlsInterop : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE GetForWindow(HWND appWindow, REFIID riid,
                                                   void **mediaTransportControl) = 0;
};

struct ISystemMediaTransportControls : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_PlaybackStatus(int *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_PlaybackStatus(int value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_DisplayUpdater(
        ISystemMediaTransportControlsDisplayUpdater **value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_SoundLevel(int *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_IsEnabled(unsigned char *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_IsEnabled(unsigned char value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_IsPlayEnabled(unsigned char *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_IsPlayEnabled(unsigned char value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_IsStopEnabled(unsigned char *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_IsStopEnabled(unsigned char value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_IsPauseEnabled(unsigned char *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_IsPauseEnabled(unsigned char value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_IsRecordEnabled(unsigned char *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_IsRecordEnabled(unsigned char value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_IsFastForwardEnabled(unsigned char *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_IsFastForwardEnabled(unsigned char value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_IsRewindEnabled(unsigned char *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_IsRewindEnabled(unsigned char value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_IsPreviousEnabled(unsigned char *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_IsPreviousEnabled(unsigned char value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_IsNextEnabled(unsigned char *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_IsNextEnabled(unsigned char value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_IsChannelUpEnabled(unsigned char *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_IsChannelUpEnabled(unsigned char value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_IsChannelDownEnabled(unsigned char *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_IsChannelDownEnabled(unsigned char value) = 0;
    virtual HRESULT STDMETHODCALLTYPE add_ButtonPressed(IUnknownAbi *handler,
                                                        EventRegistrationToken *token) = 0;
    virtual HRESULT STDMETHODCALLTYPE remove_ButtonPressed(EventRegistrationToken token) = 0;
    virtual HRESULT STDMETHODCALLTYPE add_PropertyChanged(IUnknownAbi *handler,
                                                          EventRegistrationToken *token) = 0;
    virtual HRESULT STDMETHODCALLTYPE remove_PropertyChanged(EventRegistrationToken token) = 0;
};

struct ISystemMediaTransportControls2 : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_AutoRepeatMode(int *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_AutoRepeatMode(int value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_ShuffleEnabled(unsigned char *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_ShuffleEnabled(unsigned char value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_PlaybackRate(double *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_PlaybackRate(double value) = 0;
    virtual HRESULT STDMETHODCALLTYPE UpdateTimelineProperties(
        ISystemMediaTransportControlsTimelineProperties *timelineProperties) = 0;
    virtual HRESULT STDMETHODCALLTYPE add_PlaybackPositionChangeRequested(
        IUnknownAbi *handler, EventRegistrationToken *token) = 0;
    virtual HRESULT STDMETHODCALLTYPE remove_PlaybackPositionChangeRequested(
        EventRegistrationToken token) = 0;
    virtual HRESULT STDMETHODCALLTYPE add_PlaybackRateChangeRequested(
        IUnknownAbi *handler, EventRegistrationToken *token) = 0;
    virtual HRESULT STDMETHODCALLTYPE remove_PlaybackRateChangeRequested(
        EventRegistrationToken token) = 0;
    virtual HRESULT STDMETHODCALLTYPE add_ShuffleEnabledChangeRequested(
        IUnknownAbi *handler, EventRegistrationToken *token) = 0;
    virtual HRESULT STDMETHODCALLTYPE remove_ShuffleEnabledChangeRequested(
        EventRegistrationToken token) = 0;
    virtual HRESULT STDMETHODCALLTYPE add_AutoRepeatModeChangeRequested(
        IUnknownAbi *handler, EventRegistrationToken *token) = 0;
    virtual HRESULT STDMETHODCALLTYPE remove_AutoRepeatModeChangeRequested(
        EventRegistrationToken token) = 0;
};

struct ISystemMediaTransportControlsDisplayUpdater : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_Type(int *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Type(int value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_AppMediaId(HSTRING *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_AppMediaId(HSTRING value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Thumbnail(IRandomAccessStreamReference **value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Thumbnail(IRandomAccessStreamReference *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_MusicProperties(IMusicDisplayProperties **value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_VideoProperties(IInspectable **value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_ImageProperties(IInspectable **value) = 0;
    virtual HRESULT STDMETHODCALLTYPE CopyFromFileAsync(int type, IInspectable *source,
                                                        IInspectable **operation) = 0;
    virtual HRESULT STDMETHODCALLTYPE ClearAll() = 0;
    virtual HRESULT STDMETHODCALLTYPE Update() = 0;
};

struct IMusicDisplayProperties : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_Title(HSTRING *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Title(HSTRING value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_AlbumArtist(HSTRING *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_AlbumArtist(HSTRING value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Artist(HSTRING *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Artist(HSTRING value) = 0;
};

struct IMusicDisplayProperties2 : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_AlbumTitle(HSTRING *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_AlbumTitle(HSTRING value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_TrackNumber(UINT32 *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_TrackNumber(UINT32 value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Genres(IInspectable **value) = 0;
};

struct ISystemMediaTransportControlsTimelineProperties : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_StartTime(INT64 *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_StartTime(INT64 value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_EndTime(INT64 *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_EndTime(INT64 value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_MinSeekTime(INT64 *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_MinSeekTime(INT64 value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_MaxSeekTime(INT64 *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_MaxSeekTime(INT64 value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Position(INT64 *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Position(INT64 value) = 0;
};

struct ISystemMediaTransportControlsButtonPressedEventArgs : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_Button(int *value) = 0;
};

struct IPlaybackPositionChangeRequestedEventArgs : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_RequestedPlaybackPosition(INT64 *value) = 0;
};

struct IShuffleEnabledChangeRequestedEventArgs : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_RequestedShuffleEnabled(unsigned char *value) = 0;
};

struct IAutoRepeatModeChangeRequestedEventArgs : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_RequestedAutoRepeatMode(int *value) = 0;
};

struct IRandomAccessStreamReference : public IInspectable {};

struct IRandomAccessStreamReferenceStatics : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE CreateFromFile(
        IInspectable *file, IRandomAccessStreamReference **streamReference) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateFromUri(
        IInspectable *uri, IRandomAccessStreamReference **streamReference) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateFromStream(
        IInspectable *stream, IRandomAccessStreamReference **streamReference) = 0;
};

// Windows.Storage.StorageFile statics (only GetFileFromPathAsync is needed).
struct IStorageFileStatics : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE GetFileFromPathAsync(
        HSTRING path, IAsyncOperation<IInspectable *> **operation) = 0;
};

} // namespace winrt_abi

using namespace winrt_abi;

namespace {

#define SONORA_IID(name, l, w1, w2, b1, b2, b3, b4, b5, b6, b7, b8) \
    const IID name = { l, w1, w2, { b1, b2, b3, b4, b5, b6, b7, b8 } }

SONORA_IID(kIID_IAsyncInfo, 0x00000036, 0x0000, 0x0000, 0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46);
SONORA_IID(kIID_IUnknown, 0x00000000, 0x0000, 0x0000, 0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46);
SONORA_IID(kIID_ISystemMediaTransportControlsInterop, 0xddb0472d, 0xc911, 0x4a1f, 0x86, 0xd9, 0xdc, 0x3d, 0x71, 0xa9, 0x5f, 0x5a);
SONORA_IID(kIID_ISystemMediaTransportControls, 0x99fa3ff4, 0x1742, 0x42a6, 0x90, 0x2e, 0x08, 0x7d, 0x41, 0xf9, 0x65, 0xec);
SONORA_IID(kIID_ISystemMediaTransportControls2, 0xea98d2f6, 0x7f3c, 0x4af2, 0xa5, 0x86, 0x72, 0x88, 0x98, 0x08, 0xef, 0xb1);
SONORA_IID(kIID_ISystemMediaTransportControlsDisplayUpdater, 0x8abbc53e, 0xfa55, 0x4ecf, 0xad, 0x8e, 0xc9, 0x84, 0xe5, 0xdd, 0x15, 0x50);
SONORA_IID(kIID_IMusicDisplayProperties, 0x6bbf0c59, 0xd0a0, 0x4d26, 0x92, 0xa0, 0xf9, 0x78, 0xe1, 0xd1, 0x8e, 0x7b);
SONORA_IID(kIID_IMusicDisplayProperties2, 0x00368462, 0x97d3, 0x44b9, 0xb0, 0x0f, 0x00, 0x8a, 0xfc, 0xef, 0xaf, 0x18);
SONORA_IID(kIID_ISystemMediaTransportControlsTimelineProperties, 0x5125316a, 0xc3a2, 0x475b, 0x85, 0x07, 0x93, 0x53, 0x4d, 0xc8, 0x8f, 0x15);
SONORA_IID(kIID_ButtonPressedHandler, 0x0557e996, 0x7b23, 0x5bae, 0xaa, 0x81, 0xea, 0x0d, 0x67, 0x11, 0x43, 0xa4);
SONORA_IID(kIID_PositionRequestedHandler, 0x44e34f15, 0xbdc0, 0x50a7, 0xac, 0xe4, 0x39, 0xe9, 0x1f, 0xb7, 0x53, 0xf1);
SONORA_IID(kIID_ShuffleRequestedHandler, 0x17ecea80, 0x27e4, 0x5dae, 0xab, 0xb4, 0xc8, 0x58, 0xad, 0x1c, 0x53, 0x07);
SONORA_IID(kIID_AutoRepeatRequestedHandler, 0xa6214bde, 0x02d5, 0x55b3, 0xab, 0x0d, 0xc6, 0x03, 0x1b, 0xe7, 0x0d, 0xa1);
SONORA_IID(kIID_IAgileObject, 0x94ea2b94, 0xe9cc, 0x49e0, 0xc0, 0xff, 0xee, 0x64, 0xca, 0x8f, 0x5b, 0x90);
SONORA_IID(kIID_IRandomAccessStreamReferenceStatics, 0x857309dc, 0x3fbf, 0x4e7d, 0x98, 0x6f, 0xef, 0x3b, 0x1a, 0x07, 0xa9, 0x64);
SONORA_IID(kIID_IStorageFileStatics, 0x5984c710, 0xdaf2, 0x43c8, 0x8b, 0xb4, 0xa4, 0xd3, 0xea, 0xcf, 0xd0, 0x3f);

#undef SONORA_IID

// ============================================================================
// Helpers
// ============================================================================

class HString {
public:
    explicit HString(const QString &s) {
        if (FAILED(WindowsCreateString(reinterpret_cast<LPCWSTR>(s.utf16()),
                                       static_cast<UINT32>(s.size()), &m_value))) {
            m_value = nullptr;
        }
    }
    explicit HString(const wchar_t *s) {
        if (FAILED(WindowsCreateString(s, static_cast<UINT32>(wcslen(s)), &m_value))) {
            m_value = nullptr;
        }
    }
    ~HString() {
        if (m_value) WindowsDeleteString(m_value);
    }
    HString(const HString &) = delete;
    HString &operator=(const HString &) = delete;
    HSTRING get() const { return m_value; }

private:
    HSTRING m_value = nullptr;
};

bool waitForAsyncOperation(IAsyncOperation<IInspectable *> *operation,
                           IInspectable **result, int timeoutMs = 600) {
    if (!operation || !result) return false;
    IAsyncInfo *info = nullptr;
    if (FAILED(operation->QueryInterface(kIID_IAsyncInfo, reinterpret_cast<void **>(&info)))
        || !info) {
        return false;
    }

    bool ok = false;
    const ULONGLONG started = GetTickCount64();
    for (;;) {
        int status = -1; // 0 Started, 1 Completed, 2 Canceled, 3 Error
        if (FAILED(info->get_Status(&status))) break;
        if (status == 1) {
            ok = SUCCEEDED(operation->GetResults(result));
            break;
        }
        if (status >= 2) break;
        if (GetTickCount64() - started >= static_cast<ULONGLONG>(timeoutMs)) break;
        Sleep(1);
    }
    info->Release();
    return ok;
}

IRandomAccessStreamReference *createThumbnail(const QString &filePath) {
    if (filePath.isEmpty() || !QFileInfo::exists(filePath)) return nullptr;

    // Use StorageFile + RandomAccessStreamReference.CreateFromFile. The
    // CreateFromUri variant accepts file:// URIs but fails to open them
    // (E_NOTIMPL), which leaves SMTC without usable artwork.
    IStorageFileStatics *fileStatics = nullptr;
    HString fileClass(L"Windows.Storage.StorageFile");
    if (FAILED(RoGetActivationFactory(fileClass.get(), kIID_IStorageFileStatics,
                                      reinterpret_cast<void **>(&fileStatics))) || !fileStatics) {
        return nullptr;
    }

    IRandomAccessStreamReferenceStatics *refStatics = nullptr;
    HString refClass(L"Windows.Storage.Streams.RandomAccessStreamReference");
    if (FAILED(RoGetActivationFactory(refClass.get(), kIID_IRandomAccessStreamReferenceStatics,
                                      reinterpret_cast<void **>(&refStatics))) || !refStatics) {
        fileStatics->Release();
        return nullptr;
    }

    IRandomAccessStreamReference *result = nullptr;
    const QString nativePath = QDir::toNativeSeparators(QFileInfo(filePath).absoluteFilePath());
    HString path(nativePath);
    IAsyncOperation<IInspectable *> *operation = nullptr;
    if (SUCCEEDED(fileStatics->GetFileFromPathAsync(path.get(), &operation)) && operation) {
        IInspectable *file = nullptr;
        if (waitForAsyncOperation(operation, &file) && file) {
            if (FAILED(refStatics->CreateFromFile(file, &result))) result = nullptr;
            file->Release();
        }
        operation->Release();
    }

    refStatics->Release();
    fileStatics->Release();
    return result;
}

// ============================================================================
// WinRT event handlers (Invoke may be called on any thread)
// ============================================================================

class ButtonPressedHandler final : public IUnknownAbi {
public:
    explicit ButtonPressedHandler(SystemMediaControls *owner) : m_owner(owner) {}

    void detach() {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_owner = nullptr;
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppvObject) override {
        if (!ppvObject) return E_POINTER;
        if (IsEqualGUID(riid, kIID_IUnknown) || IsEqualGUID(riid, kIID_ButtonPressedHandler)
            || IsEqualGUID(riid, kIID_IAgileObject)) {
            *ppvObject = static_cast<IUnknownAbi *>(this);
            AddRef();
            return S_OK;
        }
        *ppvObject = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++m_refCount; }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG count = --m_refCount;
        if (count == 0) delete this;
        return count;
    }

    virtual HRESULT STDMETHODCALLTYPE Invoke(ISystemMediaTransportControls *sender,
                                             ISystemMediaTransportControlsButtonPressedEventArgs *args) {
        Q_UNUSED(sender);
        int button = -1;
        if (args) args->get_Button(&button);
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_owner) {
            SystemMediaControls *owner = m_owner;
            QMetaObject::invokeMethod(owner, [owner, button]() { owner->handleButton(button); },
                                      Qt::QueuedConnection);
        }
        return S_OK;
    }

private:
    std::atomic<ULONG> m_refCount{1};
    std::mutex m_mutex;
    SystemMediaControls *m_owner = nullptr;
};

class PositionRequestedHandler final : public IUnknownAbi {
public:
    explicit PositionRequestedHandler(SystemMediaControls *owner) : m_owner(owner) {}

    void detach() {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_owner = nullptr;
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppvObject) override {
        if (!ppvObject) return E_POINTER;
        if (IsEqualGUID(riid, kIID_IUnknown) || IsEqualGUID(riid, kIID_PositionRequestedHandler)
            || IsEqualGUID(riid, kIID_IAgileObject)) {
            *ppvObject = static_cast<IUnknownAbi *>(this);
            AddRef();
            return S_OK;
        }
        *ppvObject = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++m_refCount; }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG count = --m_refCount;
        if (count == 0) delete this;
        return count;
    }

    virtual HRESULT STDMETHODCALLTYPE Invoke(ISystemMediaTransportControls *sender,
                                             IPlaybackPositionChangeRequestedEventArgs *args) {
        Q_UNUSED(sender);
        INT64 ticks = 0;
        if (args && SUCCEEDED(args->get_RequestedPlaybackPosition(&ticks))) {
            const qint64 ms = ticks / 10000; // 100 ns ticks -> ms
            std::lock_guard<std::mutex> lock(m_mutex);
            if (m_owner) {
                SystemMediaControls *owner = m_owner;
                QMetaObject::invokeMethod(owner, [owner, ms]() { owner->handleSeekRequest(ms); },
                                          Qt::QueuedConnection);
            }
        }
        return S_OK;
    }

private:
    std::atomic<ULONG> m_refCount{1};
    std::mutex m_mutex;
    SystemMediaControls *m_owner = nullptr;
};

class ShuffleRequestedHandler final : public IUnknownAbi {
public:
    explicit ShuffleRequestedHandler(SystemMediaControls *owner) : m_owner(owner) {}

    void detach() {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_owner = nullptr;
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppvObject) override {
        if (!ppvObject) return E_POINTER;
        if (IsEqualGUID(riid, kIID_IUnknown) || IsEqualGUID(riid, kIID_ShuffleRequestedHandler)
            || IsEqualGUID(riid, kIID_IAgileObject)) {
            *ppvObject = static_cast<IUnknownAbi *>(this);
            AddRef();
            return S_OK;
        }
        *ppvObject = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++m_refCount; }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG count = --m_refCount;
        if (count == 0) delete this;
        return count;
    }

    virtual HRESULT STDMETHODCALLTYPE Invoke(ISystemMediaTransportControls *sender,
                                             IShuffleEnabledChangeRequestedEventArgs *args) {
        Q_UNUSED(sender);
        unsigned char enabled = 0;
        if (args && SUCCEEDED(args->get_RequestedShuffleEnabled(&enabled))) {
            const bool value = enabled != 0;
            std::lock_guard<std::mutex> lock(m_mutex);
            if (m_owner) {
                SystemMediaControls *owner = m_owner;
                QMetaObject::invokeMethod(owner, [owner, value]() { owner->handleShuffleRequest(value); },
                                          Qt::QueuedConnection);
            }
        }
        return S_OK;
    }

private:
    std::atomic<ULONG> m_refCount{1};
    std::mutex m_mutex;
    SystemMediaControls *m_owner = nullptr;
};

class AutoRepeatRequestedHandler final : public IUnknownAbi {
public:
    explicit AutoRepeatRequestedHandler(SystemMediaControls *owner) : m_owner(owner) {}

    void detach() {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_owner = nullptr;
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppvObject) override {
        if (!ppvObject) return E_POINTER;
        if (IsEqualGUID(riid, kIID_IUnknown) || IsEqualGUID(riid, kIID_AutoRepeatRequestedHandler)
            || IsEqualGUID(riid, kIID_IAgileObject)) {
            *ppvObject = static_cast<IUnknownAbi *>(this);
            AddRef();
            return S_OK;
        }
        *ppvObject = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++m_refCount; }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG count = --m_refCount;
        if (count == 0) delete this;
        return count;
    }

    virtual HRESULT STDMETHODCALLTYPE Invoke(ISystemMediaTransportControls *sender,
                                             IAutoRepeatModeChangeRequestedEventArgs *args) {
        Q_UNUSED(sender);
        int mode = -1;
        if (args && SUCCEEDED(args->get_RequestedAutoRepeatMode(&mode))) {
            std::lock_guard<std::mutex> lock(m_mutex);
            if (m_owner) {
                SystemMediaControls *owner = m_owner;
                QMetaObject::invokeMethod(owner, [owner, mode]() { owner->handleAutoRepeatRequest(mode); },
                                          Qt::QueuedConnection);
            }
        }
        return S_OK;
    }

private:
    std::atomic<ULONG> m_refCount{1};
    std::mutex m_mutex;
    SystemMediaControls *m_owner = nullptr;
};

} // namespace

// ============================================================================
// SystemMediaControls::Impl
// ============================================================================

struct SystemMediaControls::Impl {
    ISystemMediaTransportControls *smtc = nullptr;
    ISystemMediaTransportControls2 *smtc2 = nullptr;
    ISystemMediaTransportControlsDisplayUpdater *updater = nullptr;
    ISystemMediaTransportControlsTimelineProperties *timeline = nullptr;

    ButtonPressedHandler *buttonHandler = nullptr;
    EventRegistrationToken buttonToken{};
    bool buttonRegistered = false;

    PositionRequestedHandler *positionHandler = nullptr;
    EventRegistrationToken positionToken{};
    bool positionRegistered = false;

    ShuffleRequestedHandler *shuffleHandler = nullptr;
    EventRegistrationToken shuffleToken{};
    bool shuffleRegistered = false;

    AutoRepeatRequestedHandler *repeatHandler = nullptr;
    EventRegistrationToken repeatToken{};
    bool repeatRegistered = false;

    bool roInitialized = false;

    ~Impl() { shutdown(); }

    void shutdown() {
        if (buttonHandler) {
            buttonHandler->detach();
            if (smtc && buttonRegistered) smtc->remove_ButtonPressed(buttonToken);
            buttonRegistered = false;
            buttonHandler->Release();
            buttonHandler = nullptr;
        }
        if (positionHandler) {
            positionHandler->detach();
            if (smtc2 && positionRegistered) {
                smtc2->remove_PlaybackPositionChangeRequested(positionToken);
            }
            positionRegistered = false;
            positionHandler->Release();
            positionHandler = nullptr;
        }
        if (shuffleHandler) {
            shuffleHandler->detach();
            if (smtc2 && shuffleRegistered) {
                smtc2->remove_ShuffleEnabledChangeRequested(shuffleToken);
            }
            shuffleRegistered = false;
            shuffleHandler->Release();
            shuffleHandler = nullptr;
        }
        if (repeatHandler) {
            repeatHandler->detach();
            if (smtc2 && repeatRegistered) {
                smtc2->remove_AutoRepeatModeChangeRequested(repeatToken);
            }
            repeatRegistered = false;
            repeatHandler->Release();
            repeatHandler = nullptr;
        }
        if (timeline) {
            timeline->Release();
            timeline = nullptr;
        }
        if (updater) {
            updater->Release();
            updater = nullptr;
        }
        if (smtc2) {
            smtc2->Release();
            smtc2 = nullptr;
        }
        if (smtc) {
            smtc->Release();
            smtc = nullptr;
        }
        if (roInitialized) {
            RoUninitialize();
            roInitialized = false;
        }
    }
};

// ============================================================================
// SystemMediaControls
// ============================================================================

SystemMediaControls::SystemMediaControls(AudioEngine *engine, AppSettings *settings, QObject *parent)
    : QObject(parent),
      m_impl(std::make_unique<Impl>()),
      m_engine(engine),
      m_settings(settings),
      m_timelineTimer(new QTimer(this)) {
    m_timelineTimer->setInterval(1000);
    connect(m_timelineTimer, &QTimer::timeout, this, [this]() {
        if (m_initialized && m_engine->isPlaying()) updateTimeline();
        else m_timelineTimer->stop();
    });

    connect(m_engine, &AudioEngine::currentTrackChanged, this, [this]() {
        if (!m_initialized) return;
        updateMetadata();
        updatePlaybackState();
        updateTimeline();
    });
    connect(m_engine, &AudioEngine::playbackStateChanged, this, [this]() {
        if (!m_initialized) return;
        if (m_engine->isPlaying()) {
            if (!m_timelineTimer->isActive()) m_timelineTimer->start();
        } else {
            m_timelineTimer->stop();
        }
        updatePlaybackState();
        updateTimeline();
    });
    connect(m_engine, &AudioEngine::durationChanged, this, [this]() {
        if (m_initialized) updateTimeline();
    });
    connect(m_engine, &AudioEngine::trackMetadataEnriched, this, [this]() {
        if (m_initialized) updateMetadata();
    });
    connect(m_engine, &AudioEngine::positionChanged, this, [this]() {
        if (!m_initialized) return;
        const qint64 pos = m_engine->position();
        // Seek / pause jumps update immediately; steady playback is throttled
        // by the 1 s timer above.
        if (!m_engine->isPlaying() || std::llabs(pos - m_lastTimelinePosMs) > 1500) {
            updateTimeline();
        }
    });
    if (m_settings) {
        connect(m_settings, &AppSettings::shuffleChanged, this, [this]() {
            if (m_initialized) updatePlaybackOptions();
        });
        connect(m_settings, &AppSettings::repeatModeChanged, this, [this]() {
            if (m_initialized) updatePlaybackOptions();
        });
        connect(m_settings, &AppSettings::playbackRateChanged, this, [this]() {
            if (m_initialized) updatePlaybackOptions();
        });
    }
}

SystemMediaControls::~SystemMediaControls() {
    if (m_impl) m_impl->shutdown();
}

bool SystemMediaControls::isAvailable() const {
    return m_initialized;
}

void SystemMediaControls::refreshMetadata() {
    if (m_initialized) updateMetadata();
}

void SystemMediaControls::initialize(QWindow *window) {
    if (m_initialized || !window) return;

    const HWND hwnd = reinterpret_cast<HWND>(window->winId());
    if (!hwnd) return;

    auto &impl = *m_impl;

    // Qt's GUI thread is already COM-initialized (STA); make sure WinRT is
    // initialized on this thread too. RPC_E_CHANGED_MODE simply means COM was
    // already initialized with another model, which is still usable.
    const HRESULT roHr = RoInitialize(RO_INIT_SINGLETHREADED);
    if (SUCCEEDED(roHr)) impl.roInitialized = true;

    HString className(L"Windows.Media.SystemMediaTransportControls");
    ISystemMediaTransportControlsInterop *interop = nullptr;
    HRESULT hr = RoGetActivationFactory(className.get(), kIID_ISystemMediaTransportControlsInterop,
                                        reinterpret_cast<void **>(&interop));
    if (FAILED(hr) || !interop) {
        qWarning("SystemMediaControls: SMTC activation factory unavailable (hr=0x%08lx)",
                 static_cast<unsigned long>(hr));
        return;
    }

    hr = interop->GetForWindow(hwnd, kIID_ISystemMediaTransportControls,
                               reinterpret_cast<void **>(&impl.smtc));
    interop->Release();
    if (FAILED(hr) || !impl.smtc) {
        qWarning("SystemMediaControls: GetForWindow failed (hr=0x%08lx)",
                 static_cast<unsigned long>(hr));
        return;
    }

    impl.smtc->QueryInterface(kIID_ISystemMediaTransportControls2,
                              reinterpret_cast<void **>(&impl.smtc2));
    impl.smtc->get_DisplayUpdater(&impl.updater);

    impl.smtc->put_IsEnabled(1);
    impl.smtc->put_IsPlayEnabled(1);
    impl.smtc->put_IsPauseEnabled(1);
    impl.smtc->put_IsStopEnabled(1);
    impl.smtc->put_IsNextEnabled(1);
    impl.smtc->put_IsPreviousEnabled(1);

    impl.buttonHandler = new ButtonPressedHandler(this);
    hr = impl.smtc->add_ButtonPressed(impl.buttonHandler, &impl.buttonToken);
    if (SUCCEEDED(hr)) {
        impl.buttonRegistered = true;
    } else {
        impl.buttonHandler->detach();
        impl.buttonHandler->Release();
        impl.buttonHandler = nullptr;
    }

    if (impl.smtc2) {
        HString timelineClass(L"Windows.Media.SystemMediaTransportControlsTimelineProperties");
        IInspectable *instance = nullptr;
        if (SUCCEEDED(RoActivateInstance(timelineClass.get(), &instance)) && instance) {
            instance->QueryInterface(kIID_ISystemMediaTransportControlsTimelineProperties,
                                     reinterpret_cast<void **>(&impl.timeline));
            instance->Release();
        }

        impl.positionHandler = new PositionRequestedHandler(this);
        hr = impl.smtc2->add_PlaybackPositionChangeRequested(impl.positionHandler,
                                                             &impl.positionToken);
        if (SUCCEEDED(hr)) {
            impl.positionRegistered = true;
        } else {
            impl.positionHandler->detach();
            impl.positionHandler->Release();
            impl.positionHandler = nullptr;
        }

        impl.shuffleHandler = new ShuffleRequestedHandler(this);
        hr = impl.smtc2->add_ShuffleEnabledChangeRequested(impl.shuffleHandler,
                                                           &impl.shuffleToken);
        if (SUCCEEDED(hr)) {
            impl.shuffleRegistered = true;
        } else {
            impl.shuffleHandler->detach();
            impl.shuffleHandler->Release();
            impl.shuffleHandler = nullptr;
        }

        impl.repeatHandler = new AutoRepeatRequestedHandler(this);
        hr = impl.smtc2->add_AutoRepeatModeChangeRequested(impl.repeatHandler,
                                                           &impl.repeatToken);
        if (SUCCEEDED(hr)) {
            impl.repeatRegistered = true;
        } else {
            impl.repeatHandler->detach();
            impl.repeatHandler->Release();
            impl.repeatHandler = nullptr;
        }
    }

    m_initialized = true;
    if (m_engine->isPlaying()) m_timelineTimer->start();
    updateMetadata();
    updatePlaybackState();
    updateTimeline();
    updatePlaybackOptions();
}

void SystemMediaControls::updateMetadata() {
    auto &impl = *m_impl;
    if (!impl.updater) return;

    const int trackId = m_engine->currentTrackId();
    impl.updater->ClearAll();
    if (trackId <= 0) {
        impl.updater->Update();
        return;
    }

    impl.updater->put_Type(1); // MediaPlaybackType::Music
    const HString appId(QStringLiteral("Sonora"));
    impl.updater->put_AppMediaId(appId.get());

    IMusicDisplayProperties *music = nullptr;
    if (SUCCEEDED(impl.updater->get_MusicProperties(&music)) && music) {
        const HString title(m_engine->currentTitle());
        const HString artist(m_engine->currentArtist());
        const HString album(m_engine->currentAlbum());
        music->put_Title(title.get());
        music->put_Artist(artist.get());
        music->put_AlbumArtist(artist.get());

        IMusicDisplayProperties2 *music2 = nullptr;
        if (SUCCEEDED(music->QueryInterface(kIID_IMusicDisplayProperties2,
                                            reinterpret_cast<void **>(&music2))) && music2) {
            music2->put_AlbumTitle(album.get());
            music2->Release();
        }
        music->Release();
    }

    if (m_engine->currentHasArtwork()) {
        if (IRandomAccessStreamReference *thumb = createThumbnail(m_engine->currentArtworkPath())) {
            impl.updater->put_Thumbnail(thumb);
            thumb->Release();
        }
    }
    impl.updater->Update();
}

void SystemMediaControls::updatePlaybackState() {
    if (!m_impl->smtc) return;
    // 0 Closed, 1 Changing, 2 Stopped, 3 Playing, 4 Paused
    int status = 0;
    if (m_engine->currentTrackId() > 0) {
        status = m_engine->isPlaying() ? 3 : 4;
    }
    m_impl->smtc->put_PlaybackStatus(status);
}

void SystemMediaControls::updateTimeline() {
    auto &impl = *m_impl;
    if (!impl.smtc2 || !impl.timeline) return;

    const qint64 duration = std::max<qint64>(0, m_engine->duration());
    qint64 pos = std::max<qint64>(0, m_engine->position());
    if (duration > 0) pos = std::min(pos, duration);

    const INT64 endTicks = duration * 10000LL; // ms -> 100 ns ticks
    const INT64 posTicks = pos * 10000LL;
    impl.timeline->put_StartTime(0);
    impl.timeline->put_EndTime(endTicks);
    impl.timeline->put_MinSeekTime(0);
    impl.timeline->put_MaxSeekTime(endTicks);
    impl.timeline->put_Position(posTicks);
    impl.smtc2->UpdateTimelineProperties(impl.timeline);
    m_lastTimelinePosMs = pos;
}

void SystemMediaControls::handleButton(int button) {
    if (!m_engine) return;
    switch (button) {
    case 0: // Play
        if (!m_engine->isPlaying()) m_engine->togglePlayPause();
        break;
    case 1: // Pause
        if (m_engine->isPlaying()) m_engine->togglePlayPause();
        break;
    case 2: // Stop
        m_engine->stop();
        break;
    case 6: // Next
        m_engine->next();
        break;
    case 7: // Previous
        m_engine->previous();
        break;
    default:
        break;
    }
}

void SystemMediaControls::updatePlaybackOptions() {
    auto &impl = *m_impl;
    if (!impl.smtc2 || !m_settings) return;

    impl.smtc2->put_ShuffleEnabled(m_settings->shuffle() ? 1 : 0);

    // MediaPlaybackAutoRepeatMode: 0 None, 1 Track, 2 List.
    // AppSettings::repeatMode: 0 Off, 1 All (List), 2 One (Track).
    int autoRepeat = 0;
    if (m_settings->repeatMode() == 1) autoRepeat = 2;
    else if (m_settings->repeatMode() == 2) autoRepeat = 1;
    impl.smtc2->put_AutoRepeatMode(autoRepeat);

    impl.smtc2->put_PlaybackRate(m_settings->playbackRate());
}

void SystemMediaControls::handleShuffleRequest(bool enabled) {
    if (!m_engine || !m_settings) return;
    if (m_settings->shuffle() != enabled) m_engine->setShuffleEnabled(enabled);
    updatePlaybackOptions();
}

void SystemMediaControls::handleAutoRepeatRequest(int smtcMode) {
    if (!m_engine || !m_settings) return;
    int target = -1;
    switch (smtcMode) {
    case 0: target = 0; break; // None
    case 1: target = 2; break; // Track -> Repeat One
    case 2: target = 1; break; // List -> Repeat All
    default: break;
    }
    if (target >= 0 && m_settings->repeatMode() != target) m_engine->setRepeatMode(target);
    updatePlaybackOptions();
}

void SystemMediaControls::handleSeekRequest(qint64 positionMs) {
    if (!m_engine) return;
    m_engine->seek(positionMs);
    updateTimeline();
}
