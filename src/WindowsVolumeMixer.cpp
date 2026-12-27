#include "WindowsVolumeMixer.h"

#include <QMetaObject>
#include <QTimer>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>
#include <string>

#ifdef Q_OS_WIN

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <objbase.h>
#include <mmdeviceapi.h>
#include <audiopolicy.h>
#include <audioclient.h>

namespace {

// Explicit GUIDs so the MinGW build does not need the uuid import library.
const CLSID kCLSID_MMDeviceEnumerator = {0xbcde0395, 0xe52f, 0x467c,
                                         {0x8e, 0x3d, 0xc4, 0x57, 0x92, 0x91, 0x69, 0x2e}};
const IID kIID_IMMDeviceEnumerator = {0xa95664d2, 0x9614, 0x4f35,
                                      {0xa7, 0x46, 0xde, 0x8d, 0xb6, 0x36, 0x17, 0xe6}};
const IID kIID_IMMDeviceCollection = {0x0bd7a1be, 0x7a1a, 0x44db,
                                      {0x83, 0x97, 0xcc, 0x53, 0x92, 0x38, 0x7b, 0x5e}};
const IID kIID_IMMDevice = {0xd666063f, 0x1587, 0x4e43,
                            {0x81, 0xf1, 0xb9, 0x48, 0xe8, 0x07, 0x36, 0x3f}};
const IID kIID_IAudioSessionManager2 = {0x77aa99a0, 0x1bd6, 0x484f,
                                        {0x8b, 0xc7, 0x2c, 0x65, 0x4c, 0x9a, 0x9b, 0x6f}};
const IID kIID_IAudioSessionEnumerator = {0xe2f5bb11, 0x0570, 0x40ca,
                                          {0xac, 0xdd, 0x3a, 0xa0, 0x12, 0x77, 0xde, 0xe8}};
const IID kIID_IAudioSessionControl2 = {0xbfb7ff88, 0x7239, 0x4fc9,
                                        {0x8f, 0xa2, 0x07, 0xc9, 0x50, 0xbe, 0x9c, 0x6d}};
const IID kIID_ISimpleAudioVolume = {0x87ce5498, 0x68d6, 0x44e5,
                                     {0x92, 0x15, 0x6d, 0xa4, 0x7e, 0xf8, 0x83, 0xd8}};
const IID kIID_IAudioSessionEvents = {0x24918acc, 0x64b3, 0x37c1,
                                      {0x8c, 0xa9, 0x74, 0xa6, 0x6e, 0x99, 0x57, 0xa8}};
const IID kIID_IUnknownAbi = {0x00000000, 0x0000, 0x0000,
                              {0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};

template <typename T>
class ComPtr {
public:
    ComPtr() = default;
    ~ComPtr() { reset(); }
    ComPtr(const ComPtr &) = delete;
    ComPtr &operator=(const ComPtr &) = delete;

    T *get() const { return m_ptr; }
    T **put() {
        reset();
        return &m_ptr;
    }
    T *operator->() const { return m_ptr; }
    explicit operator bool() const { return m_ptr != nullptr; }
    void reset() {
        if (m_ptr) {
            m_ptr->Release();
            m_ptr = nullptr;
        }
    }
    T *detach() {
        T *p = m_ptr;
        m_ptr = nullptr;
        return p;
    }

private:
    T *m_ptr = nullptr;
};

std::wstring takeString(LPWSTR value) {
    std::wstring result = value ? std::wstring(value) : std::wstring();
    if (value) CoTaskMemFree(value);
    return result;
}

// Receives WASAPI session notifications on a system thread and marshals them
// to the GUI thread.
class SessionEvents final : public IAudioSessionEvents {
public:
    explicit SessionEvents(WindowsVolumeMixer *owner) : m_owner(owner) {}

    void detach() {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_owner = nullptr;
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppvObject) override {
        if (!ppvObject) return E_POINTER;
        if (IsEqualIID(riid, kIID_IUnknownAbi) || IsEqualIID(riid, kIID_IAudioSessionEvents)) {
            *ppvObject = static_cast<IAudioSessionEvents *>(this);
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

    HRESULT STDMETHODCALLTYPE OnDisplayNameChanged(LPCWSTR, LPCGUID) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnIconPathChanged(LPCWSTR, LPCGUID) override { return S_OK; }

    HRESULT STDMETHODCALLTYPE OnSimpleVolumeChanged(float newVolume, WINBOOL newMute,
                                                    LPCGUID) override {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_owner) {
            WindowsVolumeMixer *owner = m_owner;
            const double volume = std::clamp(static_cast<double>(newVolume), 0.0, 1.0);
            const bool muted = newMute != FALSE;
            QMetaObject::invokeMethod(owner,
                                      [owner, volume, muted]() {
                                          owner->applyExternalChange(volume, muted);
                                      },
                                      Qt::QueuedConnection);
        }
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE OnChannelVolumeChanged(DWORD, float[], DWORD, LPCGUID) override {
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnGroupingParamChanged(LPCGUID, LPCGUID) override { return S_OK; }

    HRESULT STDMETHODCALLTYPE OnStateChanged(AudioSessionState newState) override {
        if (newState == AudioSessionStateExpired) {
            std::lock_guard<std::mutex> lock(m_mutex);
            if (m_owner) {
                WindowsVolumeMixer *owner = m_owner;
                QMetaObject::invokeMethod(owner, [owner]() { owner->refreshSession(); },
                                          Qt::QueuedConnection);
            }
        }
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE OnSessionDisconnected(AudioSessionDisconnectReason) override {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_owner) {
            WindowsVolumeMixer *owner = m_owner;
            QMetaObject::invokeMethod(owner, [owner]() { owner->invalidateSession(); },
                                      Qt::QueuedConnection);
        }
        return S_OK;
    }

private:
    std::atomic<ULONG> m_refCount{1};
    std::mutex m_mutex;
    WindowsVolumeMixer *m_owner = nullptr;
};

} // namespace

struct WindowsVolumeMixer::Impl {
    WindowsVolumeMixer *q = nullptr;
    QTimer *timer = nullptr;
    bool comInitialized = false;

    ISimpleAudioVolume *simpleVolume = nullptr;
    IAudioSessionControl *control = nullptr;
    SessionEvents *events = nullptr;
    std::wstring instanceId;
    bool bound = false;
    bool active = false;

    float volume = 0.75f;
    bool muted = false;
    float appliedVolume = -1.0f;
    int appliedMuted = -1;

    ~Impl() { shutdown(); }

    void ensureCom() {
        if (comInitialized) return;
        const HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        // S_FALSE means COM was already initialized on this thread; we still
        // own a reference and must balance it with CoUninitialize.
        if (SUCCEEDED(hr)) comInitialized = true;
    }

    void shutdown() {
        if (timer) {
            timer->stop();
            timer = nullptr;
        }
        releaseSession();
        if (comInitialized) {
            CoUninitialize();
            comInitialized = false;
        }
    }

    bool pushToSession() {
        if (!simpleVolume) return false;
        bool ok = true;

        const float v = std::clamp(volume, 0.0f, 1.0f);
        if (appliedVolume < 0.0f || std::fabs(appliedVolume - v) > 0.0005f) {
            if (SUCCEEDED(simpleVolume->SetMasterVolume(v, nullptr))) {
                appliedVolume = v;
            } else {
                ok = false;
            }
        }

        const int m = muted ? 1 : 0;
        if (appliedMuted != m) {
            if (SUCCEEDED(simpleVolume->SetMute(m ? TRUE : FALSE, nullptr))) {
                appliedMuted = m;
            } else {
                ok = false;
            }
        }
        return ok;
    }

    void releaseSession() {
        if (events) {
            // Detach before unregistering so no callback can race with destruction.
            events->detach();
            if (control) control->UnregisterAudioSessionNotification(events);
            events->Release();
            events = nullptr;
        }
        if (simpleVolume) {
            simpleVolume->Release();
            simpleVolume = nullptr;
        }
        if (control) {
            control->Release();
            control = nullptr;
        }
        instanceId.clear();
        appliedVolume = -1.0f;
        appliedMuted = -1;
    }

    void adoptSession(IAudioSessionControl *newControl, ISimpleAudioVolume *newVolume,
                      const std::wstring &newInstanceId) {
        releaseSession();
        control = newControl;
        simpleVolume = newVolume;
        instanceId = newInstanceId;
        events = new SessionEvents(q);
        if (FAILED(control->RegisterAudioSessionNotification(events))) {
            events->detach();
            events->Release();
            events = nullptr;
        }
        bound = true;
        pushToSession();
    }

    struct Candidate {
        IAudioSessionControl *control = nullptr;
        ISimpleAudioVolume *volume = nullptr;
        std::wstring instanceId;
        int score = 0;
    };

    Candidate findBestSession() const {
        Candidate best;

        ComPtr<IMMDeviceEnumerator> enumerator;
        HRESULT hr = CoCreateInstance(kCLSID_MMDeviceEnumerator, nullptr, CLSCTX_ALL,
                                      kIID_IMMDeviceEnumerator,
                                      reinterpret_cast<void **>(enumerator.put()));
        if (FAILED(hr) || !enumerator) return best;

        ComPtr<IMMDeviceCollection> devices;
        hr = enumerator->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, devices.put());
        if (FAILED(hr) || !devices) return best;

        UINT deviceCount = 0;
        devices->GetCount(&deviceCount);
        const DWORD selfPid = GetCurrentProcessId();

        for (UINT d = 0; d < deviceCount; ++d) {
            ComPtr<IMMDevice> device;
            if (FAILED(devices->Item(d, device.put())) || !device) continue;

            ComPtr<IAudioSessionManager2> manager;
            hr = device->Activate(kIID_IAudioSessionManager2, CLSCTX_ALL, nullptr,
                                  reinterpret_cast<void **>(manager.put()));
            if (FAILED(hr) || !manager) continue;

            ComPtr<IAudioSessionEnumerator> sessions;
            if (FAILED(manager->GetSessionEnumerator(sessions.put())) || !sessions) continue;

            int count = 0;
            sessions->GetCount(&count);
            for (int i = 0; i < count; ++i) {
                ComPtr<IAudioSessionControl> ctrl;
                if (FAILED(sessions->GetSession(i, ctrl.put())) || !ctrl) continue;

                ComPtr<IAudioSessionControl2> ctrl2;
                if (FAILED(ctrl->QueryInterface(kIID_IAudioSessionControl2,
                                                reinterpret_cast<void **>(ctrl2.put())))
                    || !ctrl2) {
                    continue;
                }

                DWORD pid = 0;
                if (FAILED(ctrl2->GetProcessId(&pid)) || pid != selfPid) continue;

                AudioSessionState state = AudioSessionStateExpired;
                if (FAILED(ctrl->GetState(&state)) || state == AudioSessionStateExpired) continue;

                const int score = state == AudioSessionStateActive ? 2 : 1;
                if (score <= best.score) continue;

                ComPtr<ISimpleAudioVolume> vol;
                if (FAILED(ctrl->QueryInterface(kIID_ISimpleAudioVolume,
                                                reinterpret_cast<void **>(vol.put())))
                    || !vol) {
                    continue;
                }

                LPWSTR id = nullptr;
                std::wstring instance;
                if (SUCCEEDED(ctrl2->GetSessionInstanceIdentifier(&id))) instance = takeString(id);

                // Replace the previous best candidate.
                if (best.control) best.control->Release();
                if (best.volume) best.volume->Release();

                best.control = ctrl.detach();
                best.volume = vol.detach();
                best.instanceId = std::move(instance);
                best.score = score;
                if (best.score == 2) break;
            }
            if (best.score == 2) break;
        }
        return best;
    }

    void refresh() {
        ensureCom();

        // If the currently bound session is still alive, remember its identity
        // so a rescan does not report a spurious bind/unbind cycle.
        const bool wasBound = bound;
        const std::wstring oldId = instanceId;
        if (control) {
            AudioSessionState state = AudioSessionStateExpired;
            if (FAILED(control->GetState(&state)) || state == AudioSessionStateExpired) {
                releaseSession();
                bound = false;
            }
        }

        Candidate best = findBestSession();
        if (!best.control || !best.volume) {
            if (bound) {
                releaseSession();
                bound = false;
            }
            if (wasBound) emit q->sessionBoundChanged(false);
            return;
        }

        if (bound && !oldId.empty() && oldId == best.instanceId) {
            // Same session as before: keep the existing registration and make
            // sure it reflects the app's current state.
            best.control->Release();
            best.volume->Release();
            pushToSession();
            return;
        }

        adoptSession(best.control, best.volume, best.instanceId);
        if (!wasBound) emit q->sessionBoundChanged(true);
    }

    void updateTimerState() {
        if (!timer) return;
        if (!active) {
            timer->stop();
            return;
        }
        if (bound && control) {
            AudioSessionState state = AudioSessionStateExpired;
            if (SUCCEEDED(control->GetState(&state)) && state == AudioSessionStateActive) {
                // Active and bound: rely on WASAPI push notifications instead of polling.
                timer->stop();
                return;
            }
        }
        if (!timer->isActive()) timer->start();
    }

    void onTimer() {
        if (!active) {
            if (timer) timer->stop();
            return;
        }
        if (!bound) {
            refresh();
            updateTimerState();
            return;
        }
        AudioSessionState state = AudioSessionStateExpired;
        if (!control || FAILED(control->GetState(&state)) || state == AudioSessionStateExpired) {
            refresh();
            updateTimerState();
            return;
        }
        // While the session is inactive there might be a newly created active
        // session (for example after the output sink was restarted). Re-scan
        // and prefer the active one.
        if (state == AudioSessionStateInactive) refresh();
        updateTimerState();
    }
};

WindowsVolumeMixer::WindowsVolumeMixer(QObject *parent)
    : QObject(parent), m_impl(std::make_unique<Impl>()) {
    auto &impl = *m_impl;
    impl.q = this;
    impl.ensureCom();

    impl.timer = new QTimer(this);
    impl.timer->setInterval(2000);
    connect(impl.timer, &QTimer::timeout, this, [this]() { m_impl->onTimer(); });

    // Bind immediately if a session already exists (e.g. restored playback).
    impl.refresh();
}

WindowsVolumeMixer::~WindowsVolumeMixer() {
    m_impl->shutdown();
}

bool WindowsVolumeMixer::isBound() const {
    return m_impl->bound && m_impl->simpleVolume != nullptr;
}

void WindowsVolumeMixer::apply(double volume, bool muted) {
    auto &impl = *m_impl;
    impl.volume = static_cast<float>(std::clamp(volume, 0.0, 1.0));
    impl.muted = muted;
    if (impl.bound) impl.pushToSession();
}

void WindowsVolumeMixer::refreshSession() {
    m_impl->refresh();
    m_impl->updateTimerState();
}

void WindowsVolumeMixer::setActive(bool active) {
    if (m_impl->active == active) return;
    m_impl->active = active;
    if (active) m_impl->refresh();
    m_impl->updateTimerState();
}

void WindowsVolumeMixer::invalidateSession() {
    auto &impl = *m_impl;
    const bool wasBound = impl.bound;
    impl.releaseSession();
    impl.bound = false;
    if (wasBound) emit sessionBoundChanged(false);
    if (impl.active) impl.refresh();
    impl.updateTimerState();
}

void WindowsVolumeMixer::applyExternalChange(double volume, bool muted) {
    auto &impl = *m_impl;
    if (!impl.bound) return;

    const float v = static_cast<float>(std::clamp(volume, 0.0, 1.0));
    const bool changed = std::fabs(v - impl.volume) > 0.0005f || muted != impl.muted;
    if (!changed) return;

    impl.volume = v;
    impl.muted = muted;
    impl.appliedVolume = v;
    impl.appliedMuted = muted ? 1 : 0;
    emit externalVolumeChanged(static_cast<double>(v), muted);
}

#else // !Q_OS_WIN

struct WindowsVolumeMixer::Impl {};

WindowsVolumeMixer::WindowsVolumeMixer(QObject *parent) : QObject(parent), m_impl(std::make_unique<Impl>()) {}
WindowsVolumeMixer::~WindowsVolumeMixer() = default;
bool WindowsVolumeMixer::isBound() const { return false; }
void WindowsVolumeMixer::apply(double, bool) {}
void WindowsVolumeMixer::refreshSession() {}
void WindowsVolumeMixer::setActive(bool) {}
void WindowsVolumeMixer::invalidateSession() {}
void WindowsVolumeMixer::applyExternalChange(double, bool) {}

#endif
