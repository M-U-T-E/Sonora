import QtQuick

// Custom slider: glowing fill track, tactile thumb, wheel support. Emits `moved`; parent owns value.
Item {
    id: root
    property real from: 0
    property real to: 1
    property real value: 0
    property real stepSize: 0
    property bool showValueOnHover: false
    signal moved(real value)

    readonly property real ratio: (to > from) ? Math.max(0, Math.min(1, (value - from) / (to - from))) : 0
    readonly property bool hovered: ma.containsMouse
    readonly property bool pressed: ma.pressed

    implicitWidth: 170
    implicitHeight: 28

    Rectangle {
        id: track
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        height: 6
        radius: 3
        color: Theme.withAlpha(Theme.bgSurface, 0.95)
        border.color: Theme.borderSubtle
        border.width: 1

        Rectangle {
            width: Math.max(height, track.width * root.ratio)
            height: parent.height
            radius: 3
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: Theme.accentMedium }
                GradientStop { position: 1.0; color: Theme.accent }
            }
        }
    }

    Rectangle {
        width: thumb.width + 12
        height: width
        radius: width / 2
        anchors.verticalCenter: parent.verticalCenter
        x: track.x + root.ratio * track.width - width / 2
        color: Theme.accentA(0.20)
        visible: root.hovered || root.pressed
        scale: root.pressed ? 1.15 : 1.0
        Behavior on scale { NumberAnimation { duration: 110 } }
    }

    Rectangle {
        id: thumb
        width: root.pressed ? 19 : (root.hovered ? 17 : 15)
        height: width
        radius: width / 2
        anchors.verticalCenter: parent.verticalCenter
        x: track.x + root.ratio * track.width - width / 2
        color: Theme.textPrimary
        border.color: Theme.accent
        border.width: 2.5
        Behavior on width { NumberAnimation { duration: 100 } }
    }

    MouseArea {
        id: ma
        anchors.fill: parent
        anchors.topMargin: -8
        anchors.bottomMargin: -8
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor

        function emitAt(mx) {
            var r = Math.max(0.0, Math.min(1.0, mx / Math.max(1, track.width)))
            var v = root.from + r * (root.to - root.from)
            if (root.stepSize > 0) v = Math.round(v / root.stepSize) * root.stepSize
            v = Math.max(root.from, Math.min(root.to, v))
            root.moved(v)
        }

        onPressed: (mouse) => emitAt(mouse.x)
        onPositionChanged: (mouse) => { if (pressed) emitAt(mouse.x) }
        onWheel: (wheel) => {
            var step = root.stepSize > 0 ? root.stepSize : (root.to - root.from) / 20
            var next = root.value + (wheel.angleDelta.y > 0 ? step : -step)
            if (root.stepSize > 0) next = Math.round(next / root.stepSize) * root.stepSize
            next = Math.max(root.from, Math.min(root.to, next))
            root.moved(next)
        }
    }
}
