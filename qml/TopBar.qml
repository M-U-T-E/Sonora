import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

// Top navigation bar: primary sections on the left, playlist chips on the right.
GlassPanel {
    id: root

    property string currentSection: "all"
    property int currentPlaylistId: -1
    property int contextPlaylistId: -1
    property string contextPlaylistName: ""

    signal navigate(string section)
    signal playlistSelected(int id, string name)
    signal newPlaylistRequested()
    signal setCoverRequested(int id)
    signal deletePlaylistRequested(int id, string name)

    readonly property bool showLabels: width >= 1080
    readonly property bool roomy: width >= 780

    tint: Theme.bgSidebar
    baseOpacity: 0.46
    opacityRange: 0.4
    radius: 20

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 8
        anchors.rightMargin: 8
        anchors.topMargin: 6
        anchors.bottomMargin: 6
        spacing: 6

        // ---- Primary navigation -------------------------------------------
        NavPill {
            icon: "music"
            label: "All Songs"
            active: root.currentSection === "all"
            showLabel: root.showLabels
            onActivated: root.navigate("all")
        }
        NavPill {
            icon: "heart"
            label: "Liked Songs"
            active: root.currentSection === "favorites"
            showLabel: root.showLabels
            onActivated: root.navigate("favorites")
        }
        NavPill {
            icon: "clock"
            label: "Recently Played"
            active: root.currentSection === "recent"
            showLabel: root.showLabels
            onActivated: root.navigate("recent")
        }
        NavPill {
            icon: "orbit"
            label: "Visualizer"
            active: root.currentSection === "visualizer"
            showLabel: root.showLabels
            onActivated: root.navigate("visualizer")
        }
        NavPill {
            icon: "sliders"
            label: "Settings"
            active: root.currentSection === "settings"
            showLabel: root.showLabels
            onActivated: root.navigate("settings")
        }

        // ---- Divider -------------------------------------------------------
        Rectangle {
            Layout.preferredWidth: 1
            Layout.preferredHeight: 24
            Layout.leftMargin: 4
            Layout.rightMargin: 4
            color: Theme.borderSubtle
        }

        // ---- Playlist strip -------------------------------------------------
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true

            ListView {
                id: plList
                anchors.fill: parent
                orientation: ListView.Horizontal
                spacing: 6
                clip: true
                model: playlistModel
                boundsBehavior: Flickable.StopAtBounds

                WheelHandler {
                    acceptedDevices: PointerDevice.Mouse
                    onWheel: (event) => {
                        var maxX = Math.max(0, plList.contentWidth - plList.width)
                        plList.contentX = Math.max(0, Math.min(maxX, plList.contentX - event.angleDelta.y * 0.7))
                    }
                }

                delegate: Rectangle {
                    id: chip
                    readonly property bool isActive: root.currentSection === "playlist"
                                                     && root.currentPlaylistId === model.playlistId
                    readonly property bool isHovered: chipMa.containsMouse

                    height: 38
                    width: chipRow.implicitWidth + 20
                    radius: 12
                    color: isActive ? Theme.accentSoft : (isHovered ? Theme.bgCardHover : Theme.withAlpha(Theme.bgSurface, 0.55))
                    border.color: isActive ? Theme.accentMedium : "transparent"
                    border.width: 1
                    scale: chipMa.pressed ? 0.96 : 1.0
                    Behavior on color { ColorAnimation { duration: 130 } }
                    Behavior on scale { NumberAnimation { duration: 90 } }

                    Row {
                        id: chipRow
                        anchors.centerIn: parent
                        spacing: 7

                        ArtworkImage {
                            anchors.verticalCenter: parent.verticalCenter
                            width: 24
                            height: 24
                            radius: 12
                            playlistId: model.playlistId
                            revision: playlistModel.coverRevision
                            sourceSize: 72
                            fallbackIcon: "list-music"
                            fallbackColor: chip.isActive ? Theme.accent : Theme.textSecondary
                            fallbackBg: Theme.withAlpha(Theme.bgSurface, 0.9)
                        }

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: model.name
                            color: chip.isActive ? Theme.textPrimary : Theme.textSecondary
                            font.pixelSize: 11
                            font.bold: chip.isActive
                            elide: Text.ElideRight
                            horizontalAlignment: Text.AlignLeft
                            maximumLineCount: 1
                            width: Math.min(implicitWidth, 124)
                        }

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            visible: model.trackCount > 0
                            text: model.trackCount
                            color: Theme.textMuted
                            font.pixelSize: 9
                            font.bold: true
                            font.family: "Consolas"
                        }
                    }

                    MouseArea {
                        id: chipMa
                        anchors.fill: parent
                        hoverEnabled: true
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        cursorShape: Qt.PointingHandCursor
                        onClicked: (mouse) => {
                            if (mouse.button === Qt.RightButton) {
                                root.contextPlaylistId = model.playlistId
                                root.contextPlaylistName = model.name
                                var p = mapToItem(root, mouse.x, mouse.y)
                                var menuW = Math.max(202, ctxMenu.implicitWidth)
                                ctxMenu.x = Math.max(8, Math.min(p.x, root.width - menuW - 8))
                                ctxMenu.y = p.y + 10
                                ctxMenu.open()
                            } else {
                                root.playlistSelected(model.playlistId, model.name)
                            }
                        }
                    }

                    ToolTip.visible: chipMa.containsMouse
                    ToolTip.text: model.name + "  ·  " + (model.trackCount === 1 ? "1 track" : (model.trackCount + " tracks"))
                    ToolTip.delay: 450
                }
            }

            // Empty hint
            Text {
                anchors.verticalCenter: parent.verticalCenter
                anchors.left: parent.left
                anchors.leftMargin: 6
                visible: playlistModel.count === 0
                text: root.roomy ? "No playlists yet — create one to organize your music"
                                 : "No playlists yet"
                color: Theme.textMuted
                font.pixelSize: 11
                elide: Text.ElideRight
                width: parent.width - 12
            }
        }

        // ---- Scanning indicator ----------------------------------------------
        Row {
            visible: libraryScanner.scanning
            spacing: 6
            Layout.alignment: Qt.AlignVCenter

            Rectangle {
                width: 7
                height: 7
                radius: 4
                color: Theme.accent
                anchors.verticalCenter: parent.verticalCenter
                SequentialAnimation on opacity {
                    running: libraryScanner.scanning && root.visible
                             && Window.window !== null && Window.window.visible
                             && Window.window.visibility !== Window.Minimized
                    loops: Animation.Infinite
                    NumberAnimation { from: 1; to: 0.25; duration: 620; easing.type: Easing.InOutSine }
                    NumberAnimation { from: 0.25; to: 1; duration: 620; easing.type: Easing.InOutSine }
                }
            }
            Text {
                visible: root.roomy
                anchors.verticalCenter: parent.verticalCenter
                text: "Scanning " + libraryScanner.scannedCount
                color: Theme.textSecondary
                font.pixelSize: 10
            }
        }

        // ---- New playlist ----------------------------------------------------
        PillButton {
            visible: root.roomy
            text: "New Playlist"
            icon: "plus"
            compact: true
            onClicked: root.newPlaylistRequested()
        }
        IconButton {
            visible: !root.roomy
            diameter: 34
            iconSize: 16
            variant: "solid"
            iconName: "plus"
            tip: "New playlist"
            onClicked: root.newPlaylistRequested()
        }
    }

    // ---- Playlist context menu ---------------------------------------------
    Menu {
        id: ctxMenu
        padding: 6
        background: Rectangle {
            implicitWidth: 202
            color: Theme.bgElevated
            radius: Theme.radiusSm
            border.color: Theme.borderStrong
            border.width: 1
        }

        MenuItem {
            id: coverItem
            text: "Set cover image…"
            implicitWidth: 190
            implicitHeight: 34
            background: Rectangle {
                implicitWidth: 190
                radius: 8
                color: coverItem.highlighted ? Theme.bgCardHover : "transparent"
            }
            contentItem: Item {
                implicitWidth: 170
                implicitHeight: 34
                RowLayout {
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 8
                    AppIcon {
                        name: "image"
                        size: 14
                        color: coverItem.highlighted ? Theme.accent : Theme.textSecondary
                    }
                    Text {
                        text: coverItem.text
                        color: Theme.textPrimary
                        font.pixelSize: 12
                    }
                }
            }
            onTriggered: root.setCoverRequested(root.contextPlaylistId)
        }

        MenuItem {
            id: deleteItem
            text: "Delete playlist"
            implicitWidth: 190
            implicitHeight: 34
            background: Rectangle {
                implicitWidth: 190
                radius: 8
                color: deleteItem.highlighted ? Theme.dangerSoft : "transparent"
            }
            contentItem: Item {
                implicitWidth: 170
                implicitHeight: 34
                RowLayout {
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 8
                    AppIcon {
                        name: "trash"
                        size: 14
                        color: Theme.danger
                    }
                    Text {
                        text: deleteItem.text
                        color: Theme.danger
                        font.pixelSize: 12
                    }
                }
            }
            onTriggered: root.deletePlaylistRequested(root.contextPlaylistId, root.contextPlaylistName)
        }
    }

    // ---- Inline nav button ---------------------------------------------------
    component NavPill: Rectangle {
        id: nb
        property string icon: "music"
        property string label: ""
        property bool active: false
        property bool showLabel: true
        signal activated()

        Layout.preferredHeight: 38
        Layout.preferredWidth: nb.showLabel ? (nbRow.implicitWidth + 24) : 38
        radius: 12
        color: nb.active ? Theme.accentSoft : (nbMa.containsMouse ? Theme.bgCardHover : "transparent")
        border.color: nb.active ? Theme.accentMedium : "transparent"
        border.width: 1
        scale: nbMa.pressed ? 0.96 : 1.0
        Behavior on color { ColorAnimation { duration: 130 } }
        Behavior on scale { NumberAnimation { duration: 90 } }

        Row {
            id: nbRow
            anchors.centerIn: parent
            spacing: 7

            AppIcon {
                anchors.verticalCenter: parent.verticalCenter
                name: nb.icon
                size: 15
                color: nb.active ? Theme.accent
                     : (nbMa.containsMouse ? Theme.textPrimary : Theme.textSecondary)
                Behavior on color { ColorAnimation { duration: 130 } }
            }

            Text {
                visible: nb.showLabel
                anchors.verticalCenter: parent.verticalCenter
                text: nb.label
                color: nb.active ? Theme.textPrimary
                     : (nbMa.containsMouse ? Theme.textPrimary : Theme.textSecondary)
                font.pixelSize: 12
                font.bold: nb.active
            }
        }

        MouseArea {
            id: nbMa
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: nb.activated()
        }

        ToolTip.visible: !nb.showLabel && nbMa.containsMouse
        ToolTip.text: nb.label
        ToolTip.delay: 350
    }
}
