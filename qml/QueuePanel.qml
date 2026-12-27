import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

// Floating "Up Next" panel: the currently playing track plus the upcoming queue.
GlassPanel {
    id: panel

    readonly property bool windowShown: Window.window !== null
                                        && Window.window.visible
                                        && Window.window.visibility !== Window.Minimized

    readonly property int cursor: audioEngine.queueCursor
    readonly property bool hasCurrent: audioEngine.currentTrackId > 0
    readonly property int upcomingCount: audioEngine.upcomingCount
    // Natural height needed to show the header, current card and all upcoming
    // rows without empty space; PlayerBar clamps it to the space available.
    readonly property real contentHeight: 28 + 30
                                           + (hasCurrent ? 10 + 56 : 0)
                                           + 10 + Math.max(70, upcomingCount * 52 - 4)

    signal closeRequested()
    signal jumpRequested(int orderIndex)
    signal removeRequested(int orderIndex)
    signal clearRequested()

    tint: Theme.bgElevated
    baseOpacity: 0.78
    opacityRange: 0.22
    radius: Theme.radiusLg
    glow: true

    function scrollToTop() {
        queueList.positionViewAtBeginning()
    }

    Connections {
        target: audioEngine
        function onQueueChanged() { if (panel.visible) Qt.callLater(panel.scrollToTop) }
        function onCurrentTrackChanged() { if (panel.visible) Qt.callLater(panel.scrollToTop) }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 14
        spacing: 10

        // ---- Header ----------------------------------------------------------
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Rectangle {
                Layout.preferredWidth: 30
                Layout.preferredHeight: 30
                implicitWidth: 30
                implicitHeight: 30
                radius: 10
                color: Theme.accentSoft
                border.color: Theme.accentMedium
                border.width: 1
                AppIcon {
                    anchors.centerIn: parent
                    name: "list-music"
                    size: 15
                    color: Theme.accent
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Text {
                    text: "UP NEXT"
                    color: Theme.textPrimary
                    font.pixelSize: 11
                    font.bold: true
                    font.letterSpacing: 1.6
                }
                Text {
                    text: panel.upcomingCount === 0
                          ? "Queue is clear"
                          : (panel.upcomingCount === 1 ? "1 track coming up" : panel.upcomingCount + " tracks coming up")
                    color: Theme.textMuted
                    font.pixelSize: 10
                }
            }

            PillButton {
                visible: panel.upcomingCount > 0
                text: "Clear"
                variant: "ghost"
                compact: true
                fontSize: 10
                onClicked: panel.clearRequested()
            }

            IconButton {
                diameter: 28
                iconSize: 14
                iconName: "x"
                tip: "Close queue"
                onClicked: panel.closeRequested()
            }
        }

        // ---- Now playing card -------------------------------------------------
        Rectangle {
            Layout.fillWidth: true
            visible: panel.hasCurrent
            Layout.preferredHeight: 56
            radius: 14
            color: Theme.accentSoft
            border.color: Theme.accentMedium
            border.width: 1

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 8
                anchors.rightMargin: 10
                spacing: 10

                ArtworkImage {
                    Layout.preferredWidth: 38
                    Layout.preferredHeight: 38
                    radius: 11
                    trackId: audioEngine.currentTrackId
                    hasArtwork: audioEngine.currentHasArtwork
                    revision: audioEngine.artworkRevision
                    sourceSize: 112
                    fallbackIcon: "disc"
                    fallbackColor: Theme.accent
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 1
                    Text {
                        Layout.fillWidth: true
                        text: audioEngine.currentTitle
                        color: Theme.textPrimary
                        font.pixelSize: 12
                        font.bold: true
                        elide: Text.ElideRight
                        horizontalAlignment: Text.AlignLeft
                    }
                    Text {
                        Layout.fillWidth: true
                        text: audioEngine.currentArtist
                        color: Theme.textSecondary
                        font.pixelSize: 10
                        elide: Text.ElideRight
                        horizontalAlignment: Text.AlignLeft
                    }
                }

                // Animated playing indicator
                Row {
                    spacing: 2.5
                    visible: audioEngine.isPlaying
                    Repeater {
                        model: 3
                        Item {
                            width: 3
                            height: 12
                            Rectangle {
                                anchors.bottom: parent.bottom
                                width: 3
                                radius: 1.5
                                color: Theme.accent
                                height: 5
                                SequentialAnimation on height {
                                    running: audioEngine.isPlaying && panel.visible && panel.windowShown
                                    loops: Animation.Infinite
                                    NumberAnimation { from: 4; to: 12; duration: 320 + index * 110; easing.type: Easing.InOutSine }
                                    NumberAnimation { from: 12; to: 4; duration: 320 + index * 110; easing.type: Easing.InOutSine }
                                }
                            }
                        }
                    }
                }

                Text {
                    visible: panel.hasCurrent
                    text: audioEngine.formatTime(audioEngine.duration)
                    color: Theme.textMuted
                    font.pixelSize: 10
                    font.family: "Consolas"
                }
            }
        }

        // ---- Upcoming list -----------------------------------------------------
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 70

            ListView {
                id: queueList
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                anchors.right: parent.right
                anchors.rightMargin: 14
                clip: true
                spacing: 4
                reuseItems: true
                model: audioEngine.upcomingModel
                boundsBehavior: Flickable.StopAtBounds

                delegate: Rectangle {
                    id: qRow
                    readonly property bool hovered: rowHover.hovered
                    width: queueList.width
                    height: 48
                    radius: 12
                    color: hovered ? Theme.bgCardHover : "transparent"
                    Behavior on color { ColorAnimation { duration: 120 } }

                    HoverHandler { id: rowHover }

                    ArtworkImage {
                        id: qArt
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.left: parent.left
                        anchors.leftMargin: 6
                        width: 34
                        height: 34
                        radius: 10
                        trackId: model.trackId
                        hasArtwork: model.hasArtwork === true
                        revision: audioEngine.artworkRevision
                        sourceSize: 96
                        fallbackIcon: "music"
                        fallbackColor: Theme.textMuted
                    }

                    Column {
                        anchors.left: qArt.right
                        anchors.leftMargin: 10
                        anchors.right: qRemove.left
                        anchors.rightMargin: 4
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 1

                        Text {
                            width: parent.width
                            text: model.title
                            color: Theme.textPrimary
                            font.pixelSize: 12
                            font.bold: true
                            elide: Text.ElideRight
                            horizontalAlignment: Text.AlignLeft
                        }
                        Text {
                            width: parent.width
                            text: model.artist
                            color: Theme.textMuted
                            font.pixelSize: 10
                            elide: Text.ElideRight
                            horizontalAlignment: Text.AlignLeft
                        }
                    }

                    Text {
                        anchors.right: qRemove.left
                        anchors.rightMargin: 4
                        anchors.verticalCenter: parent.verticalCenter
                        visible: !qRow.hovered
                        text: model.durationText
                        color: Theme.textMuted
                        font.pixelSize: 10
                        font.family: "Consolas"
                    }

                    IconButton {
                        id: qRemove
                        anchors.right: parent.right
                        anchors.rightMargin: 4
                        anchors.verticalCenter: parent.verticalCenter
                        diameter: 26
                        iconSize: 12
                        iconName: "x"
                        tip: "Remove from queue"
                        opacity: qRow.hovered ? 1.0 : 0.0
                        onClicked: panel.removeRequested(model.orderIndex)
                    }

                    MouseArea {
                        id: qMa
                        anchors.fill: parent
                        anchors.rightMargin: 32
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: panel.jumpRequested(model.orderIndex)
                    }
                }
            }

            StylizedScrollBar {
                flickable: queueList
                anchors.top: queueList.top
                anchors.bottom: queueList.bottom
                anchors.right: parent.right
            }

            MiddleClickScroller {
                flickable: queueList
                anchors.fill: parent
            }

            // Empty state
            Column {
                anchors.centerIn: parent
                spacing: 6
                visible: panel.upcomingCount === 0

                AppIcon {
                    anchors.horizontalCenter: parent.horizontalCenter
                    name: "list-music"
                    size: 26
                    color: Theme.textMuted
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: panel.hasCurrent ? "Nothing queued up next" : "Your queue is empty"
                    color: Theme.textSecondary
                    font.pixelSize: 12
                    font.bold: true
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: "Play a track or use “Add to queue” from the library"
                    color: Theme.textMuted
                    font.pixelSize: 10
                }
            }
        }
    }
}
