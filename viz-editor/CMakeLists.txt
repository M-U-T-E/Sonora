cmake_minimum_required(VERSION 3.21)

project(SonoraVizEditor VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.7 REQUIRED COMPONENTS
    Core
    Gui
    GuiPrivate
    Network
    Widgets
)

qt_standard_project_setup(REQUIRES 6.7)

# Vendor Qt-Advanced-Docking-System statically (zero extra DLLs).
set(BUILD_STATIC ON CACHE BOOL "" FORCE)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(QT_VERSION_MAJOR 6 CACHE STRING "" FORCE)
add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../third_party/ads" "${CMAKE_CURRENT_BINARY_DIR}/ads")

qt_add_executable(sonora-viz-editor
    src/main.cpp
    src/ZipArchive.h
    src/ZipArchive.cpp
    src/ProjectModel.h
    src/ProjectModel.cpp
    src/HistoryManager.h
    src/HistoryManager.cpp
    src/LayoutManager.h
    src/LayoutManager.cpp
    src/AudioPipeline.h
    src/AudioPipeline.cpp
    src/MaskPainter.h
    src/MaskPainter.cpp
    src/Mesh3DData.h
    src/Mesh3DData.cpp
    src/GlslHighlighter.h
    src/GlslHighlighter.cpp
    src/LiveBridge.h
    src/LiveBridge.cpp
    src/ShaderCatalog.h
    src/ShaderCatalog.cpp
    src/ShaderBuilder.h
    src/ShaderBuilder.cpp
    src/ui/StudioIcons.h
    src/ui/StudioIcons.cpp
    src/ui/StudioTheme.h
    src/ui/StudioTheme.cpp
    src/ui/RhiViewportWidget.h
    src/ui/RhiViewportWidget.cpp
    src/ui/ViewportPanel.h
    src/ui/ViewportPanel.cpp
    src/ui/StudioMainWindow.h
    src/ui/StudioMainWindow.cpp
    src/widgets/ScrubSpinSlider.h
    src/widgets/ScrubSpinSlider.cpp
    src/widgets/XYPadWidget.h
    src/widgets/XYPadWidget.cpp
    src/widgets/ColorSwatchButton.h
    src/widgets/ColorSwatchButton.cpp
    src/widgets/CollapsibleSection.h
    src/widgets/CollapsibleSection.cpp
    src/widgets/AudioFftWidget.h
    src/widgets/AudioFftWidget.cpp
    src/widgets/WaveformScrubWidget.h
    src/widgets/WaveformScrubWidget.cpp
    src/panels/LayerStackPanel.h
    src/panels/LayerStackPanel.cpp
    src/panels/EffectsLibraryPanel.h
    src/panels/EffectsLibraryPanel.cpp
    src/panels/ContentBrowserPanel.h
    src/panels/ContentBrowserPanel.cpp
    src/panels/InspectorPanel.h
    src/panels/InspectorPanel.cpp
    src/panels/ShaderEditorPanel.h
    src/panels/ShaderEditorPanel.cpp
    src/panels/ConsolePanel.h
    src/panels/ConsolePanel.cpp
    src/panels/AudioPanel.h
    src/panels/AudioPanel.cpp
    src/panels/TransportBar.h
    src/panels/TransportBar.cpp
    src/dialogs/TemplatePickerDialog.h
    src/dialogs/TemplatePickerDialog.cpp
    src/dialogs/StudioDialogs.h
    src/dialogs/StudioDialogs.cpp
)

qt_add_resources(sonora-viz-editor "editor_spec"
    PREFIX "/spec"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/../shaders"
    FILES
        "${CMAKE_CURRENT_SOURCE_DIR}/../shaders/SHADER_SPEC.md"
)

qt_add_resources(sonora-viz-editor "editor_shaders"
    PREFIX "/editor_shaders"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/shaders"
    FILES
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders/fullscreen.qsb"
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders/mask_stencil.qsb"
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders/grid_overlay.qsb"
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders/image_layer.qsb"
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders/postfx_overlay.qsb"
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders/mesh3d.vert.qsb"
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders/mesh3d.frag.qsb"
)

target_include_directories(sonora-viz-editor PRIVATE src)
target_link_libraries(sonora-viz-editor PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::GuiPrivate
    Qt6::Network
    Qt6::Widgets
    ads::qtadvanceddocking
    z
)

# Headless Phase 1 verification test (zero QtQuick/Widgets dependency).
enable_testing()
add_executable(sonora-viz-phase1-test
    tests/phase1_test.cpp
    src/ZipArchive.h
    src/ZipArchive.cpp
    src/ProjectModel.h
    src/ProjectModel.cpp
    src/HistoryManager.h
    src/HistoryManager.cpp
    src/LayoutManager.h
    src/LayoutManager.cpp
    src/AudioPipeline.h
    src/AudioPipeline.cpp
    src/MaskPainter.h
    src/MaskPainter.cpp
)
target_include_directories(sonora-viz-phase1-test PRIVATE src)
target_link_libraries(sonora-viz-phase1-test PRIVATE Qt6::Core Qt6::Gui z)
set_target_properties(sonora-viz-phase1-test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
)
add_test(NAME sonora-viz-phase1-test COMMAND sonora-viz-phase1-test)

# Comprehensive editor core, registry, shader pipeline, mask undo/round-trip & offscreen UI tests.
add_executable(sonora-viz-editor-core-test
    tests/editor_core_test.cpp
    src/ZipArchive.h
    src/ZipArchive.cpp
    src/ProjectModel.h
    src/ProjectModel.cpp
    src/HistoryManager.h
    src/HistoryManager.cpp
    src/AudioPipeline.h
    src/AudioPipeline.cpp
    src/MaskPainter.h
    src/MaskPainter.cpp
    src/Mesh3DData.h
    src/Mesh3DData.cpp
    src/GlslHighlighter.h
    src/GlslHighlighter.cpp
    src/LiveBridge.h
    src/LiveBridge.cpp
    src/ShaderCatalog.h
    src/ShaderCatalog.cpp
    src/ShaderBuilder.h
    src/ShaderBuilder.cpp
    src/ui/StudioIcons.h
    src/ui/StudioIcons.cpp
    src/widgets/CollapsibleSection.h
    src/widgets/CollapsibleSection.cpp
    src/dialogs/TemplatePickerDialog.h
    src/dialogs/TemplatePickerDialog.cpp
    src/panels/EffectsLibraryPanel.h
    src/panels/EffectsLibraryPanel.cpp
)
target_include_directories(sonora-viz-editor-core-test PRIVATE src)
target_link_libraries(sonora-viz-editor-core-test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Widgets
    z
)
set_target_properties(sonora-viz-editor-core-test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
)
add_test(NAME sonora-viz-editor-core-test COMMAND sonora-viz-editor-core-test)

# Pass Qt's qsb binary location as a dev fallback hint (never links Qt6ShaderTools into SonoraApp).
get_target_property(_ed_qmake_exe Qt6::qmake IMPORTED_LOCATION)
get_filename_component(_ed_qt_bin_dir "${_ed_qmake_exe}" DIRECTORY)
find_program(SONORA_QSB_EXECUTABLE qsb HINTS "${_ed_qt_bin_dir}")
if(SONORA_QSB_EXECUTABLE)
    target_compile_definitions(sonora-viz-editor PRIVATE
        SONORA_QSB_HINT="${SONORA_QSB_EXECUTABLE}"
    )
endif()

set_target_properties(sonora-viz-editor PROPERTIES
    WIN32_EXECUTABLE TRUE
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
)
