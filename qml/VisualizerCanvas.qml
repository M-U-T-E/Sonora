import QtQuick
import QtQuick.Window
import Sonora

// Eight-mode spectrum visualizer backed by a pure GPU QSGGeometryNode
// (zero Canvas QImage backing store, zero resize reallocation spikes, zero GC).
Item {
    id: root

    property bool compact: false
    property int mode: appSettings.visualizerMode
    property bool playing: audioEngine.isPlaying
    property bool drawBackground: !compact
    property real phase: 0
    readonly property bool windowShown: Window.window !== null
                                        && Window.window.visible
                                        && Window.window.visibility !== Window.Minimized

    VisualizerItem {
        anchors.fill: parent
        clip: true
        analyzer: spectrumAnalyzer
        mode: root.mode
        compact: root.compact
        playing: root.playing
        drawBackground: root.drawBackground
        phase: root.phase
        accentColor: Theme.accent
        secondaryColor: Theme.accentShift(0.42, 1.0, 0.62)
        altColor: Theme.accentShift(-0.30, 1.0, 0.55)
        hotColor: Qt.lighter(Theme.accent, 1.45)
        bgWindowColor: Theme.bgWindow
        bgSurfaceColor: Theme.bgSurface
    }

    Timer {
        // Match SpectrumAnalyzer's 30 Hz FFT cadence (avoids redundant 50 FPS GPU uploads).
        interval: root.playing ? 33 : 100
        repeat: true
        running: root.visible && root.windowShown
        onTriggered: root.phase += interval / 1000.0
    }
}
