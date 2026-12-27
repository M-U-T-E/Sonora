import QtQuick

// Segmented pill control with a sliding active indicator.
Item {
    id: root
    property var tabs: []            // [{ key, label, icon }]
    property string currentKey: ""
    property bool stretch: false
    property int pillHeight: 34
    property int fontSize: 12
    signal selected(string key)

    readonly property int activeIndex: {
        for (var i = 0; i < tabs.length; ++i) {
            if (tabs[i].key === currentKey) return i
        }
        return 0
    }

    function updateIndicator() {
        var it = rep.itemAt(root.activeIndex)
        if (it) {
            indicator.x = it.x + 2
            indicator.width = Math.max(0, it.width - 4)
        } else {
            indicator.x = 4
            indicator.width = 0
        }
    }

    onActiveIndexChanged: updateIndicator()
    onWidthChanged: updateIndicator()
    onStretchChanged: updateIndicator()
    onTabsChanged: Qt.callLater(updateIndicator)
    onPillHeightChanged: updateIndicator()
    Component.onCompleted: Qt.callLater(updateIndicator)

    implicitWidth: row.implicitWidth + 8
    implicitHeight: pillHeight + 6

    Rectangle {
        anchors.fill: parent
        radius: height / 2
        color: Theme.withAlpha(Theme.bgSurface, 0.65)
        border.color: Theme.borderSubtle
        border.width: 1
    }

    Rectangle {
        id: indicator
        y: 3
        height: root.pillHeight
        radius: height / 2
        color: Theme.accent
        visible: rep.count > 0
        x: 4
        width: 0
        Behavior on x { enabled: root.visible; NumberAnimation { duration: 240; easing.type: Easing.OutCubic } }
        Behavior on width { enabled: root.visible; NumberAnimation { duration: 240; easing.type: Easing.OutCubic } }
    }

    Row {
        id: row
        anchors.centerIn: parent
        spacing: 0

        Repeater {
            id: rep
            model: root.tabs
            onCountChanged: Qt.callLater(root.updateIndicator)
            delegate: Item {
                id: tabItem
                readonly property bool isActive: modelData.key === root.currentKey
                readonly property bool isHovered: tabMa.containsMouse
                width: root.stretch ? (root.width - 8) / Math.max(1, root.tabs.length) : contentRow.implicitWidth + 26
                height: root.pillHeight + 6
                onXChanged: if (isActive) root.updateIndicator()
                onWidthChanged: if (isActive) root.updateIndicator()

                Row {
                    id: contentRow
                    anchors.centerIn: parent
                    spacing: 6
                    AppIcon {
                        anchors.verticalCenter: parent.verticalCenter
                        visible: (modelData.icon || "").length > 0
                        name: modelData.icon || "music"
                        size: 13
                        color: tabItem.isActive ? Theme.textOnAccent : Theme.textSecondary
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.label
                        font.pixelSize: root.fontSize
                        font.bold: tabItem.isActive
                        color: tabItem.isActive ? Theme.textOnAccent
                             : (tabItem.isHovered ? Theme.textPrimary : Theme.textSecondary)
                    }
                }

                MouseArea {
                    id: tabMa
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.selected(modelData.key)
                }
            }
        }
    }
}
