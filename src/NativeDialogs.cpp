#include "NativeDialogs.h"

#include <QColor>
#include <QGuiApplication>
#include <QWindow>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commdlg.h>
#include <shobjidl.h>
#endif

namespace {
#ifdef Q_OS_WIN
struct ComScope {
    HRESULT hr = E_FAIL;
    explicit ComScope() : hr(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE)) {}
    ~ComScope() {
        if (hr == S_OK) CoUninitialize();
    }
    bool ok() const { return SUCCEEDED(hr) || hr == RPC_E_CHANGED_MODE; }
};

HWND hwndForWindow(QWindow *w) {
    return w ? reinterpret_cast<HWND>(w->winId()) : nullptr;
}

QList<QUrl> shellItemArrayToUrls(IShellItemArray *items) {
    QList<QUrl> urls;
    if (!items) return urls;
    DWORD count = 0;
    if (FAILED(items->GetCount(&count))) return urls;
    urls.reserve(static_cast<qsizetype>(count));
    for (DWORD i = 0; i < count; ++i) {
        IShellItem *item = nullptr;
        if (SUCCEEDED(items->GetItemAt(i, &item)) && item) {
            PWSTR path = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)) && path) {
                urls.push_back(QUrl::fromLocalFile(QString::fromWCharArray(path)));
                CoTaskMemFree(path);
            }
            item->Release();
        }
    }
    return urls;
}
#endif
} // namespace

NativeDialogs::NativeDialogs(QObject *parent)
    : QObject(parent) {}

QWindow *NativeDialogs::activeParentWindow() {
    if (QWindow *w = QGuiApplication::focusWindow()) return w;
    const auto windows = QGuiApplication::topLevelWindows();
    for (QWindow *w : windows) {
        if (w && w->isVisible()) return w;
    }
    return windows.isEmpty() ? nullptr : windows.first();
}

QUrl NativeDialogs::pickFolder(const QString &title) const {
#ifdef Q_OS_WIN
    ComScope com;
    if (!com.ok()) return {};

    IFileOpenDialog *dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&dlg))) || !dlg) {
        return {};
    }

    DWORD opts = 0;
    dlg->GetOptions(&opts);
    dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
    if (!title.isEmpty()) {
        dlg->SetTitle(reinterpret_cast<LPCWSTR>(title.utf16()));
    }

    QUrl result;
    if (SUCCEEDED(dlg->Show(hwndForWindow(activeParentWindow())))) {
        IShellItem *item = nullptr;
        if (SUCCEEDED(dlg->GetResult(&item)) && item) {
            PWSTR path = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)) && path) {
                result = QUrl::fromLocalFile(QString::fromWCharArray(path));
                CoTaskMemFree(path);
            }
            item->Release();
        }
    }
    dlg->Release();
    return result;
#else
    Q_UNUSED(title);
    return {};
#endif
}

QList<QUrl> NativeDialogs::pickAudioFiles(const QString &title) const {
#ifdef Q_OS_WIN
    ComScope com;
    if (!com.ok()) return {};

    IFileOpenDialog *dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&dlg))) || !dlg) {
        return {};
    }

    static const COMDLG_FILTERSPEC kFilters[] = {
        { L"Audio Files", L"*.mp3;*.flac;*.wav;*.ogg;*.m4a;*.mp4;*.aac;*.opus;*.wma;*.aiff" },
        { L"All Files",   L"*.*" }
    };
    DWORD opts = 0;
    dlg->GetOptions(&opts);
    dlg->SetOptions(opts | FOS_ALLOWMULTISELECT | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST);
    dlg->SetFileTypes(static_cast<UINT>(std::size(kFilters)), kFilters);
    dlg->SetFileTypeIndex(1);
    if (!title.isEmpty()) {
        dlg->SetTitle(reinterpret_cast<LPCWSTR>(title.utf16()));
    }

    QList<QUrl> urls;
    if (SUCCEEDED(dlg->Show(hwndForWindow(activeParentWindow())))) {
        IShellItemArray *items = nullptr;
        if (SUCCEEDED(dlg->GetResults(&items)) && items) {
            urls = shellItemArrayToUrls(items);
            items->Release();
        }
    }
    dlg->Release();
    return urls;
#else
    Q_UNUSED(title);
    return {};
#endif
}

QUrl NativeDialogs::pickImageFile(const QString &title) const {
#ifdef Q_OS_WIN
    ComScope com;
    if (!com.ok()) return {};

    IFileOpenDialog *dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&dlg))) || !dlg) {
        return {};
    }

    static const COMDLG_FILTERSPEC kFilters[] = {
        { L"Image Files", L"*.png;*.jpg;*.jpeg;*.bmp" },
        { L"All Files",   L"*.*" }
    };
    DWORD opts = 0;
    dlg->GetOptions(&opts);
    dlg->SetOptions(opts | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST);
    dlg->SetFileTypes(static_cast<UINT>(std::size(kFilters)), kFilters);
    dlg->SetFileTypeIndex(1);
    if (!title.isEmpty()) {
        dlg->SetTitle(reinterpret_cast<LPCWSTR>(title.utf16()));
    }

    QUrl result;
    if (SUCCEEDED(dlg->Show(hwndForWindow(activeParentWindow())))) {
        IShellItem *item = nullptr;
        if (SUCCEEDED(dlg->GetResult(&item)) && item) {
            PWSTR path = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)) && path) {
                result = QUrl::fromLocalFile(QString::fromWCharArray(path));
                CoTaskMemFree(path);
            }
            item->Release();
        }
    }
    dlg->Release();
    return result;
#else
    Q_UNUSED(title);
    return {};
#endif
}

QUrl NativeDialogs::pickShaderFile(const QString &title) const {
#ifdef Q_OS_WIN
    ComScope com;
    if (!com.ok()) return {};

    IFileOpenDialog *dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&dlg))) || !dlg) {
        return {};
    }

    static const COMDLG_FILTERSPEC kFilters[] = {
        { L"Sonora Shader Preset", L"*.qsb;*.json" },
        { L"All Files",            L"*.*" }
    };
    DWORD opts = 0;
    dlg->GetOptions(&opts);
    dlg->SetOptions(opts | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST);
    dlg->SetFileTypes(static_cast<UINT>(std::size(kFilters)), kFilters);
    dlg->SetFileTypeIndex(1);
    if (!title.isEmpty()) {
        dlg->SetTitle(reinterpret_cast<LPCWSTR>(title.utf16()));
    }

    QUrl result;
    if (SUCCEEDED(dlg->Show(hwndForWindow(activeParentWindow())))) {
        IShellItem *item = nullptr;
        if (SUCCEEDED(dlg->GetResult(&item)) && item) {
            PWSTR path = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)) && path) {
                result = QUrl::fromLocalFile(QString::fromWCharArray(path));
                CoTaskMemFree(path);
            }
            item->Release();
        }
    }
    dlg->Release();
    return result;
#else
    Q_UNUSED(title);
    return {};
#endif
}

QUrl NativeDialogs::pickAssetFile(const QString &kind, const QString &title) const {
#ifdef Q_OS_WIN
    ComScope com;
    if (!com.ok()) return {};

    IFileOpenDialog *dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&dlg))) || !dlg) {
        return {};
    }

    const QString k = kind.toLower();
    static const COMDLG_FILTERSPEC kImgFilters[] = {
        { L"Image Textures", L"*.png;*.jpg;*.jpeg;*.bmp;*.webp" },
        { L"All Files",      L"*.*" }
    };
    static const COMDLG_FILTERSPEC kModelFilters[] = {
        { L"3D Models (.obj, .glb, .stl)", L"*.obj;*.glb;*.stl" },
        { L"All Files",                    L"*.*" }
    };
    static const COMDLG_FILTERSPEC kAnyFilters[] = {
        { L"Visualizer Assets", L"*.png;*.jpg;*.jpeg;*.bmp;*.webp;*.obj;*.glb;*.stl;*.json;*.txt;*.cube;*.lut" },
        { L"All Files",         L"*.*" }
    };

    DWORD opts = 0;
    dlg->GetOptions(&opts);
    dlg->SetOptions(opts | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST);
    if (k == QLatin1String("image")) {
        dlg->SetFileTypes(static_cast<UINT>(std::size(kImgFilters)), kImgFilters);
    } else if (k == QLatin1String("model")) {
        dlg->SetFileTypes(static_cast<UINT>(std::size(kModelFilters)), kModelFilters);
    } else {
        dlg->SetFileTypes(static_cast<UINT>(std::size(kAnyFilters)), kAnyFilters);
    }
    dlg->SetFileTypeIndex(1);
    if (!title.isEmpty()) {
        dlg->SetTitle(reinterpret_cast<LPCWSTR>(title.utf16()));
    }

    QUrl result;
    if (SUCCEEDED(dlg->Show(hwndForWindow(activeParentWindow())))) {
        IShellItem *item = nullptr;
        if (SUCCEEDED(dlg->GetResult(&item)) && item) {
            PWSTR path = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)) && path) {
                result = QUrl::fromLocalFile(QString::fromWCharArray(path));
                CoTaskMemFree(path);
            }
            item->Release();
        }
    }
    dlg->Release();
    return result;
#else
    Q_UNUSED(kind);
    Q_UNUSED(title);
    return {};
#endif
}

QString NativeDialogs::pickColor(const QString &currentHex) const {
#ifdef Q_OS_WIN
    const QColor initial(currentHex);
    static COLORREF customColors[16] = {
        RGB(139, 92, 246), RGB(34, 211, 238), RGB(167, 139, 250), RGB(244, 114, 182),
        RGB(251, 191, 36), RGB(251, 113, 133), RGB(163, 230, 53), RGB(96, 165, 250),
        RGB(24, 24, 38), RGB(38, 42, 64), RGB(56, 189, 248), RGB(52, 211, 153),
        RGB(255, 255, 255), RGB(160, 168, 192), RGB(92, 98, 120), RGB(0, 0, 0)
    };

    CHOOSECOLORW cc{};
    cc.lStructSize = sizeof(cc);
    cc.hwndOwner = hwndForWindow(activeParentWindow());
    cc.lpCustColors = customColors;
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (initial.isValid()) {
        cc.rgbResult = RGB(initial.red(), initial.green(), initial.blue());
    }

    if (ChooseColorW(&cc)) {
        return QColor(GetRValue(cc.rgbResult), GetGValue(cc.rgbResult), GetBValue(cc.rgbResult))
            .name(QColor::HexRgb);
    }
    return {};
#else
    Q_UNUSED(currentHex);
    return {};
#endif
}
