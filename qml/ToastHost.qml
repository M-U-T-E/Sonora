import QtQuick
import QtQuick.Layouts

// Bottom-center toast notifications with slide/fade and auto-dismiss queue.
Item {
    id: host
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.bottom: parent.bottom
    anchors.bottomMargin: 28
    height: 56
    z: 200

    property var queue: []
    property string currentText: ""
    property string currentIcon: "check"
    property bool showing: false

    function show(message, icon) {
        queue.push({ text: message, icon: icon || "check" })
        if (!showing) next()
    }

    function next() {
        if (queue.length === 0) {
            showing = false
            return
        }
        var item = queue.shift()
        currentText = item.text
        currentIcon = item.icon
        showing = true
        toastTimer.restart()
    }

    Timer {
        id: toastTimer
        interval: 2200
        onTriggered: {
            host.showing = false
            nextTimer.restart()
        }
    }
    Timer {
        id: nextTimer
        interval: 240
        onTriggered: host.next()
    }

    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        height: 44
        width: toastRow.implicitWidth + 34
        radius: 22
        color: Theme.withAlpha(Theme.bgElevated, 0.96)
        border.color: Theme.accentMedium
        border.width: 1
        opacity: host.showing ? 1 : 0
        y: host.showing ? 0 : 14
        scale: host.showing ? 1.0 : 0.92

        Behavior on opacity { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
        Behavior on y { NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }
        Behavior on scale { NumberAnimation { duration: 220; easing.type: Easing.OutBack } }

        RowLayout {
            id: toastRow
            anchors.centerIn: parent
            spacing: 9
            Rectangle {
                width: 24
                height: 24
                radius: 12
                color: Theme.accentSoft
                AppIcon {
                    anchors.centerIn: parent
                    name: host.currentIcon
                    size: 13
                    color: Theme.accent
                }
            }
            Text {
                text: host.currentText
                color: Theme.textPrimary
                font.pixelSize: 12
                font.bold: true
            }
        }
    }
}
