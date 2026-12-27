import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

// Compact frameless-friendly mini player. Switches between a horizontal strip
// (wide & short) and a centred vertical card (tall windows) so it always looks
// intentional no matter how the window is resized.
Item {
    id: root

    property bool pinned: false

    signal togglePin()
    signal expandRequested()
    signal closeRequested()

    readonly property bool tall: root.height > root.width * 0.92 || root.height > 520
    readonly property bool tiny: root.height < 180

    readonly property real wideArtSide: Math.max(46, Math.min(root.height - 82, root.width * 0.32, 128))
    readonly property real tallArtSide: Math.max(72, Math.min(root.width - 64,
                                                              root.height >= 560 ? root.height * 0.34 : root.height * 0.27,
                                                              300))

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: Theme.bgWindow }
            GradientStop { position: 1.0; color: Theme.bgSidebar }
        }
    }

    AmbientBackground {
        anchors.fill: parent
        opacity: 0.85
    }

    // Drag anywhere on the background; double-click to restore the full player.
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton
        onPressed: (mouse) => {
            if (Window.window) Window.window.startSystemMove()
        }
        onDoubleClicked: root.expandRequested()
    }

    // ---- Window buttons (top-right) ------------------------------------------
    Row {
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.topMargin: 8
        anchors.rightMargin: 8
        spacing: 2
        z: 10

        IconButton {
            diameter: 28
            iconSize: 14
            iconName: "pin"
            active: root.pinned
            tip: root.pinned ? "Unpin from top" : "Always on top"
            onClicked: root.togglePin()
        }
        IconButton {
            diameter: 28
            iconSize: 14
            iconName: "maximize-2"
            tip: "Restore full player"
            onClicked: root.expandRequested()
        }
        IconButton {
            diameter: 28
            iconSize: 14
            iconName: "x"
            tip: "Close to tray"
            onClicked: root.closeRequested()
        }
    }

    // =========================================================================
    // TALL LAYOUT — centred vertical card
    // =========================================================================
    Item {
        id: tallWrap
        visible: root.tall
        anchors.fill: parent
        anchors.topMargin: 40
        anchors.bottomMargin: 22

        ColumnLayout {
            anchors.centerIn: parent
            width: Math.min(root.width - 40, 400)
            spacing: 10

            // Album art with beat halo
            Item {
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: root.tallArtSide
                Layout.preferredHeight: root.tallArtSide

                Rectangle {
                    anchors.centerIn: parent
                    width: parent.width + 14
                    height: width
                    radius: width / 2
                    color: "transparent"
                    border.color: Theme.accentA(audioEngine.isPlaying ? 0.5 : 0.0)
                    border.width: 1.5
                    scale: audioEngine.isPlaying ? 1.0 + Math.min(0.3, spectrumAnalyzer.beatEnergy * 0.15) : 1.0
                    Behavior on scale { NumberAnimation { duration: 90 } }
                    Behavior on border.color { ColorAnimation { duration: 200 } }
                }

                ArtworkImage {
                    anchors.fill: parent
                    radius: Math.min(34, root.tallArtSide * 0.2)
                    trackId: audioEngine.currentTrackId
                    hasArtwork: audioEngine.currentHasArtwork
                    revision: audioEngine.artworkRevision
                    sourceSize: 512
                    fallbackIcon: "disc"
                    fallbackColor: Theme.accent

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onDoubleClicked: root.expandRequested()
                    }
                }
            }

            // Title / artist / album + favorite
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 54

                ColumnLayout {
                    anchors.centerIn: parent
                    width: parent.width - 38
                    spacing: 2

                    Text {
                        Layout.fillWidth: true
                        text: audioEngine.currentTitle
                        color: Theme.textPrimary
                        font.pixelSize: root.height >= 560 ? 18 : 15
                        font.bold: true
                        elide: Text.ElideRight
                        horizontalAlignment: Text.AlignHCenter
                    }
                    Text {
                        Layout.fillWidth: true
                        text: audioEngine.currentArtist
                        color: Theme.textSecondary
                        font.pixelSize: 12
                        elide: Text.ElideRight
                        horizontalAlignment: Text.AlignHCenter
                    }
                    Text {
                        Layout.fillWidth: true
                        visible: audioEngine.currentTrackId > 0 && audioEngine.currentAlbum.length > 0
                        text: audioEngine.currentAlbum
                        color: Theme.textMuted
                        font.pixelSize: 10
                        elide: Text.ElideRight
                        horizontalAlignment: Text.AlignHCenter
                    }
                }

                IconButton {
                    visible: audioEngine.currentTrackId > 0
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    diameter: 30
                    iconSize: 15
                    iconName: audioEngine.currentIsFavorite ? "heart-filled" : "heart"
                    iconColorOverride: audioEngine.currentIsFavorite ? Theme.accent : Theme.textSecondary
                    tip: audioEngine.currentIsFavorite ? "Remove from Liked Songs" : "Add to Liked Songs"
                    onClicked: trackModel.toggleFavorite(audioEngine.currentTrackId)
                }
            }

            // Seek
            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Text {
                    Layout.preferredWidth: 34
                    horizontalAlignment: Text.AlignRight
                    text: audioEngine.formatTime(audioEngine.position)
                    color: Theme.textMuted
                    font.pixelSize: 9
                    font.family: "Consolas"
                }
                StylizedSeekBar {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 24
                    compact: true
                    position: audioEngine.position
                    duration: audioEngine.duration
                    seed: audioEngine.currentTrackId
                    waveform: waveformAnalyzer.peaks
                    onSeekRequested: (ms) => audioEngine.seek(ms)
                }
                Text {
                    Layout.preferredWidth: 34
                    text: audioEngine.duration > 0 ? audioEngine.formatTime(audioEngine.duration) : "--:--"
                    color: Theme.textMuted
                    font.pixelSize: 9
                    font.family: "Consolas"
                }
            }

            // Transport
            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                spacing: 14

                IconButton {
                    diameter: 30
                    iconSize: 14
                    iconName: "shuffle"
                    active: appSettings.shuffle
                    tip: appSettings.shuffle ? "Shuffle: On" : "Shuffle: Off"
                    onClicked: audioEngine.toggleShuffle()
                }
                IconButton {
                    diameter: 36
                    iconSize: 19
                    iconName: "skip-back"
                    tip: "Previous"
                    onClicked: audioEngine.previous()
                }

                Rectangle {
                    Layout.preferredWidth: 50
                    Layout.preferredHeight: 50
                    implicitWidth: 50
                    implicitHeight: 50
                    width: 50
                    height: 50
                    radius: 25
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: Qt.lighter(Theme.accent, 1.14) }
                        GradientStop { position: 1.0; color: Theme.accent }
                    }
                    opacity: audioEngine.currentTrackId > 0 ? 1.0 : 0.45
                    scale: tallPlayMa.pressed ? 0.9 : (tallPlayMa.containsMouse ? 1.06 : 1.0)
                    Behavior on scale { NumberAnimation { duration: 110 } }

                    AppIcon {
                        anchors.centerIn: parent
                        name: audioEngine.isPlaying ? "pause" : "play"
                        size: 21
                        color: Theme.textOnAccent
                    }
                    MouseArea {
                        id: tallPlayMa
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: audioEngine.togglePlayPause()
                    }
                }

                IconButton {
                    diameter: 36
                    iconSize: 19
                    iconName: "skip-forward"
                    tip: "Next"
                    onClicked: audioEngine.next()
                }
                IconButton {
                    diameter: 30
                    iconSize: 14
                    iconName: appSettings.repeatMode === 2 ? "repeat-1" : "repeat"
                    active: appSettings.repeatMode !== 0
                    tip: appSettings.repeatMode === 0 ? "Repeat: Off"
                         : (appSettings.repeatMode === 1 ? "Repeat: All" : "Repeat: One")
                    onClicked: audioEngine.cycleRepeatMode()
                }
            }

            // Volume
            StylizedVolumeBar {
                Layout.alignment: Qt.AlignHCenter
                value: appSettings.volume
                muted: audioEngine.muted
                sliderWidth: Math.min(180, Math.max(90, root.width * 0.34))
                onVolumeRequested: (v) => appSettings.volume = v
                onMuteToggled: audioEngine.muted = !audioEngine.muted
            }
        }
    }

    // =========================================================================
    // WIDE LAYOUT — horizontal strip
    // =========================================================================
    Item {
        id: wideWrap
        visible: !root.tall
        anchors.fill: parent
        anchors.topMargin: 34
        anchors.bottomMargin: 22

        RowLayout {
            anchors.centerIn: parent
            width: Math.min(root.width - 28, 660)
            height: Math.min(root.height - 56, 136)
            spacing: 12

            // Album art
            Item {
                Layout.preferredWidth: root.wideArtSide
                Layout.preferredHeight: root.wideArtSide
                Layout.alignment: Qt.AlignVCenter

                Rectangle {
                    anchors.centerIn: parent
                    width: parent.width + 10
                    height: width
                    radius: width / 2
                    color: "transparent"
                    border.color: Theme.accentA(audioEngine.isPlaying ? 0.45 : 0.0)
                    border.width: 1.5
                    scale: audioEngine.isPlaying ? 1.0 + Math.min(0.3, spectrumAnalyzer.beatEnergy * 0.15) : 1.0
                    Behavior on scale { NumberAnimation { duration: 90 } }
                }

                ArtworkImage {
                    anchors.fill: parent
                    radius: Math.min(22, root.wideArtSide * 0.22)
                    trackId: audioEngine.currentTrackId
                    hasArtwork: audioEngine.currentHasArtwork
                    revision: audioEngine.artworkRevision
                    sourceSize: 320
                    fallbackIcon: "disc"
                    fallbackColor: Theme.accent

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onDoubleClicked: root.expandRequested()
                    }
                }
            }

            // Info + controls
            ColumnLayout {
                id: infoCol
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 2

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    Text {
                        Layout.fillWidth: true
                        text: audioEngine.currentTitle
                        color: Theme.textPrimary
                        font.pixelSize: root.tiny ? 12 : 14
                        font.bold: true
                        elide: Text.ElideRight
                        maximumLineCount: 1
                        horizontalAlignment: Text.AlignLeft
                    }
                    IconButton {
                        visible: audioEngine.currentTrackId > 0
                        diameter: 26
                        iconSize: 13
                        iconName: audioEngine.currentIsFavorite ? "heart-filled" : "heart"
                        iconColorOverride: audioEngine.currentIsFavorite ? Theme.accent : Theme.textSecondary
                        tip: audioEngine.currentIsFavorite ? "Remove from Liked Songs" : "Add to Liked Songs"
                        onClicked: trackModel.toggleFavorite(audioEngine.currentTrackId)
                    }
                }

                Text {
                    Layout.fillWidth: true
                    text: audioEngine.currentArtist
                    color: Theme.textSecondary
                    font.pixelSize: 11
                    elide: Text.ElideRight
                    maximumLineCount: 1
                    horizontalAlignment: Text.AlignLeft
                }

                Text {
                    Layout.fillWidth: true
                    visible: !root.tiny && root.height >= 190
                             && audioEngine.currentTrackId > 0 && audioEngine.currentAlbum.length > 0
                    text: audioEngine.currentAlbum
                    color: Theme.textMuted
                    font.pixelSize: 10
                    elide: Text.ElideRight
                    maximumLineCount: 1
                    horizontalAlignment: Text.AlignLeft
                }

                Item { Layout.fillHeight: true }

                StylizedSeekBar {
                    Layout.fillWidth: true
                    Layout.preferredHeight: root.tiny ? 20 : 22
                    compact: true
                    position: audioEngine.position
                    duration: audioEngine.duration
                    seed: audioEngine.currentTrackId
                    waveform: waveformAnalyzer.peaks
                    onSeekRequested: (ms) => audioEngine.seek(ms)
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 4

                    Text {
                        text: audioEngine.formatTime(audioEngine.position)
                              + " / "
                              + (audioEngine.duration > 0 ? audioEngine.formatTime(audioEngine.duration) : "--:--")
                        color: Theme.textMuted
                        font.pixelSize: 9
                        font.family: "Consolas"
                    }

                    Item { Layout.fillWidth: true }

                    IconButton {
                        diameter: root.tiny ? 26 : 30
                        iconSize: root.tiny ? 14 : 16
                        iconName: "skip-back"
                        tip: "Previous"
                        onClicked: audioEngine.previous()
                    }

                    Rectangle {
                        readonly property int side: root.tiny ? 32 : 38
                        Layout.preferredWidth: side
                        Layout.preferredHeight: side
                        implicitWidth: side
                        implicitHeight: side
                        width: side
                        height: side
                        radius: side / 2
                        gradient: Gradient {
                            GradientStop { position: 0.0; color: Qt.lighter(Theme.accent, 1.14) }
                            GradientStop { position: 1.0; color: Theme.accent }
                        }
                        opacity: audioEngine.currentTrackId > 0 ? 1.0 : 0.45
                        scale: widePlayMa.pressed ? 0.9 : (widePlayMa.containsMouse ? 1.06 : 1.0)
                        Behavior on scale { NumberAnimation { duration: 110 } }

                        AppIcon {
                            anchors.centerIn: parent
                            name: audioEngine.isPlaying ? "pause" : "play"
                            size: root.tiny ? 15 : 17
                            color: Theme.textOnAccent
                        }
                        MouseArea {
                            id: widePlayMa
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: audioEngine.togglePlayPause()
                        }
                    }

                    IconButton {
                        diameter: root.tiny ? 26 : 30
                        iconSize: root.tiny ? 14 : 16
                        iconName: "skip-forward"
                        tip: "Next"
                        onClicked: audioEngine.next()
                    }

                    Item { Layout.fillWidth: true }

                    StylizedVolumeBar {
                        visible: !root.tiny && root.width >= 520
                        value: appSettings.volume
                        muted: audioEngine.muted
                        compact: true
                        sliderWidth: 60
                        onVolumeRequested: (v) => appSettings.volume = v
                        onMuteToggled: audioEngine.muted = !audioEngine.muted
                    }
                    IconButton {
                        visible: root.tiny || root.width < 520
                        diameter: 28
                        iconSize: 14
                        iconName: (audioEngine.muted || appSettings.volume <= 0.001) ? "volume-x"
                                  : (appSettings.volume < 0.5 ? "volume-1" : "volume-2")
                        tip: audioEngine.muted ? "Unmute (M)" : "Mute (M)"
                        onClicked: audioEngine.muted = !audioEngine.muted
                    }
                }
            }
        }
    }

    // Slim spectrum ribbon along the bottom edge
    VisualizerCanvas {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        anchors.bottomMargin: 6
        height: 14
        compact: true
        mode: appSettings.visualizerMode
        drawBackground: false
        opacity: 0.9
    }
}
