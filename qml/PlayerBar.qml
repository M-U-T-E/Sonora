import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

// Unified bottom playback control: artwork + track info, transport, waveform seek,
// favorite, volume, EQ shortcut and the "Up Next" queue button + popup.
Item {
    id: root

    property bool queueOpen: false

    readonly property bool compact: width < 920
    readonly property bool narrow: width < 730
    readonly property bool windowShown: Window.window !== null
                                        && Window.window.visible
                                        && Window.window.visibility !== Window.Minimized
    readonly property real artSize: root.narrow ? 42 : (root.compact ? 48 : 56)
    readonly property real leftWidth: root.narrow
                                        ? Math.min(150, Math.round(root.width * 0.25))
                                        : (root.compact ? 210 : 330)

    signal openVisualizer()
    signal openEqualizer()
    signal toastRequested(string message, string icon)

    implicitHeight: 140

    onQueueOpenChanged: if (queueOpen) Qt.callLater(queuePopup.scrollToTop)

    GlassPanel {
        id: bar
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        anchors.topMargin: 6
        anchors.bottomMargin: 10
        radius: 22
        tint: Theme.bgSidebar
        baseOpacity: 0.52
        opacityRange: 0.42

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 14
            anchors.rightMargin: 12
            anchors.topMargin: 6
            anchors.bottomMargin: 6
            spacing: 12

            // =================================================================
            // TRACK INFO
            // =================================================================
            RowLayout {
                Layout.preferredWidth: root.leftWidth
                Layout.maximumWidth: root.leftWidth
                Layout.fillHeight: true
                spacing: 10

                Item {
                    Layout.preferredWidth: root.artSize
                    Layout.preferredHeight: root.artSize
                    Layout.alignment: Qt.AlignVCenter

                    // Beat-reactive halo
                    Rectangle {
                        anchors.centerIn: parent
                        width: parent.width + 12
                        height: width
                        radius: width / 2
                        color: "transparent"
                        border.color: Theme.accentA(audioEngine.isPlaying ? 0.5 : 0.0)
                        border.width: 1.5
                        scale: audioEngine.isPlaying ? 1.0 + Math.min(0.32, spectrumAnalyzer.beatEnergy * 0.16) : 1.0
                        Behavior on scale { NumberAnimation { duration: 90 } }
                        Behavior on border.color { ColorAnimation { duration: 200 } }
                    }
                    Rectangle {
                        anchors.centerIn: parent
                        width: parent.width + 4
                        height: width
                        radius: width / 2
                        color: "transparent"
                        border.color: Theme.accentA(0.32)
                        border.width: 1
                    }

                    ArtworkImage {
                        id: playerArtwork
                        anchors.fill: parent
                        radius: width / 2
                        circular: true
                        trackId: audioEngine.currentTrackId
                        hasArtwork: audioEngine.currentHasArtwork
                        revision: audioEngine.artworkRevision
                        sourceSize: 160
                        fallbackIcon: "disc"
                        fallbackColor: Theme.accent
                    }

                    MouseArea {
                        id: artMa
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.openVisualizer()
                    }
                    ToolTip.visible: artMa.containsMouse
                    ToolTip.text: "Open visualizer"
                    ToolTip.delay: 450
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 1

                    Item { Layout.fillHeight: true }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 2

                        Text {
                            Layout.fillWidth: true
                            text: audioEngine.currentTitle
                            color: Theme.textPrimary
                            font.pixelSize: root.compact ? 12 : 14
                            font.bold: true
                            elide: Text.ElideRight
                            maximumLineCount: 1
                            horizontalAlignment: Text.AlignLeft
                        }
                        IconButton {
                            visible: audioEngine.currentTrackId > 0
                            diameter: 26
                            iconSize: 14
                            iconName: audioEngine.currentIsFavorite ? "heart-filled" : "heart"
                            iconColorOverride: audioEngine.currentIsFavorite ? Theme.accent : Theme.textSecondary
                            tip: audioEngine.currentIsFavorite ? "Remove from Liked Songs" : "Add to Liked Songs"
                            onClicked: trackModel.toggleFavorite(audioEngine.currentTrackId)
                        }
                        IconButton {
                            id: addToPlaylistBtn
                            visible: audioEngine.currentTrackId > 0
                            diameter: 26
                            iconSize: 14
                            iconName: "plus"
                            active: playlistPopup.opened
                            tip: "Add to playlist"
                            onClicked: {
                                if (playlistPopup.opened) playlistPopup.close()
                                else playlistPopup.open()
                            }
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
                        visible: !root.compact && audioEngine.currentTrackId > 0 && audioEngine.currentAlbum.length > 0
                        text: audioEngine.currentAlbum
                        color: Theme.textMuted
                        font.pixelSize: 10
                        elide: Text.ElideRight
                        maximumLineCount: 1
                        horizontalAlignment: Text.AlignLeft
                    }

                    Item { Layout.fillHeight: true }
                }
            }

            // =================================================================
            // TRANSPORT + SEEK + UP NEXT BUTTON
            // =================================================================
            ColumnLayout {
                Layout.fillWidth: true
                Layout.minimumWidth: 210
                Layout.alignment: Qt.AlignVCenter
                spacing: 3

                // Seek row
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Text {
                        Layout.preferredWidth: 34
                        horizontalAlignment: Text.AlignRight
                        text: audioEngine.formatTime(audioEngine.position)
                        color: Theme.textMuted
                        font.pixelSize: 10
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
                        font.pixelSize: 10
                        font.family: "Consolas"
                    }
                }

                // Transport row
                RowLayout {
                    Layout.alignment: Qt.AlignHCenter
                    spacing: root.narrow ? 4 : 8

                    IconButton {
                        diameter: 32
                        iconSize: 15
                        iconName: "shuffle"
                        active: appSettings.shuffle
                        tip: appSettings.shuffle ? "Shuffle: On" : "Shuffle: Off"
                        onClicked: audioEngine.toggleShuffle()
                    }

                    IconButton {
                        diameter: 36
                        iconSize: 19
                        iconName: "skip-back"
                        tip: "Previous (Ctrl+Left)"
                        onClicked: audioEngine.previous()
                    }

                    // Hero play / pause button
                    Rectangle {
                        id: playBtn
                        Layout.preferredWidth: 46
                        Layout.preferredHeight: 46
                        implicitWidth: 46
                        implicitHeight: 46
                        width: 46
                        height: 46
                        radius: 23
                        gradient: Gradient {
                            GradientStop { position: 0.0; color: Qt.lighter(Theme.accent, 1.14) }
                            GradientStop { position: 1.0; color: Theme.accent }
                        }
                        scale: playMa.pressed ? 0.92 : (playMa.containsMouse ? 1.06 : 1.0)
                        opacity: audioEngine.currentTrackId > 0 ? 1.0 : 0.45
                        Behavior on scale { NumberAnimation { duration: 110; easing.type: Easing.OutCubic } }

                        Rectangle {
                            anchors.centerIn: parent
                            width: parent.width + 12
                            height: width
                            radius: width / 2
                            color: Theme.accentA(audioEngine.isPlaying ? 0.16 : 0.0)
                            visible: audioEngine.isPlaying
                            SequentialAnimation on scale {
                                running: audioEngine.isPlaying && root.visible && root.windowShown
                                loops: Animation.Infinite
                                NumberAnimation { from: 0.9; to: 1.1; duration: 900; easing.type: Easing.InOutSine }
                                NumberAnimation { from: 1.1; to: 0.9; duration: 900; easing.type: Easing.InOutSine }
                            }
                        }

                        AppIcon {
                            anchors.centerIn: parent
                            name: audioEngine.isPlaying ? "pause" : "play"
                            size: 20
                            color: Theme.textOnAccent
                        }

                        MouseArea {
                            id: playMa
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: audioEngine.togglePlayPause()
                        }
                        ToolTip.visible: playMa.containsMouse
                        ToolTip.text: audioEngine.isPlaying ? "Pause (Space)" : "Play (Space)"
                        ToolTip.delay: 400
                    }

                    IconButton {
                        diameter: 36
                        iconSize: 19
                        iconName: "skip-forward"
                        tip: "Next (Ctrl+Right)"
                        onClicked: audioEngine.next()
                    }

                    IconButton {
                        diameter: 32
                        iconSize: 15
                        iconName: appSettings.repeatMode === 2 ? "repeat-1" : "repeat"
                        active: appSettings.repeatMode !== 0
                        tip: appSettings.repeatMode === 0 ? "Repeat: Off"
                             : (appSettings.repeatMode === 1 ? "Repeat: All" : "Repeat: One")
                        onClicked: audioEngine.cycleRepeatMode()
                    }
                }

                // "Up Next" toggle directly beneath the play control
                Rectangle {
                    id: queueBtn
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredHeight: 26
                    Layout.preferredWidth: queueRow.implicitWidth + 24
                    radius: 13
                    color: root.queueOpen ? Theme.accent
                         : (queueMa.containsMouse ? Theme.bgCardHover : Theme.withAlpha(Theme.bgSurface, 0.72))
                    border.color: root.queueOpen ? "transparent"
                                : (audioEngine.upcomingCount > 0 ? Theme.accentMedium : Theme.borderSubtle)
                    border.width: 1
                    scale: queueMa.pressed ? 0.95 : 1.0
                    Behavior on color { ColorAnimation { duration: 130 } }
                    Behavior on scale { NumberAnimation { duration: 90 } }

                    Row {
                        id: queueRow
                        anchors.centerIn: parent
                        spacing: 5

                        AppIcon {
                            anchors.verticalCenter: parent.verticalCenter
                            name: "list-music"
                            size: 12
                            color: root.queueOpen ? Theme.textOnAccent
                                 : (audioEngine.upcomingCount > 0 ? Theme.accent : Theme.textSecondary)
                        }
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: "Up Next"
                            color: root.queueOpen ? Theme.textOnAccent : Theme.textPrimary
                            font.pixelSize: 10
                            font.bold: true
                            font.letterSpacing: 0.4
                        }
                        Rectangle {
                            visible: audioEngine.upcomingCount > 0
                            anchors.verticalCenter: parent.verticalCenter
                            width: Math.max(16, qCount.implicitWidth + 8)
                            height: 16
                            radius: 8
                            color: root.queueOpen ? Theme.withAlpha(Theme.textOnAccent, 0.22) : Theme.accentSoft
                            Text {
                                id: qCount
                                anchors.centerIn: parent
                                text: audioEngine.upcomingCount > 99 ? "99+" : audioEngine.upcomingCount
                                color: root.queueOpen ? Theme.textOnAccent : Theme.accent
                                font.pixelSize: 9
                                font.bold: true
                            }
                        }
                        AppIcon {
                            anchors.verticalCenter: parent.verticalCenter
                            name: "chevron-down"
                            size: 11
                            color: root.queueOpen ? Theme.textOnAccent : Theme.textSecondary
                            rotation: root.queueOpen ? 180 : 0
                            Behavior on rotation { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
                        }
                    }

                    MouseArea {
                        id: queueMa
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.queueOpen = !root.queueOpen
                    }
                    ToolTip.visible: queueMa.containsMouse && !root.queueOpen
                    ToolTip.text: "Show the upcoming music list"
                    ToolTip.delay: 450
                }
            }

            // =================================================================
            // EQ SHORTCUT + VOLUME
            // =================================================================
            RowLayout {
                Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                spacing: 8

                Rectangle {
                    id: eqBtn
                    visible: !root.narrow
                    implicitWidth: eqRow.implicitWidth + 20
                    implicitHeight: 32
                    Layout.preferredWidth: implicitWidth
                    Layout.preferredHeight: implicitHeight
                    radius: 16
                    color: equalizer.enabled
                           ? Theme.accentSoft
                           : (eqMa.containsMouse ? Theme.bgCardHover : Theme.withAlpha(Theme.bgSurface, 0.65))
                    border.color: equalizer.enabled ? Theme.accentMedium : Theme.borderSubtle
                    border.width: 1
                    Behavior on color { ColorAnimation { duration: 130 } }

                    Row {
                        id: eqRow
                        anchors.centerIn: parent
                        spacing: 6

                        AppIcon {
                            anchors.verticalCenter: parent.verticalCenter
                            name: "sliders"
                            size: 13
                            color: equalizer.enabled ? Theme.accent : Theme.textSecondary
                        }
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: "EQ"
                            color: equalizer.enabled ? Theme.textPrimary : Theme.textSecondary
                            font.pixelSize: 10
                            font.bold: true
                            font.letterSpacing: 0.6
                        }
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            visible: !root.compact
                            text: equalizer.enabled ? equalizer.presetName : "Off"
                            color: equalizer.enabled ? Theme.accent : Theme.textMuted
                            font.pixelSize: 10
                            font.bold: true
                            elide: Text.ElideRight
                            width: Math.min(implicitWidth, 92)
                        }
                    }

                    MouseArea {
                        id: eqMa
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.openEqualizer()
                    }
                    ToolTip.visible: eqMa.containsMouse
                    ToolTip.text: "Equalizer · " + equalizer.presetName + (equalizer.enabled ? " (active)" : " (bypassed)")
                    ToolTip.delay: 450
                }

                IconButton {
                    visible: root.narrow
                    diameter: 32
                    iconSize: 15
                    iconName: "sliders"
                    active: equalizer.enabled
                    tip: "Equalizer"
                    onClicked: root.openEqualizer()
                }

                StylizedVolumeBar {
                    visible: !root.narrow
                    value: appSettings.volume
                    muted: audioEngine.muted
                    compact: root.compact
                    sliderWidth: root.compact ? 64 : 100
                    onVolumeRequested: (v) => appSettings.volume = v
                    onMuteToggled: audioEngine.muted = !audioEngine.muted
                }

                IconButton {
                    visible: root.narrow
                    diameter: 32
                    iconSize: 16
                    iconName: (audioEngine.muted || appSettings.volume <= 0.001) ? "volume-x"
                              : (appSettings.volume < 0.5 ? "volume-1" : "volume-2")
                    tip: audioEngine.muted ? "Unmute (M)" : "Mute (M)"
                    onClicked: audioEngine.muted = !audioEngine.muted
                }
            }
        }
    }

    // =========================================================================
    // ADD TO PLAYLIST POPUP (floats above the playback bar)
    // =========================================================================
    function addCurrentTrackToNewPlaylist() {
        var name = newPlaylistName.text.trim()
        if (name.length === 0) {
            newPlaylistName.forceActiveFocus()
            return
        }
        var id = playlistModel.createPlaylist(name)
        if (id > 0) {
            playlistModel.addTrackToPlaylist(id, audioEngine.currentTrackId)
            newPlaylistName.text = ""
            playlistPopup.close()
            root.toastRequested("Added to " + name, "check")
        } else {
            root.toastRequested("A playlist with that name already exists", "x")
        }
    }

    Popup {
        id: playlistPopup
        parent: root
        padding: 6
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        width: 248
        x: {
            var p = addToPlaylistBtn.mapToItem(root, addToPlaylistBtn.width / 2, 0)
            return Math.max(12, Math.min(root.width - width - 12, p.x - width / 2))
        }
        y: -(height + 8)

        background: Rectangle {
            color: Theme.bgElevated
            radius: Theme.radiusSm
            border.color: Theme.borderStrong
            border.width: 1
        }

        contentItem: Column {
            width: 236
            spacing: 0

            Item {
                width: parent.width
                height: 26
                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    text: "ADD TO PLAYLIST"
                    color: Theme.textMuted
                    font.pixelSize: 9
                    font.bold: true
                    font.letterSpacing: 1.4
                }
            }

            Item {
                id: playlistHost
                width: parent.width
                height: playlistModel.count > 0 ? Math.min(playlistList.contentHeight, 196) : 0

                ListView {
                    id: playlistList
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    anchors.right: parent.right
                    anchors.rightMargin: 14
                    visible: playlistModel.count > 0
                    model: playlistModel
                    clip: true
                    spacing: 0
                    boundsBehavior: Flickable.StopAtBounds

                    delegate: Rectangle {
                        id: playlistRow
                        required property int playlistId
                        required property string name
                        width: playlistList.width
                        height: 34
                        radius: 8
                        color: rowMa.containsMouse ? Theme.bgCardHover : "transparent"

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            spacing: 9

                            AppIcon {
                                name: "plus"
                                size: 14
                                color: rowMa.containsMouse ? Theme.accent : Theme.textSecondary
                            }
                            Text {
                                Layout.fillWidth: true
                                text: playlistRow.name
                                color: Theme.textPrimary
                                font.pixelSize: 12
                                elide: Text.ElideRight
                                horizontalAlignment: Text.AlignLeft
                            }
                        }

                        MouseArea {
                            id: rowMa
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                var added = playlistModel.addTrackToPlaylist(playlistRow.playlistId, audioEngine.currentTrackId)
                                playlistPopup.close()
                                if (added) root.toastRequested("Added to " + playlistRow.name, "check")
                                else root.toastRequested("Already in " + playlistRow.name, "list-music")
                            }
                        }
                    }
                }

                StylizedScrollBar {
                    flickable: playlistList
                    anchors.top: playlistList.top
                    anchors.bottom: playlistList.bottom
                    anchors.right: parent.right
                }

                MiddleClickScroller {
                    id: playlistScroller
                    flickable: playlistList
                    anchors.fill: playlistList
                }
            }

            Rectangle {
                visible: playlistModel.count === 0
                width: parent.width
                height: visible ? 32 : 0
                radius: 8
                color: "transparent"
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 10
                    spacing: 9
                    AppIcon {
                        name: "list-music"
                        size: 14
                        color: Theme.textMuted
                    }
                    Text {
                        Layout.fillWidth: true
                        text: "No playlists yet"
                        color: Theme.textMuted
                        font.pixelSize: 11
                    }
                }
            }

            Item {
                width: parent.width
                height: 11
                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    height: 1
                    color: Theme.borderSubtle
                }
            }

            Rectangle {
                width: parent.width
                height: 38
                radius: 9
                color: Theme.withAlpha(Theme.bgSurface, 0.85)
                border.color: newPlaylistName.activeFocus ? Theme.accentMedium : Theme.borderSubtle
                border.width: 1

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 4
                    spacing: 6

                    AppIcon {
                        name: "list-music"
                        size: 14
                        color: Theme.textSecondary
                    }

                    TextField {
                        id: newPlaylistName
                        Layout.fillWidth: true
                        background: null
                        padding: 0
                        color: Theme.textPrimary
                        placeholderText: "New playlist..."
                        placeholderTextColor: Theme.textMuted
                        font.pixelSize: 12
                        selectByMouse: true
                        selectionColor: Theme.accent
                        selectedTextColor: Theme.textOnAccent
                        onAccepted: root.addCurrentTrackToNewPlaylist()
                        Keys.onEscapePressed: playlistPopup.close()
                    }

                    Rectangle {
                        Layout.preferredWidth: 26
                        Layout.preferredHeight: 26
                        radius: 13
                        color: addNewMa.containsMouse ? Theme.accent : Theme.accentSoft

                        AppIcon {
                            anchors.centerIn: parent
                            name: "plus"
                            size: 13
                            color: addNewMa.containsMouse ? Theme.textOnAccent : Theme.accent
                        }

                        MouseArea {
                            id: addNewMa
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.addCurrentTrackToNewPlaylist()
                        }
                    }
                }
            }
        }

        onAboutToShow: {
            newPlaylistName.text = ""
            playlistList.positionViewAtBeginning()
        }
        onAboutToHide: playlistScroller.cancel()
    }

    // =========================================================================
    // UP NEXT POPUP (floats above the playback bar)
    // =========================================================================
    QueuePanel {
        id: queuePopup
        z: 60
        visible: opacity > 0.001
        opacity: root.queueOpen ? 1.0 : 0.0
        Behavior on opacity { NumberAnimation { duration: 150; easing.type: Easing.OutCubic } }
        width: Math.min(420, root.width - 24)
        height: {
            var winH = Window.window ? Window.window.height : 820
            var avail = winH - 38 - 62 - root.height - 14
            return Math.max(160, Math.min(480, Math.min(avail, queuePopup.contentHeight)))
        }
        x: {
            var p = queueBtn.mapToItem(root, queueBtn.width / 2, 0)
            return Math.max(12, Math.min(root.width - width - 12, p.x - width / 2))
        }
        y: -(height + 2)

        onCloseRequested: root.queueOpen = false
        onClearRequested: audioEngine.clearUpcomingQueue()
        onJumpRequested: (orderIndex) => {
            root.queueOpen = false
            audioEngine.jumpToQueuePosition(orderIndex)
        }
        onRemoveRequested: (orderIndex) => audioEngine.removeFromQueue(orderIndex)
    }
}
