import QtQuick
import QtQuick.Controls
import QtQuick.Window

// Custom frameless title bar: brand mark, drag/maximize surface and window controls.
Item {
    id: root

    property bool isMaximized: false
    signal minimizeRequested()
    signal maximizeToggleRequested()
    signal closeRequested()
    signal miniPlayerRequested()

    implicitHeight: 38

    // Drag surface (sits underneath the controls).
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton
        onPressed: (mouse) => {
            if (mouse.button === Qt.LeftButton && !root.isMaximized && Window.window)
                Window.window.startSystemMove()
        }
        onDoubleClicked: root.maximizeToggleRequested()
    }

    // ---- Brand -------------------------------------------------------------
    Row {
        anchors.left: parent.left
        anchors.leftMargin: 14
        anchors.verticalCenter: parent.verticalCenter
        spacing: 8

        AppLogo {
            size: 20
            anchors.verticalCenter: parent.verticalCenter
        }

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: "SONORA"
            color: Theme.textPrimary
            font.pixelSize: 11
            font.bold: true
            font.letterSpacing: 2.6
        }

        Rectangle {
            visible: root.width > 700
            anchors.verticalCenter: parent.verticalCenter
            width: 1
            height: 12
            color: Theme.borderSubtle
        }

        Text {
            visible: root.width > 700
            anchors.verticalCenter: parent.verticalCenter
            text: "Local Music Player"
            color: Theme.textMuted
            font.pixelSize: 10
            font.letterSpacing: 0.4
        }
    }

    // ---- Window controls ---------------------------------------------------
    Row {
        anchors.right: parent.right
        anchors.rightMargin: 6
        anchors.verticalCenter: parent.verticalCenter
        spacing: 2

        WinButton {
            iconName: "pip"
            tip: "Mini player (Ctrl+M)"
            onClicked: root.miniPlayerRequested()
        }

        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: 1
            height: 14
            color: Theme.borderSubtle
        }

        WinButton {
            iconName: "win-min"
            tip: "Minimize"
            onClicked: root.minimizeRequested()
        }

        WinButton {
            iconName: root.isMaximized ? "win-restore" : "win-max"
            tip: root.isMaximized ? "Restore" : "Maximize"
            onClicked: root.maximizeToggleRequested()
        }

        WinButton {
            iconName: "x"
            tip: "Close to tray"
            danger: true
            onClicked: root.closeRequested()
        }
    }

    component WinButton: Rectangle {
        id: wb
        property string iconName: ""
        property string tip: ""
        property bool danger: false
        signal clicked()

        width: 36
        height: 28
        radius: 8
        color: {
            if (wb.danger) {
                if (wbMa.pressed) return "#B93136"
                return wbMa.containsMouse ? "#E5484D" : "transparent"
            }
            return wbMa.pressed ? Theme.withAlpha(Theme.bgCardHover, 0.85)
                                : (wbMa.containsMouse ? Theme.bgCardHover : "transparent")
        }
        Behavior on color { ColorAnimation { duration: 110 } }

        AppIcon {
            anchors.centerIn: parent
            name: wb.iconName
            size: 14
            color: wb.danger && wbMa.containsMouse ? "#FFFFFF"
                 : (wbMa.containsMouse ? Theme.textPrimary : Theme.textSecondary)
        }

        MouseArea {
            id: wbMa
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: wb.clicked()
        }

        ToolTip.visible: wbMa.containsMouse && wb.tip.length > 0
        ToolTip.text: wb.tip
        ToolTip.delay: 500
    }
}
