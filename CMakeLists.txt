cmake_minimum_required(VERSION 3.21)

project(Sonora VERSION 0.7.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS
    Core
    Gui
    Network
    Qml
    Quick
    QuickControls2
    Multimedia
    Sql
    Svg
)

qt_standard_project_setup(REQUIRES 6.5)

qt_add_executable(SonoraApp
    src/main.cpp
    src/Track.h
    src/TimeFormat.h
    src/DatabaseManager.h
    src/DatabaseManager.cpp
    src/AppSettings.h
    src/AppSettings.cpp
    src/SpectrumAnalyzer.h
    src/SpectrumAnalyzer.cpp
    src/MetadataReader.h
    src/MetadataReader.cpp
    src/ArtworkProvider.h
    src/ArtworkProvider.cpp
    src/IconData.h
    src/IconData.cpp
    src/IconProvider.h
    src/IconProvider.cpp
    src/NativeDialogs.h
    src/NativeDialogs.cpp
    src/MediaKeysFilter.h
    src/MediaKeysFilter.cpp
    src/SystemTrayManager.h
    src/SystemTrayManager.cpp
    src/TrackModel.h
    src/TrackModel.cpp
    src/PlaylistModel.h
    src/PlaylistModel.cpp
    src/ShaderPresetManager.h
    src/ShaderPresetManager.cpp
    src/Model3DItem.h
    src/Model3DItem.cpp
    src/VizLiveServer.h
    src/VizLiveServer.cpp
    src/LibraryScanner.h
    src/LibraryScanner.cpp
    src/AudioEngine.h
    src/AudioEngine.cpp
    src/AudioSource.h
    src/DrLibsImpl.cpp
    src/DrLibsAudioSource.h
    src/DrLibsAudioSource.cpp
    src/FfmpegHelperAudioSource.h
    src/FfmpegHelperAudioSource.cpp
    src/AudioWorker.h
    src/AudioWorker.cpp
    src/WaveformAnalyzer.h
    src/WaveformAnalyzer.cpp
    src/SceneGraphDraw.h
    src/WaveformSeekBarItem.h
    src/WaveformSeekBarItem.cpp
    src/VisualizerItem.h
    src/VisualizerItem.cpp
    src/QueueModel.h
    src/QueueModel.cpp
    src/SystemMediaControls.h
    src/SystemMediaControls.cpp
    src/WindowsVolumeMixer.h
    src/WindowsVolumeMixer.cpp
    src/Equalizer.h
    src/Equalizer.cpp
)

qt_add_resources(SonoraApp "sonora_assets"
    PREFIX "/assets"
    BASE "assets"
    FILES
        assets/sonora-logo.png
)

qt_add_resources(SonoraApp "sonora_shaders"
    PREFIX "/shaders"
    BASE "shaders"
    FILES
        shaders/neon_tunnel.qsb
        shaders/neon_tunnel.json
        shaders/liquid_orb.qsb
        shaders/liquid_orb.json
        shaders/cyber_terrain.qsb
        shaders/cyber_terrain.json
        shaders/SHADER_SPEC.md
)

set(SONORA_QML_FILES
    qml/Theme.qml
    qml/AppIcon.qml
    qml/AppLogo.qml
    qml/ArtworkImage.qml
    qml/GlassPanel.qml
    qml/SectionCard.qml
    qml/PillButton.qml
    qml/IconButton.qml
    qml/PillTabs.qml
    qml/StyledSlider.qml
    qml/StyledSwitch.qml
    qml/StyledComboBox.qml
    qml/StylizedScrollBar.qml
    qml/MiddleClickScroller.qml
    qml/AmbientBackground.qml
    qml/VisualizerCanvas.qml
    qml/StylizedSeekBar.qml
    qml/StylizedVolumeBar.qml
    qml/TitleBar.qml
    qml/TopBar.qml
    qml/PlayerBar.qml
    qml/QueuePanel.qml
    qml/EqCurve.qml
    qml/EqBandSlider.qml
    qml/EqualizerPanel.qml
    qml/MiniPlayerView.qml
    qml/LibraryView.qml
    qml/TrackDetailsDialog.qml
    qml/ShaderStage.qml
    qml/VisualizerView.qml
    qml/SettingsView.qml
    qml/ToastHost.qml
    qml/Main.qml
)

# Place QML files at the module root in the resource so the generated qmldir
# (and the Theme singleton entry) lives beside them.
foreach(qml_file IN LISTS SONORA_QML_FILES)
    get_filename_component(qml_name "${qml_file}" NAME)
    set_source_files_properties("${qml_file}" PROPERTIES QT_RESOURCE_ALIAS "${qml_name}")
endforeach()

set_source_files_properties(qml/Theme.qml PROPERTIES
    QT_QML_SINGLETON_TYPE TRUE
)

qt_add_qml_module(SonoraApp
    URI Sonora
    VERSION 1.0
    QML_FILES ${SONORA_QML_FILES}
)

target_include_directories(SonoraApp PRIVATE src)

target_link_libraries(SonoraApp PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Multimedia
    Qt6::Sql
    Qt6::Svg
)

if(WIN32)
    target_sources(SonoraApp PRIVATE assets/sonora.rc)
    target_link_libraries(SonoraApp PRIVATE user32 ole32 comdlg32 uuid runtimeobject windowsapp)
endif()

set_target_properties(SonoraApp PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
)

# Disposable out-of-process FFmpeg decoder helper for extended formats
# (OGG, M4A, AAC, OPUS, WMA, AIFF). Exits on stop or switch to MP3/FLAC/WAV so
# Windows immediately reclaims 100% of FFmpeg DLLs, heap and threads.
qt_add_executable(sonora-ffmpeg-helper
    src/helper/ffmpeg_helper_main.cpp
    src/AudioSource.h
)
target_include_directories(sonora-ffmpeg-helper PRIVATE src)
target_link_libraries(sonora-ffmpeg-helper PRIVATE
    Qt6::Core
    Qt6::Multimedia
)
set_target_properties(sonora-ffmpeg-helper PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
)
add_dependencies(SonoraApp sonora-ffmpeg-helper)

option(SONORA_BUILD_VIZ_EDITOR "Build standalone Sonora Visualizer Studio editor" ON)
if(SONORA_BUILD_VIZ_EDITOR AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/viz-editor/CMakeLists.txt")
    add_subdirectory(viz-editor)
endif()

if(WIN32)
    get_target_property(_qmake_exe Qt6::qmake IMPORTED_LOCATION)
    get_filename_component(_qt_bin_dir "${_qmake_exe}" DIRECTORY)
    find_program(WINDEPLOYQT_EXECUTABLE windeployqt HINTS "${_qt_bin_dir}")

    if(WINDEPLOYQT_EXECUTABLE)
        add_custom_target(deploy
            DEPENDS SonoraApp
            COMMAND "${WINDEPLOYQT_EXECUTABLE}"
                --qmldir "${CMAKE_SOURCE_DIR}/qml"
                --no-translations
                --no-pdf
                --no-ffmpeg
                --exclude-plugins qpdf,qgif,qico,qsvg
                "$<TARGET_FILE:SonoraApp>"
            COMMAND "${CMAKE_COMMAND}" -E rm -f
                "${CMAKE_BINARY_DIR}/imageformats/qpdf.dll"
                "${CMAKE_BINARY_DIR}/imageformats/qgif.dll"
                "${CMAKE_BINARY_DIR}/imageformats/qico.dll"
                "${CMAKE_BINARY_DIR}/imageformats/qsvg.dll"
                "${CMAKE_BINARY_DIR}/Qt6Pdf.dll"
                "${CMAKE_BINARY_DIR}/Qt6Widgets.dll"
                "${CMAKE_BINARY_DIR}/Qt6QuickEffects.dll"
                "${CMAKE_BINARY_DIR}/Qt6QuickDialogs2.dll"
                "${CMAKE_BINARY_DIR}/Qt6QuickDialogs2QuickImpl.dll"
                "${CMAKE_BINARY_DIR}/Qt6QuickDialogs2Utils.dll"
            COMMAND "${CMAKE_COMMAND}" -E rm -rf
                "${CMAKE_BINARY_DIR}/styles"
                "${CMAKE_BINARY_DIR}/qml/QtQuick/Dialogs"
                "${CMAKE_BINARY_DIR}/qml/QtQuick/Effects"
            COMMENT "Running windeployqt for standalone Windows bundle (trimmed)..."
        )
    endif()
endif()
