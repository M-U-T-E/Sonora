import QtQuick

// Browser-style middle-click autoscroll for any vertical Flickable.
// Press the mouse wheel to drop an anchor, then move the cursor above or
// below it to scroll continuously (faster the further you move). Left/right
// click, Esc or another middle press cancels. While inactive only middle
// clicks are intercepted, so wheel scrolling, hover and left clicks reach
// the list beneath untouched.
Item {
    id: root

    property var flickable: null
    property int deadZone: 14
    property real speedGain: 10.0      // px/sec of scroll per px beyond dead zone
    property real maxSpeed: 2400.0     // px/sec
    property bool active: false

    readonly property real maxScroll: flickable ? Math.max(0, flickable.contentHeight - flickable.height) : 0
    readonly property bool scrollable: flickable !== null && maxScroll > 1

    property real anchorX: 0
    property real anchorY: 0
    property real cursorY: 0
    property real velocity: 0

    function clamp(v, lo, hi) { return Math.max(lo, Math.min(hi, v)) }

    function setWindowScroller(on) {
        var w = root.Window.window
        if (!w || w.activeAutoscroller === undefined) return
        if (on) w.activeAutoscroller = root
        else if (w.activeAutoscroller === root) w.activeAutoscroller = null
    }

    function begin(x, y) {
        if (!scrollable) return
        anchorX = x
        anchorY = y
        cursorY = y
        velocity = 0
        active = true
        if (flickable) flickable.cancelFlick()
        setWindowScroller(true)
    }

    function cancel() {
        if (!active) return
        active = false
        velocity = 0
        setWindowScroller(false)
    }

    function updateVelocity() {
        if (!active) return
        var dy = cursorY - anchorY
        var dist = Math.abs(dy)
        if (dist <= deadZone) {
            velocity = 0
            return
        }
        var power = dist - deadZone
        var speed = Math.min(maxSpeed, power * speedGain)
        velocity = dy < 0 ? -speed : speed
    }

    function step(dt) {
        if (!active || !flickable) return
        if (maxScroll <= 0) {
            cancel()
            return
        }
        if (velocity === 0) return
        // FrameAnimation.frameTime is in milliseconds on some Qt versions and
        // seconds on others; normalise so the scroll speed is always px/sec.
        var seconds = dt > 1 ? dt / 1000 : dt
        var delta = velocity * Math.min(Math.max(seconds, 0), 0.05)
        var current = flickable.contentY
        var next = clamp(current + delta, 0, maxScroll)
        if (Math.abs(next - current) > 0.001)
            flickable.contentY = next
    }

    // Esc cancels autoscroll without closing other overlays.
    Shortcut {
        sequence: "Escape"
        enabled: root.active
        onActivated: root.cancel()
    }

    Component.onDestruction: if (active) cancel()

    MouseArea {
        id: ma
        anchors.fill: parent
        hoverEnabled: root.active
        preventStealing: true
        acceptedButtons: root.active ? (Qt.LeftButton | Qt.RightButton | Qt.MiddleButton)
                                     : Qt.MiddleButton
        cursorShape: root.active ? Qt.SizeVerCursor : undefined

        onPressed: (m) => {
            if (m.button === Qt.MiddleButton) {
                if (root.active) root.cancel()
                else root.begin(m.x, m.y)
            } else if (root.active) {
                root.cancel()
            }
        }
        onPositionChanged: (m) => {
            if (!root.active) return
            root.cursorY = m.y
            root.updateVelocity()
        }
        onCanceled: root.cancel()
    }

    FrameAnimation {
        running: root.active && root.velocity !== 0
        onTriggered: root.step(frameTime)
    }

    Rectangle {
        id: indicator
        visible: root.active
        width: 40
        height: 40
        radius: width / 2
        x: Math.max(4, Math.min(root.width - width - 4, root.anchorX - width / 2))
        y: Math.max(4, Math.min(root.height - height - 4, root.anchorY - height / 2))
        color: Theme.withAlpha(Theme.bgElevated, 0.94)
        border.color: root.velocity !== 0 ? Theme.accent : Theme.accentMedium
        border.width: 1.5
        scale: root.active ? 1.0 : 0.8
        Behavior on scale { NumberAnimation { duration: 120; easing.type: Easing.OutBack } }
        Behavior on border.color { ColorAnimation { duration: 120 } }

        Rectangle {
            anchors.fill: parent
            anchors.margins: -3
            radius: width / 2
            color: "transparent"
            border.color: Theme.accentA(root.velocity !== 0 ? 0.35 : 0.15)
            border.width: 2
            z: -1
        }

        AppIcon {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            anchors.topMargin: 5
            name: "chevron-down"
            size: 12
            rotation: 180
            color: root.velocity < 0 ? Theme.accent : Theme.textMuted
        }

        Rectangle {
            width: 6
            height: 6
            radius: 3
            anchors.horizontalCenter: parent.horizontalCenter
            y: parent.height / 2 - height / 2
               + Math.max(-5, Math.min(5, (root.velocity / root.maxSpeed) * 9))
            color: root.velocity !== 0 ? Theme.accent : Theme.textSecondary
            Behavior on color { ColorAnimation { duration: 100 } }
        }

        AppIcon {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 5
            name: "chevron-down"
            size: 12
            color: root.velocity > 0 ? Theme.accent : Theme.textMuted
        }
    }
}
