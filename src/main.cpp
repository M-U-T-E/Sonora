#include <QGuiApplication>
#include <QPixmapCache>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QWindow>

#include "AppSettings.h"
#include "ArtworkProvider.h"
#include "AudioEngine.h"
#include "DatabaseManager.h"
#include "Equalizer.h"
#include "IconProvider.h"
#include "LibraryScanner.h"
#include "MediaKeysFilter.h"
#include "Model3DItem.h"
#include "NativeDialogs.h"
#include "PlaylistModel.h"
#include "ShaderPresetManager.h"
#include "SpectrumAnalyzer.h"
#include "SystemMediaControls.h"
#include "SystemTrayManager.h"
#include "TrackModel.h"
#include "VisualizerItem.h"
#include "VizLiveServer.h"
#include "WaveformAnalyzer.h"
#include "WaveformSeekBarItem.h"

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <cstring>
#endif

namespace {
#ifdef Q_OS_WIN
struct SingleInstanceGuard {
    HANDLE mutex = nullptr;
    bool acquired = false;

    explicit SingleInstanceGuard(bool isRestart) {
        mutex = CreateMutexW(nullptr, TRUE, SystemTrayManager::kSingleInstanceMutexName);
        if (!mutex) {
            acquired = true; // Fail open if OS refuses mutex creation.
            return;
        }
        const DWORD err = GetLastError();
        if (err != ERROR_ALREADY_EXISTS && err != ERROR_ACCESS_DENIED) {
            acquired = true;
            return;
        }
        if (isRestart) {
            // Wait briefly for the outgoing instance that spawned this restart to exit.
            const DWORD waitRes = WaitForSingleObject(mutex, 8000);
            if (waitRes == WAIT_OBJECT_0 || waitRes == WAIT_ABANDONED) {
                acquired = true;
                return;
            }
        }
        // Activate the already-running instance and restore it from tray.
        HWND existing = FindWindowW(SystemTrayManager::kTrayClassName,
                                    SystemTrayManager::kTrayWindowTitle);
        if (existing) {
            DWORD pid = 0;
            GetWindowThreadProcessId(existing, &pid);
            if (pid != 0) AllowSetForegroundWindow(pid);
            const UINT activateMsg = RegisterWindowMessageW(SystemTrayManager::kActivateMsgName);
            if (activateMsg != 0) {
                PostMessageW(existing, activateMsg, 0, 0);
            }
        }
        CloseHandle(mutex);
        mutex = nullptr;
    }

    ~SingleInstanceGuard() {
        if (mutex) {
            if (acquired) ReleaseMutex(mutex);
            CloseHandle(mutex);
        }
    }
};
#endif
} // namespace

int main(int argc, char *argv[]) {
#ifdef Q_OS_WIN
    bool isRestart = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--restart") == 0) {
            isRestart = true;
            break;
        }
    }
    SingleInstanceGuard instanceGuard(isRestart);
    if (!instanceGuard.acquired) return 0;
#endif

    // Use native Windows WASAPI/Media backend inside SonoraApp so FFmpeg DLLs
    // (~25+ MB on disk, larger in RAM) are never mapped into the main process.
    // Extended formats run strictly in the disposable sonora-ffmpeg-helper.exe.
    qputenv("QT_MEDIA_BACKEND", "windows");

    QGuiApplication app(argc, argv);
    app.setOrganizationName("SonoraAudio");
    app.setApplicationName("Sonora");
    app.setWindowIcon(SystemTrayManager::createAppIcon());
    app.setQuitOnLastWindowClosed(false);

    QQuickStyle::setStyle("Basic");
    QPixmapCache::setCacheLimit(2048); // 2 MB cap for Qt pixmap cache

    DatabaseManager db;
    if (!db.initialize()) return -1;

    AppSettings settings(&db);
    // Apply graphics backend before creating any QQuickWindow / QQmlApplicationEngine.
    if (settings.hardwareAcceleration()) {
#ifdef Q_OS_WIN
        QQuickWindow::setGraphicsApi(QSGRendererInterface::Direct3D11);
#endif
        settings.setActiveHardwareAcceleration(true);
    } else {
        QQuickWindow::setGraphicsApi(QSGRendererInterface::Software);
        settings.setActiveHardwareAcceleration(false);
    }

    SpectrumAnalyzer analyzer;
    Equalizer equalizer(&db);
    TrackModel trackModel(&db);
    PlaylistModel playlistModel(&db);
    LibraryScanner libraryScanner(&db);
    AudioEngine audioEngine(&db, &settings, &analyzer, &equalizer);
    WaveformAnalyzer waveformAnalyzer(&db);
    SystemMediaControls systemMedia(&audioEngine, &settings);
    MediaKeysFilter mediaKeys;
    NativeDialogs nativeDialogs;
    ShaderPresetManager shaderPresetManager;
    VizLiveServer vizLiveServer(&shaderPresetManager, &analyzer, &settings);
    SystemTrayManager trayManager;

    app.installNativeEventFilter(&mediaKeys);

    // Library <-> models
    QObject::connect(&libraryScanner, &LibraryScanner::libraryUpdated, &trackModel, &TrackModel::bumpArtworkRevision);
    // Only reload the track list when the modified playlist is currently open.
    QObject::connect(&playlistModel, &PlaylistModel::playlistTracksModified, &trackModel,
                     [&trackModel](int playlistId) {
                         if (trackModel.currentMode() == QLatin1String("playlist")
                             && trackModel.currentPlaylistId() == playlistId) {
                             trackModel.reload();
                         }
                     });
    QObject::connect(&audioEngine, &AudioEngine::trackMetadataEnriched, &trackModel, &TrackModel::reload);
    QObject::connect(&audioEngine, &AudioEngine::artworkUpdated, &trackModel, &TrackModel::bumpArtworkRevision);
    QObject::connect(&audioEngine, &AudioEngine::playHistoryChanged, &trackModel, &TrackModel::handlePlayHistoryChanged);
    QObject::connect(&trackModel, &TrackModel::favoriteToggled, &audioEngine, &AudioEngine::syncFavoriteState);

    // Hardware media keys
    QObject::connect(&mediaKeys, &MediaKeysFilter::playPausePressed, &audioEngine, &AudioEngine::togglePlayPause);
    QObject::connect(&mediaKeys, &MediaKeysFilter::nextPressed, &audioEngine, &AudioEngine::next);
    QObject::connect(&mediaKeys, &MediaKeysFilter::previousPressed, &audioEngine, &AudioEngine::previous);
    QObject::connect(&mediaKeys, &MediaKeysFilter::stopPressed, &audioEngine, &AudioEngine::stop);

    // System tray
    QObject::connect(&trayManager, &SystemTrayManager::togglePlayPauseRequested, &audioEngine, &AudioEngine::togglePlayPause);
    QObject::connect(&trayManager, &SystemTrayManager::nextRequested, &audioEngine, &AudioEngine::next);
    QObject::connect(&trayManager, &SystemTrayManager::previousRequested, &audioEngine, &AudioEngine::previous);
    // Use exit(0) instead of quit() because QGuiApplication::quit() sends
    // QEvent::Close to Main.qml, which cancels closing when minimizeToTray is enabled.
    QObject::connect(&trayManager, &SystemTrayManager::quitRequested, &app,
                     []() { QCoreApplication::exit(0); }, Qt::QueuedConnection);

    auto syncTray = [&]() {
        trayManager.updateNowPlaying(audioEngine.currentTitle(), audioEngine.currentArtist(), audioEngine.isPlaying());
        vizLiveServer.updateNowPlayingMeta(audioEngine.currentTitle(), audioEngine.currentArtist(), audioEngine.isPlaying());
    };
    QObject::connect(&audioEngine, &AudioEngine::currentTrackChanged, &trayManager, syncTray);
    QObject::connect(&audioEngine, &AudioEngine::playbackStateChanged, &trayManager, syncTray);
    syncTray();

    // Real waveform for the seek bar (decoded on a background thread).
    auto analyzeCurrentTrack = [&]() {
        if (audioEngine.currentTrackId() > 0) {
            waveformAnalyzer.analyze(audioEngine.currentTrackId(), audioEngine.currentFilePath());
        }
    };
    QObject::connect(&audioEngine, &AudioEngine::currentTrackChanged,
                     &waveformAnalyzer, analyzeCurrentTrack);
    QObject::connect(&waveformAnalyzer, &WaveformAnalyzer::durationDiscovered,
                     &audioEngine, &AudioEngine::applyExactDuration);
    analyzeCurrentTrack();

    // The scanner can add artwork after a session was restored; refresh SMTC
    // metadata so the Windows media overlay picks up the cover.
    QObject::connect(&libraryScanner, &LibraryScanner::libraryUpdated,
                     &systemMedia, &SystemMediaControls::refreshMetadata);

    trackModel.loadAllTracks();
    libraryScanner.scanAllFolders();

    QQmlApplicationEngine engine;
    auto *artworkProvider = new ArtworkProvider(db.artworkDir());
    auto *iconProvider = new IconProvider();
    engine.addImageProvider(QStringLiteral("artwork"), artworkProvider);
    engine.addImageProvider(QStringLiteral("icons"), iconProvider);

    // Keep cached cover art, active playback metadata, queue, tray tooltip, and
    // Windows SMTC in sync when a track's details are edited.
    QObject::connect(&trackModel, &TrackModel::trackArtworkChanged, &engine,
                     [artworkProvider](int trackId) { artworkProvider->invalidateTrack(trackId); });
    QObject::connect(&trackModel, &TrackModel::trackMetadataUpdated, &audioEngine,
                     &AudioEngine::syncTrackMetadata);
    auto *ctx = engine.rootContext();
    ctx->setContextProperty("trackModel", &trackModel);
    ctx->setContextProperty("playlistModel", &playlistModel);
    ctx->setContextProperty("libraryScanner", &libraryScanner);
    ctx->setContextProperty("audioEngine", &audioEngine);
    ctx->setContextProperty("appSettings", &settings);
    ctx->setContextProperty("equalizer", &equalizer);
    ctx->setContextProperty("spectrumAnalyzer", &analyzer);
    ctx->setContextProperty("waveformAnalyzer", &waveformAnalyzer);
    ctx->setContextProperty("mediaKeys", &mediaKeys);
    ctx->setContextProperty("nativeDialogs", &nativeDialogs);
    ctx->setContextProperty("shaderPresetManager", &shaderPresetManager);
    ctx->setContextProperty("vizLiveServer", &vizLiveServer);

    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     []() { QCoreApplication::exit(-1); }, Qt::QueuedConnection);

    qmlRegisterType<WaveformSeekBarItem>("Sonora", 1, 0, "WaveformSeekBarItem");
    qmlRegisterType<VisualizerItem>("Sonora", 1, 0, "VisualizerItem");
    qmlRegisterType<Model3DItem>("Sonora", 1, 0, "Model3DItem");

    engine.loadFromModule("Sonora", "Main");

    // Publish the playback session to Windows (SMTC) once the native window
    // exists, so Rainmeter/Windhawk/Windows media widgets can detect Sonora.
    if (!engine.rootObjects().isEmpty()) {
        if (auto *win = qobject_cast<QWindow *>(engine.rootObjects().constFirst())) {
            systemMedia.initialize(win);
            auto *quickWin = qobject_cast<QQuickWindow *>(win);
            auto syncAnalyzerVisibility = [win, quickWin, &analyzer, &engine, artworkProvider, iconProvider]() {
                const bool visible = win->isVisible() && !(win->windowStates() & Qt::WindowMinimized);
                analyzer.setWindowVisible(visible);
                if (!win->isVisible()) {
                    // Hidden to tray: reclaim decoded image caches, JS garbage,
                    // unused QML components, and persistent scene-graph resources.
                    artworkProvider->clearCache();
                    iconProvider->clearCache();
                    QPixmapCache::clear();
                    engine.collectGarbage();
                    engine.trimComponentCache();
                    if (quickWin) quickWin->releaseResources();
                }
            };
            QObject::connect(win, &QWindow::visibleChanged, &analyzer, syncAnalyzerVisibility);
            QObject::connect(win, &QWindow::windowStateChanged, &analyzer, syncAnalyzerVisibility);
            syncAnalyzerVisibility();
        }
    }

    QObject::connect(&trayManager, &SystemTrayManager::showWindowRequested, &engine, [&engine]() {
        if (engine.rootObjects().isEmpty()) return;
        if (auto *win = qobject_cast<QWindow *>(engine.rootObjects().constFirst())) {
            if (win->windowStates() & Qt::WindowMinimized) {
                win->showNormal();
            } else {
                win->show();
            }
            win->raise();
            win->requestActivate();
        }
    });

    QObject::connect(&app, &QCoreApplication::aboutToQuit, &app, [&]() {
        trayManager.removeIcon();
        if (!engine.rootObjects().isEmpty()) {
            if (auto *win = qobject_cast<QWindow *>(engine.rootObjects().constFirst())) {
                win->hide();
            }
        }
    });

    return app.exec();
}
