import QtQuick
import QtQuick.Controls

// Dark glass dropdown. `options` = [{ id, label }].
Item {
    id: root
    property var options: []
    property string currentId: ""
    property string placeholder: "Select..."
    property bool open: false
    signal selected(string id)

    readonly property string currentLabel: {
        for (var i = 0; i < options.length; ++i) {
            if (options[i].id === currentId) return options[i].label
        }
        return placeholder
    }

    implicitWidth: 260
    implicitHeight: 40

    Rectangle {
        anchors.fill: parent
        radius: Theme.radiusSm
        color: Theme.withAlpha(Theme.bgSurface, 0.9)
        border.color: root.open ? Theme.accent : Theme.borderSubtle
        border.width: 1

        Text {
            anchors.left: parent.left
            anchors.leftMargin: 12
            anchors.right: chevron.left
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            text: root.currentLabel
            color: Theme.textPrimary
            font.pixelSize: 13
            elide: Text.ElideRight
        }

        AppIcon {
            id: chevron
            anchors.right: parent.right
            anchors.rightMargin: 10
            anchors.verticalCenter: parent.verticalCenter
            name: "chevron-down"
            size: 14
            color: root.open ? Theme.accent : Theme.textMuted
            rotation: root.open ? 180 : 0
            Behavior on rotation { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
        }

        MouseArea {
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: root.open = !root.open
        }
    }

    Popup {
        id: popup
        y: root.height + 6
        width: root.width
        visible: root.open
        padding: 6
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        onClosed: {
            root.open = false
            comboScroller.cancel()
        }

        background: Rectangle {
            color: Theme.bgElevated
            radius: Theme.radiusSm
            border.color: Theme.borderStrong
            border.width: 1
        }

        contentItem: Item {
            implicitWidth: root.width - 12
            implicitHeight: Math.min(comboList.contentHeight, 250)

            ListView {
                id: comboList
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                anchors.right: parent.right
                anchors.rightMargin: 14
                clip: true
                spacing: 2
                model: root.options

                delegate: Rectangle {
                    width: comboList.width
                    height: 34
                    radius: Theme.radiusXs
                    color: optMa.containsMouse ? Theme.bgCardHover : "transparent"

                    Text {
                        anchors.left: parent.left
                        anchors.leftMargin: 10
                        anchors.right: parent.right
                        anchors.rightMargin: 28
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.label
                        color: modelData.id === root.currentId ? Theme.accent : Theme.textPrimary
                        font.pixelSize: 13
                        font.bold: modelData.id === root.currentId
                        elide: Text.ElideRight
                    }
                    AppIcon {
                        visible: modelData.id === root.currentId
                        anchors.right: parent.right
                        anchors.rightMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                        name: "check"
                        size: 13
                        color: Theme.accent
                    }
                    MouseArea {
                        id: optMa
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            root.open = false
                            root.selected(modelData.id)
                        }
                    }
                }
            }

            StylizedScrollBar {
                flickable: comboList
                anchors.top: comboList.top
                anchors.bottom: comboList.bottom
                anchors.right: parent.right
            }

            MiddleClickScroller {
                id: comboScroller
                flickable: comboList
                anchors.fill: comboList
            }
        }
    }
}
