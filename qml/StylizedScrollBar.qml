import QtQuick

// Vertical overlay scrollbar with a generous hit target and a thumb that
// never shrinks below `minimumThumbHeight`, no matter how long the list is.
// Bind `flickable` to any ListView / Flickable (e.g. ScrollView.contentItem).
Item {
    id: root

    property var flickable: null
    property int hitWidth: 16
    property int minimumThumbHeight: 48
    property int visualWidth: 6
    property int rightInset: 1

    readonly property real contentHeight: flickable ? flickable.contentHeight : 0
    readonly property real viewportHeight: flickable ? flickable.height : 0
    readonly property real maxScroll: Math.max(0, contentHeight - viewportHeight)
    readonly property bool scrollable: flickable !== null && maxScroll > 1
    readonly property real ratio: contentHeight > 0 ? viewportHeight / contentHeight : 1
    readonly property real thumbHeight: Math.max(0, Math.min(height, Math.max(minimumThumbHeight, height * ratio)))
    readonly property real maxThumbY: Math.max(0, height - thumbHeight)
    readonly property real scrollPos: maxScroll > 0 && flickable
                                  ? Math.max(0, Math.min(1, flickable.contentY / maxScroll))
                                  : 0
    readonly property real thumbY: scrollPos * maxThumbY

    property bool dragging: false
    property real dragOffset: 0
    readonly property bool hovered: mouse.containsMouse

    implicitWidth: hitWidth
    width: hitWidth
    z: 50
    visible: scrollable || dragging
    opacity: scrollable ? 1 : 0
    enabled: scrollable

    function clamp(v, lo, hi) { return Math.max(lo, Math.min(hi, v)) }

    function pageBy(direction) {
        if (!flickable || maxScroll <= 0) return
        flickable.cancelFlick()
        var page = Math.max(40, flickable.height * 0.9)
        flickable.contentY = clamp(flickable.contentY + direction * page, 0, maxScroll)
    }

    // Faint track appears on hover/drag to show the full scroll range.
    Rectangle {
        visible: root.hovered || root.dragging
        x: root.width - root.rightInset - width
        y: 2
        width: 4
        height: Math.max(0, root.height - 4)
        radius: 2
        color: Theme.withAlpha(Theme.textPrimary, 0.07)
    }

    Rectangle {
        id: thumb
        x: root.width - root.rightInset - width
        y: root.thumbY
        width: root.dragging || mouse.pressed ? root.visualWidth + 4
                                               : (root.hovered ? root.visualWidth + 3 : root.visualWidth)
        height: root.thumbHeight
        radius: width / 2
        color: root.dragging || mouse.pressed
               ? Theme.accent
               : (root.hovered ? Theme.accentA(0.9) : Theme.accentA(0.55))
        Behavior on width { NumberAnimation { duration: 100; easing.type: Easing.OutCubic } }
        Behavior on color { ColorAnimation { duration: 110 } }

        Rectangle {
            visible: root.hovered || root.dragging
            anchors.centerIn: parent
            width: 2
            height: Math.min(18, Math.max(6, parent.height - 14))
            radius: 1
            color: Theme.withAlpha(Theme.textOnAccent, 0.35)
        }
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton
        cursorShape: Qt.PointingHandCursor
        preventStealing: true

        onPressed: (m) => {
            if (!root.scrollable || !root.flickable) return
            root.flickable.cancelFlick()
            var onThumb = m.y >= thumb.y && m.y <= thumb.y + thumb.height
            if (onThumb) {
                root.dragOffset = m.y - thumb.y
            } else {
                root.dragOffset = thumb.height / 2
                root.pageBy(m.y < thumb.y ? -1 : 1)
            }
            root.dragging = true
        }
        onPositionChanged: (m) => {
            if (!root.dragging || !pressed || !root.flickable) return
            if (root.maxScroll <= 0 || root.maxThumbY <= 0) return
            var ty = root.clamp(m.y - root.dragOffset, 0, root.maxThumbY)
            root.flickable.contentY = (ty / root.maxThumbY) * root.maxScroll
        }
        onReleased: root.dragging = false
        onCanceled: root.dragging = false
    }
}
