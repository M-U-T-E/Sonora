import QtQuick
import Sonora

// Waveform seek bar backed by a pure GPU QSGGeometryNode (zero Canvas,
// zero QImage backing store, zero reallocation on window resize).
Item {
    id: root

    property real position: 0
    property real duration: 0
    property int seed: 0
    property bool compact: false
    property bool interactive: true
    property real dragRatio: -1
    property real hoverRatio: -1
    property var waveform: []

    signal seekRequested(real ms)

    readonly property real ratio: duration > 0 ? Math.max(0, Math.min(1, position / duration)) : 0
    readonly property real displayRatio: dragRatio >= 0 ? dragRatio : ratio
    readonly property bool hovered: ma.containsMouse

    implicitHeight: compact ? 22 : 34
    height: implicitHeight

    function formatMs(ms) {
        if (ms <= 0) return "0:00"
        var total = Math.floor(ms / 1000)
        var m = Math.floor(total / 60)
        var s = total % 60
        return m + ":" + (s < 10 ? "0" : "") + s
    }

    WaveformSeekBarItem {
        anchors.fill: parent
        displayRatio: root.displayRatio
        hoverRatio: root.hoverRatio
        hovered: root.hovered
        active: root.duration > 0
        compact: root.compact
        seed: root.seed
        waveform: root.waveform
        accentColor: Theme.accent
        hotColor: Qt.lighter(Theme.accent, 1.35)
        playheadColor: Theme.textPrimary
    }

    Rectangle {
        visible: root.hovered && root.duration > 0 && root.dragRatio < 0
        x: Math.max(0, Math.min(parent.width - width, root.hoverRatio * parent.width - width / 2))
        y: -26
        width: 46
        height: 20
        radius: 10
        color: Theme.bgElevated
        border.color: Theme.borderStrong
        border.width: 1
        z: 5
        Text {
            anchors.centerIn: parent
            text: root.formatMs(root.hoverRatio * root.duration)
            color: Theme.textPrimary
            font.pixelSize: 10
            font.bold: true
        }
    }

    MouseArea {
        id: ma
        anchors.fill: parent
        anchors.topMargin: -6
        anchors.bottomMargin: -6
        hoverEnabled: true
        enabled: root.interactive && root.duration > 0
        cursorShape: Qt.PointingHandCursor
        preventStealing: true

        function ratioAt(mx) {
            return Math.max(0, Math.min(1, mx / Math.max(1, width)))
        }

        onPressed: (mouse) => {
            root.dragRatio = ratioAt(mouse.x)
        }
        onPositionChanged: (mouse) => {
            root.hoverRatio = ratioAt(mouse.x)
            if (pressed) root.dragRatio = ratioAt(mouse.x)
        }
        onReleased: () => {
            if (root.dragRatio >= 0) {
                var target = root.dragRatio * root.duration
                root.dragRatio = -1
                root.seekRequested(target)
            }
        }
        onCanceled: root.dragRatio = -1
        onExited: root.hoverRatio = -1
        onWheel: (wheel) => {
            if (root.duration <= 0) return
            var delta = (wheel.angleDelta.y > 0 ? 1 : -1) * 5000
            root.seekRequested(Math.max(0, Math.min(root.duration, root.position + delta)))
        }
    }
}
