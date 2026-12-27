import QtQuick
import QtQuick.Controls

// Vertical equalizer fader: value label on top, centred bipolar track, band
// label below. Drag, wheel or double-click (reset to 0 dB).
Item {
    id: root

    property real value: 0
    property real from: -12
    property real to: 12
    property string label: ""
    property string tooltip: ""

    signal moved(real value)

    readonly property real ratio: (to > from) ? Math.max(0, Math.min(1, (value - from) / (to - from))) : 0.5
    readonly property bool hovered: ma.containsMouse
    readonly property bool active: Math.abs(value) > 0.01

    implicitWidth: 46
    implicitHeight: 178

    function formatDb(v) {
        return (v > 0.01 ? "+" : "") + (Math.abs(v) < 0.01 ? "0" : v.toFixed(1))
    }

    Text {
        id: valueText
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        text: root.formatDb(root.value)
        color: root.active ? Theme.accent : Theme.textMuted
        font.pixelSize: 10
        font.bold: true
        font.family: "Consolas"
    }

    Text {
        id: labelText
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        text: root.label
        color: root.hovered ? Theme.textPrimary : Theme.textSecondary
        font.pixelSize: 10
        font.bold: true
    }

    Item {
        id: trackArea
        anchors.top: valueText.bottom
        anchors.topMargin: 8
        anchors.bottom: labelText.top
        anchors.bottomMargin: 8
        anchors.horizontalCenter: parent.horizontalCenter
        width: 30

        readonly property real midY: height / 2
        readonly property real pad: 7
        readonly property real thumbCenterY: pad + (1 - root.ratio) * Math.max(0, height - pad * 2)

        // Track groove
        Rectangle {
            anchors.centerIn: parent
            width: 6
            height: parent.height
            radius: 3
            color: Theme.withAlpha(Theme.bgSurface, 0.95)
            border.color: Theme.borderSubtle
            border.width: 1
        }

        // Zero tick
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            y: parent.midY - 0.5
            width: 14
            height: 1
            color: Theme.borderStrong
        }

        // Fill from the 0 dB centre to the current value
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            width: 6
            radius: 3
            visible: root.active
            y: Math.min(trackArea.midY, trackArea.thumbCenterY)
            height: Math.abs(trackArea.thumbCenterY - trackArea.midY)
            color: Theme.accent
        }

        // Thumb
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            width: 22
            height: 12
            radius: 6
            y: trackArea.thumbCenterY - height / 2
            color: root.active ? Theme.textPrimary : Theme.withAlpha(Theme.textPrimary, 0.86)
            border.color: root.hovered || ma.pressed ? Qt.lighter(Theme.accent, 1.15) : Theme.accent
            border.width: 2
            scale: ma.pressed ? 1.1 : (root.hovered ? 1.04 : 1.0)
            Behavior on scale { NumberAnimation { duration: 90 } }
        }

        MouseArea {
            id: ma
            anchors.fill: parent
            anchors.leftMargin: -6
            anchors.rightMargin: -6
            hoverEnabled: true
            preventStealing: true
            cursorShape: Qt.PointingHandCursor

            function emitAt(my) {
                var y = mapToItem(trackArea, 0, my).y
                var p = trackArea.pad
                var t = Math.max(0, Math.min(1, (y - p) / Math.max(1, trackArea.height - p * 2)))
                var v = root.from + (1 - t) * (root.to - root.from)
                v = Math.round(v * 2) / 2
                v = Math.max(root.from, Math.min(root.to, v))
                root.moved(v)
            }

            onPressed: (mouse) => emitAt(mouse.y)
            onPositionChanged: (mouse) => { if (pressed) emitAt(mouse.y) }
            onDoubleClicked: root.moved(0)
            onWheel: (wheel) => {
                var step = wheel.angleDelta.y > 0 ? 0.5 : -0.5
                var next = Math.max(root.from, Math.min(root.to, root.value + step))
                root.moved(next)
            }
        }

        ToolTip.visible: ma.containsMouse
        ToolTip.text: (root.tooltip.length > 0 ? root.tooltip + "  ·  " : "") + root.formatDb(root.value) + " dB"
        ToolTip.delay: 350
    }
}
