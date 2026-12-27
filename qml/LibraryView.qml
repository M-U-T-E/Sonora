import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

// Center-stage library: hero header, search, sort pills and the animated track list.
Item {
    id: view

    readonly property bool windowShown: Window.window !== null
                                        && Window.window.visible
                                        && Window.window.visibility !== Window.Minimized

    readonly property bool dense: appSettings.density === "compact"
    readonly property int rowHeight: dense ? 46 : 58
    readonly property int artSize: rowHeight - 20
    readonly property bool listWide: trackList.width > 580
    readonly property var sortTabs: {
        var arr = [
            { key: "title", label: "Title" },
            { key: "artist", label: "Artist" },
            { key: "album", label: "Album" },
            { key: "duration", label: "Length" }
        ]
        if (trackModel.currentMode === "playlist")
            arr.push({ key: "default", label: "Custom" })
        else
            arr.push({ key: "recent", label: "Recent" })
        return arr
    }

    property int ctxTrackId: -1
    property int ctxRow: -1

    signal toastRequested(string message, string icon)
    signal navigateRequested(string section)
    signal trackDetailsRequested(int trackId)

    function focusSearch() {
        searchInput.forceActiveFocus()
        searchInput.selectAll()
    }

    function formatTotal(ms) {
        if (ms <= 0) return ""
        var totalMin = Math.floor(ms / 60000)
        var h = Math.floor(totalMin / 60)
        var m = totalMin % 60
        if (h > 0) return h + "h " + m + "m"
        return Math.max(1, m) + " min"
    }

    function openTrackMenu(trackId, rowIndex, source) {
        ctxTrackId = trackId
        ctxRow = rowIndex
        var p = source.mapToItem(view, source.width, source.height + 6)
        var menuW = Math.max(232, trackMenu.implicitWidth)
        var menuH = Math.max(120, trackMenu.implicitHeight)
        trackMenu.x = Math.max(8, Math.min(p.x - menuW, view.width - menuW - 8))
        trackMenu.y = Math.max(8, Math.min(p.y, view.height - menuH - 8))
        trackMenu.open()
    }

    Connections {
        target: trackModel
        function onFilterChanged() { trackList.positionViewAtBeginning() }
    }

    function pickAndAddFolder() {
        var folder = nativeDialogs.pickFolder("Choose a music folder")
        if (folder.toString().length > 0) {
            libraryScanner.addFolderFromUrl(folder)
            view.toastRequested("Scanning folder…", "folder")
        }
    }

    function pickAndImportFiles() {
        var files = nativeDialogs.pickAudioFiles("Import audio files")
        if (files.length > 0) {
            var first = libraryScanner.importDroppedUrls(files)
            if (first > 0) {
                audioEngine.playTrackById(first)
                view.toastRequested("Imported and playing", "upload")
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 22
        anchors.rightMargin: 22
        anchors.topMargin: 16
        anchors.bottomMargin: 8
        spacing: 12

        // ---- Hero header ---------------------------------------------------
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2

                Row {
                    spacing: 8
                    Rectangle {
                        width: 3
                        height: 11
                        radius: 1.5
                        color: Theme.accent
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    Text {
                        text: trackModel.currentMode === "playlist" ? "PLAYLIST"
                              : trackModel.currentMode === "favorites" ? "COLLECTION"
                              : trackModel.currentMode === "recent" ? "HISTORY" : "LIBRARY"
                        color: Theme.accent
                        font.pixelSize: 10
                        font.bold: true
                        font.letterSpacing: 1.8
                    }
                }

                Text {
                    Layout.fillWidth: true
                    text: trackModel.currentHeading
                    color: Theme.textPrimary
                    font.pixelSize: 28
                    font.bold: true
                    elide: Text.ElideRight
                    horizontalAlignment: Text.AlignLeft
                }

                Text {
                    text: trackModel.count + (trackModel.count === 1 ? " track" : " tracks")
                          + (trackModel.totalDurationMs > 0 ? "   ·   " + view.formatTotal(trackModel.totalDurationMs) : "")
                    color: Theme.textSecondary
                    font.pixelSize: 12
                }
            }

            RowLayout {
                spacing: 8
                PillButton {
                    text: "Play All"
                    icon: "play"
                    variant: "primary"
                    enabled: trackModel.count > 0
                    onClicked: audioEngine.playTrackFromModel(trackModel, 0)
                }
                PillButton {
                    text: "Shuffle"
                    icon: "shuffle"
                    enabled: trackModel.count > 0
                    onClicked: audioEngine.playAllShuffled(trackModel)
                }
                IconButton {
                    diameter: 36
                    variant: "solid"
                    iconName: "folder"
                    tip: "Add music folder"
                    onClicked: view.pickAndAddFolder()
                }
                IconButton {
                    diameter: 36
                    variant: "solid"
                    iconName: "upload"
                    tip: "Import audio files"
                    onClicked: view.pickAndImportFiles()
                }
            }
        }

        // ---- Search + sort toolbar -----------------------------------------
        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Rectangle {
                Layout.preferredWidth: 250
                Layout.maximumWidth: 340
                Layout.fillWidth: true
                Layout.preferredHeight: 38
                radius: 19
                color: Theme.withAlpha(Theme.bgSurface, 0.8)
                border.color: searchInput.activeFocus ? Theme.accent : Theme.borderSubtle
                border.width: 1
                Behavior on border.color { ColorAnimation { duration: 120 } }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 13
                    anchors.rightMargin: 6
                    spacing: 7

                    AppIcon {
                        name: "search"
                        size: 15
                        color: searchInput.activeFocus ? Theme.accent : Theme.textMuted
                    }
                    TextInput {
                        id: searchInput
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        color: Theme.textPrimary
                        selectionColor: Theme.accentMedium
                        selectedTextColor: Theme.textPrimary
                        font.pixelSize: 12
                        verticalAlignment: TextInput.AlignVCenter
                        clip: true
                        onTextChanged: trackModel.setSearchQuery(text)
                        Keys.onEscapePressed: {
                            if (text.length > 0) text = ""
                            else focus = false
                        }
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            visible: searchInput.text.length === 0
                            text: "Search title, artist or album…"
                            color: Theme.textMuted
                            font.pixelSize: 12
                        }
                    }
                    IconButton {
                        visible: searchInput.text.length > 0
                        diameter: 26
                        iconSize: 12
                        iconName: "x"
                        tip: "Clear search"
                        onClicked: {
                            searchInput.text = ""
                            searchInput.forceActiveFocus()
                        }
                    }
                }
            }

            Item { Layout.fillWidth: true }

            PillTabs {
                pillHeight: 30
                fontSize: 11
                tabs: view.sortTabs
                currentKey: trackModel.sortField
                onSelected: (key) => trackModel.setSort(key)
            }

            IconButton {
                diameter: 32
                iconSize: 15
                iconName: trackModel.sortAscending ? "arrow-up" : "arrow-down"
                tip: trackModel.sortAscending ? "Ascending — click to reverse" : "Descending — click to reverse"
                onClicked: trackModel.setSort(trackModel.sortField)
            }
        }

        // ---- Column header -------------------------------------------------
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 10
            Layout.rightMargin: 6
            Layout.preferredHeight: 22
            spacing: 8
            visible: trackModel.count > 0

            Item { Layout.preferredWidth: 28; Layout.preferredHeight: 1 }
            Item { Layout.preferredWidth: view.artSize; Layout.preferredHeight: 1 }
            Text {
                Layout.fillWidth: true
                text: "TITLE"
                color: Theme.textMuted
                font.pixelSize: 9
                font.bold: true
                font.letterSpacing: 1.4
            }
            Text {
                visible: view.listWide
                Layout.preferredWidth: 150
                text: "ALBUM"
                color: Theme.textMuted
                font.pixelSize: 9
                font.bold: true
                font.letterSpacing: 1.4
            }
            Item { Layout.preferredWidth: 28; Layout.preferredHeight: 1 }
            Text {
                Layout.preferredWidth: 44
                text: "TIME"
                color: Theme.textMuted
                font.pixelSize: 9
                font.bold: true
                font.letterSpacing: 1.4
                horizontalAlignment: Text.AlignRight
            }
            Item { Layout.preferredWidth: 28; Layout.preferredHeight: 1 }
        }

        // ---- Track list ----------------------------------------------------
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ListView {
                id: trackList
                anchors.fill: parent
                clip: true
                spacing: 2
                model: trackModel
                reuseItems: true
                cacheBuffer: 180
                boundsBehavior: Flickable.StopAtBounds

                delegate: Rectangle {
                    id: row
                    readonly property bool isCurrent: audioEngine.currentTrackId === model.trackId
                    readonly property bool hovered: rowHover.hovered

                    width: trackList.width - 10
                    height: view.rowHeight
                    radius: 14
                    color: isCurrent ? Theme.accentSoft : (hovered ? Theme.bgCardHover : "transparent")
                    border.color: isCurrent ? Theme.accentMedium : "transparent"
                    border.width: 1

                    Behavior on color { ColorAnimation { duration: 110 } }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 10
                        anchors.rightMargin: 6
                        spacing: 8

                        // Index / play / equalizer
                        Item {
                            Layout.preferredWidth: 28
                            Layout.preferredHeight: 28

                            Text {
                                anchors.centerIn: parent
                                visible: !row.hovered && !row.isCurrent
                                text: index + 1
                                color: Theme.textMuted
                                font.pixelSize: 11
                                font.family: "Consolas"
                            }
                            AppIcon {
                                anchors.centerIn: parent
                                visible: row.hovered && !row.isCurrent
                                name: "play"
                                size: 14
                                color: Theme.accent
                            }
                            Row {
                                anchors.centerIn: parent
                                visible: row.isCurrent
                                spacing: 2

                                Rectangle {
                                    width: 3
                                    radius: 1.5
                                    color: Theme.accent
                                    height: 6
                                    SequentialAnimation on height {
                                        running: row.isCurrent && audioEngine.isPlaying && view.visible && view.windowShown
                                        loops: Animation.Infinite
                                        NumberAnimation { from: 4; to: 15; duration: 420; easing.type: Easing.InOutSine }
                                        NumberAnimation { from: 15; to: 5; duration: 380; easing.type: Easing.InOutSine }
                                    }
                                }
                                Rectangle {
                                    width: 3
                                    radius: 1.5
                                    color: Theme.accent
                                    height: 12
                                    SequentialAnimation on height {
                                        running: row.isCurrent && audioEngine.isPlaying && view.visible && view.windowShown
                                        loops: Animation.Infinite
                                        NumberAnimation { from: 14; to: 4; duration: 360; easing.type: Easing.InOutSine }
                                        NumberAnimation { from: 4; to: 15; duration: 480; easing.type: Easing.InOutSine }
                                    }
                                }
                                Rectangle {
                                    width: 3
                                    radius: 1.5
                                    color: Theme.accent
                                    height: 8
                                    SequentialAnimation on height {
                                        running: row.isCurrent && audioEngine.isPlaying && view.visible && view.windowShown
                                        loops: Animation.Infinite
                                        NumberAnimation { from: 6; to: 13; duration: 500; easing.type: Easing.InOutSine }
                                        NumberAnimation { from: 13; to: 5; duration: 340; easing.type: Easing.InOutSine }
                                    }
                                }
                            }
                        }

                        ArtworkImage {
                            Layout.preferredWidth: view.artSize
                            Layout.preferredHeight: view.artSize
                            radius: 10
                            trackId: model.trackId
                            hasArtwork: model.hasArtwork
                            revision: trackModel.artworkRevision
                            sourceSize: 128
                            fallbackIcon: row.isCurrent ? "disc" : "music"
                            fallbackColor: row.isCurrent ? Theme.accent : Theme.textMuted
                            fallbackBg: Theme.withAlpha(Theme.bgSurface, 0.85)
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 1
                            Text {
                                Layout.fillWidth: true
                                text: model.title
                                color: row.isCurrent ? Theme.accent : Theme.textPrimary
                                font.pixelSize: 13
                                font.bold: row.isCurrent
                                elide: Text.ElideRight
                                horizontalAlignment: Text.AlignLeft
                            }
                            Text {
                                Layout.fillWidth: true
                                text: view.listWide
                                      ? model.artist
                                      : (model.artist + (model.album ? "  ·  " + model.album : ""))
                                color: Theme.textSecondary
                                font.pixelSize: 11
                                elide: Text.ElideRight
                                horizontalAlignment: Text.AlignLeft
                            }
                        }

                        Text {
                            visible: view.listWide
                            Layout.preferredWidth: 150
                            text: model.album
                            color: Theme.textSecondary
                            font.pixelSize: 11
                            elide: Text.ElideRight
                            horizontalAlignment: Text.AlignLeft
                        }

                        IconButton {
                            diameter: 28
                            iconSize: 15
                            iconName: model.isFavorite ? "heart-filled" : "heart"
                            iconColorOverride: model.isFavorite ? Theme.accent : Theme.textMuted
                            tip: model.isFavorite ? "Remove from Liked Songs" : "Add to Liked Songs"
                            onClicked: trackModel.toggleFavorite(model.trackId)
                        }

                        Text {
                            Layout.preferredWidth: 44
                            text: model.durationText
                            color: row.isCurrent ? Theme.accent : Theme.textMuted
                            font.pixelSize: 11
                            font.family: "Consolas"
                            horizontalAlignment: Text.AlignRight
                        }

                        IconButton {
                            id: moreBtn
                            diameter: 28
                            iconSize: 16
                            iconName: "more-horizontal"
                            tip: "Track options"
                            onClicked: view.openTrackMenu(model.trackId, index, moreBtn)
                        }
                    }

                    HoverHandler {
                        id: rowHover
                        cursorShape: Qt.PointingHandCursor
                    }
                    TapHandler {
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        onTapped: (eventPoint, button) => {
                            if (button === Qt.RightButton)
                                view.openTrackMenu(model.trackId, index, row)
                            else
                                audioEngine.playTrackFromModel(trackModel, index)
                        }
                    }
                }
            }

            StylizedScrollBar {
                flickable: trackList
                anchors.top: trackList.top
                anchors.bottom: trackList.bottom
                anchors.right: trackList.right
            }

            MiddleClickScroller {
                flickable: trackList
                anchors.fill: trackList
            }

            // ---- Empty state ------------------------------------------------
            Item {
                anchors.fill: parent
                visible: trackModel.count === 0

                ColumnLayout {
                    anchors.centerIn: parent
                    spacing: 10
                    width: Math.min(parent.width - 40, 380)

                    Rectangle {
                        Layout.alignment: Qt.AlignHCenter
                        width: 72
                        height: 72
                        radius: 24
                        color: Theme.accentSoft
                        border.color: Theme.accentMedium
                        border.width: 1
                        AppIcon {
                            anchors.centerIn: parent
                            name: trackModel.searchQuery.trim().length > 0 ? "search"
                                  : trackModel.currentMode === "favorites" ? "heart"
                                  : trackModel.currentMode === "playlist" ? "list-music"
                                  : trackModel.currentMode === "recent" ? "clock" : "music"
                            size: 30
                            color: Theme.accent
                        }
                    }

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        text: trackModel.searchQuery.trim().length > 0
                              ? "No matches for “" + trackModel.searchQuery.trim() + "”"
                              : trackModel.currentMode === "favorites" ? "No liked songs yet"
                              : trackModel.currentMode === "playlist" ? "This playlist is empty"
                              : trackModel.currentMode === "recent" ? "Nothing played yet"
                              : (libraryScanner.scanning ? "Scanning your music…" : "Your library is empty")
                        color: Theme.textPrimary
                        font.pixelSize: 17
                        font.bold: true
                        elide: Text.ElideRight
                    }

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        text: trackModel.searchQuery.trim().length > 0
                              ? "Try a different title, artist or album name."
                              : trackModel.currentMode === "favorites"
                                ? "Tap the heart on any track to keep it in this collection."
                              : trackModel.currentMode === "playlist"
                                ? "Browse your library and use the ••• menu on a track to add it here."
                              : trackModel.currentMode === "recent"
                                ? "Play a song and it will show up here."
                              : (libraryScanner.scanning
                                 ? "Found " + libraryScanner.scannedCount + " tracks so far — hang tight."
                                 : "Add a folder of music or drop audio files anywhere in the window.")
                        color: Theme.textSecondary
                        font.pixelSize: 12
                    }

                    RowLayout {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.topMargin: 6
                        spacing: 8

                        PillButton {
                            visible: trackModel.searchQuery.trim().length > 0
                            text: "Clear Search"
                            icon: "x"
                            variant: "primary"
                            onClicked: searchInput.text = ""
                        }
                        PillButton {
                            visible: trackModel.searchQuery.trim().length === 0
                                     && (trackModel.currentMode === "all")
                            text: "Add Folder"
                            icon: "folder"
                            variant: "primary"
                            onClicked: view.pickAndAddFolder()
                        }
                        PillButton {
                            visible: trackModel.searchQuery.trim().length === 0
                                     && (trackModel.currentMode === "all")
                            text: "Import Files"
                            icon: "upload"
                            onClicked: view.pickAndImportFiles()
                        }
                        PillButton {
                            visible: trackModel.searchQuery.trim().length === 0
                                     && (trackModel.currentMode === "favorites"
                                         || trackModel.currentMode === "recent"
                                         || trackModel.currentMode === "playlist")
                            text: "Browse Library"
                            icon: "music"
                            variant: "primary"
                            onClicked: view.navigateRequested("all")
                        }
                    }
                }
            }
        }
    }

    // ---- Track context menu ------------------------------------------------
    // Built as a plain Popup with a Column instead of a Controls Menu: the
    // playlist list is dynamic (Repeater), and a Column keeps declaration
    // order, sizing and visibility fully predictable as playlists come and go.
    Popup {
        id: trackMenu
        padding: 6
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        background: Rectangle {
            implicitWidth: 232
            color: Theme.bgElevated
            radius: Theme.radiusSm
            border.color: Theme.borderStrong
            border.width: 1
        }

        contentItem: Column {
            width: 220
            spacing: 0

            MenuRow {
                iconName: "play"
                label: "Play"
                onClicked: audioEngine.playTrackFromModel(trackModel, view.ctxRow)
            }
            MenuRow {
                iconName: "skip-forward"
                label: "Play Next"
                onClicked: {
                    audioEngine.playNext(view.ctxTrackId)
                    view.toastRequested("Playing next", "skip-forward")
                }
            }
            MenuRow {
                iconName: "list-music"
                label: "Add to Queue"
                onClicked: {
                    audioEngine.addToQueue(view.ctxTrackId)
                    view.toastRequested("Added to queue", "list-music")
                }
            }
            MenuRow {
                iconName: "edit"
                label: "Details & Edit"
                onClicked: view.trackDetailsRequested(view.ctxTrackId)
            }
            MenuRow {
                visible: trackModel.currentMode === "playlist" && trackModel.currentPlaylistId > 0
                iconName: "trash"
                label: "Remove from this playlist"
                danger: true
                onClicked: {
                    playlistModel.removeTrackFromPlaylist(trackModel.currentPlaylistId, view.ctxTrackId)
                    view.toastRequested("Removed from playlist", "trash")
                }
            }

            Item {
                width: parent.width
                height: 13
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

            Item {
                width: parent.width
                height: 24
                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    text: "ADD TO PLAYLIST"
                    color: Theme.textMuted
                    font.pixelSize: 9
                    font.bold: true
                    font.letterSpacing: 1.4
                }
            }

            Repeater {
                model: playlistModel
                delegate: MenuRow {
                    iconName: "plus"
                    label: model.name
                    onClicked: {
                        playlistModel.addTrackToPlaylist(model.playlistId, view.ctxTrackId)
                        view.toastRequested("Added to " + model.name, "check")
                    }
                }
            }

            MenuRow {
                visible: playlistModel.count === 0
                enabled: false
                iconName: "list-music"
                label: "No playlists yet"
            }
        }
    }

    // Inline styled menu row
    component MenuRow: Rectangle {
        id: mr
        property string iconName: "music"
        property string label: ""
        property bool danger: false
        signal clicked()

        width: 220
        height: 34
        radius: 8
        color: (mr.enabled && mrMa.containsMouse) ? (mr.danger ? Theme.dangerSoft : Theme.bgCardHover) : "transparent"
        opacity: mr.enabled ? 1.0 : 0.5

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 10
            anchors.rightMargin: 10
            spacing: 9
            AppIcon {
                name: mr.iconName
                size: 14
                color: mr.danger ? Theme.danger
                       : (mrMa.containsMouse && mr.enabled ? Theme.accent : Theme.textSecondary)
            }
            Text {
                Layout.fillWidth: true
                text: mr.label
                color: mr.danger ? Theme.danger : Theme.textPrimary
                font.pixelSize: 12
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignLeft
            }
        }

        MouseArea {
            id: mrMa
            anchors.fill: parent
            hoverEnabled: true
            enabled: mr.enabled
            cursorShape: Qt.PointingHandCursor
            onClicked: {
                trackMenu.close()
                mr.clicked()
            }
        }
    }
}
