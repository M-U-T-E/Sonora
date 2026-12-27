import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

ApplicationWindow {
    id: root
    width: 1280
    height: 820
    minimumWidth: 320
    minimumHeight: 155
    visible: true
    title: audioEngine.currentTrackId > 0
           ? (audioEngine.currentTitle + " — Sonora")
           : "Sonora — Local Music Player"
    color: Theme.bgWindow

    // ---- Shell state -------------------------------------------------------
    property string currentSection: "all"      // all | favorites | recent | playlist | visualizer | settings
    property int currentPlaylistId: -1
    property int pageIndex: 0                  // 0 library, 1 visualizer, 2 settings
    property Item activeAutoscroller: null     // set while middle-click autoscroll is active

    readonly property bool isMiniPlayer: root.width < 560 || root.height < 440
    readonly property bool isTextInputFocused: activeFocusItem !== null
        && (activeFocusItem instanceof TextInput || activeFocusItem instanceof TextEdit)

    // Window state
    property bool maximized: false
    property rect normalRect: Qt.rect(0, 0, 1280, 820)

    // Mini player
    property bool alwaysOnTop: false
    property int savedNormalWidth: 1280
    property int savedNormalHeight: 820

    // Lazy-loaded view handoff state
    property bool pendingOpenEqualizer: false
    property int pendingDetailsTrackId: -1
    property bool detailsDialogActive: false

    // New playlist dialog
    property bool newPlaylistOpen: false
    property url pendingPlaylistCover: ""
    property int pendingCoverPlaylistId: -1

    // Delete playlist confirmation
    property bool deletePlaylistOpen: false
    property int pendingDeletePlaylistId: -1
    property string pendingDeletePlaylistName: ""

    flags: (root.isMiniPlayer && root.alwaysOnTop)
           ? (Qt.Window | Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint)
           : (Qt.Window | Qt.FramelessWindowHint)

    // ---- Theme sync --------------------------------------------------------
    Binding { target: Theme; property: "accent"; value: appSettings.accentColor }
    Binding { target: Theme; property: "skin"; value: appSettings.skin }

    function inMiniSize(w, h) { return w < 560 || h < 440 }

    onWidthChanged: if (!root.inMiniSize(root.width, root.height)) root.savedNormalWidth = root.width
    onHeightChanged: if (!root.inMiniSize(root.width, root.height)) root.savedNormalHeight = root.height

    onClosing: (close) => {
        if (appSettings.minimizeToTray) {
            close.accepted = false
            root.hide()
        } else {
            Qt.quit()
        }
    }

    Connections {
        target: libraryScanner
        function onScanningChanged() {
            if (!libraryScanner.scanning && libraryScanner.scannedCount > 0)
                root.showToast("Library scan complete — " + libraryScanner.scannedCount + " files checked", "check")
        }
    }

    Connections {
        target: audioEngine
        function onPlaybackFailed(message) {
            root.showToast("Playback error: " + message, "volume-x")
        }
    }

    Connections {
        target: vizLiveServer
        function onLivePreviewRequested() {
            if (root.pageIndex !== 1) root.switchSection("visualizer")
        }
    }

    // ---- Functions ---------------------------------------------------------
    function showToast(message, icon) {
        toastHost.show(message, icon || "check")
    }

    function switchSection(section, playlistId, playlistName) {
        root.currentSection = section
        root.currentPlaylistId = section === "playlist" ? (playlistId || -1) : -1
        if (section === "all") {
            trackModel.loadAllTracks()
            root.pageIndex = 0
        } else if (section === "favorites") {
            trackModel.loadFavorites()
            root.pageIndex = 0
        } else if (section === "recent") {
            trackModel.loadRecent()
            root.pageIndex = 0
        } else if (section === "playlist") {
            trackModel.loadPlaylist(playlistId, playlistName || "Playlist")
            root.pageIndex = 0
        } else if (section === "visualizer") {
            root.pageIndex = 1
        } else if (section === "settings") {
            root.pageIndex = 2
        }
    }

    function openEqualizer() {
        root.switchSection("settings")
        if (settingsLoader.item) {
            settingsLoader.item.openEqualizer()
        } else {
            root.pendingOpenEqualizer = true
        }
    }

    onPageIndexChanged: {
        // Reclaim JS/Canvas backing memory shortly after unloading heavy tabs.
        if (root.pageIndex === 0) Qt.callLater(gc)
    }

    onIsMiniPlayerChanged: {
        Qt.callLater(gc)
    }

    function toggleMaximize() {
        if (root.maximized) {
            root.maximized = false
            root.x = root.normalRect.x
            root.y = root.normalRect.y
            root.width = root.normalRect.width
            root.height = root.normalRect.height
        } else {
            root.normalRect = Qt.rect(root.x, root.y, root.width, root.height)
            // Work area of the screen this window is on (single display, minus
            // the taskbar). QML's Screen.desktopAvailable* would span all displays.
            var g = appSettings.screenWorkArea(root)
            if (g && g.width > 0 && g.height > 0) {
                root.x = g.x
                root.y = g.y
                root.width = g.width
                root.height = g.height
            }
            root.maximized = true
        }
    }

    function requestClose() {
        if (appSettings.minimizeToTray) {
            root.hide()
        } else {
            Qt.quit()
        }
    }

    function enterMiniPlayerMode() {
        if (!root.isMiniPlayer) {
            root.savedNormalWidth = Math.max(920, root.width)
            root.savedNormalHeight = Math.max(620, root.height)
        }
        if (root.maximized) {
            root.maximized = false
            root.x = root.normalRect.x
            root.y = root.normalRect.y
        }
        root.newPlaylistOpen = false
        root.deletePlaylistOpen = false
        if (playerBar) playerBar.queueOpen = false
        root.visibility = Window.Windowed
        root.width = 430
        root.height = 206
    }

    function exitMiniPlayerMode() {
        root.alwaysOnTop = false
        root.width = Math.max(960, root.savedNormalWidth)
        root.height = Math.max(640, root.savedNormalHeight)
    }

    function toggleMiniPlayer() {
        if (root.isMiniPlayer) root.exitMiniPlayerMode()
        else root.enterMiniPlayerMode()
    }

    function openNewPlaylist() {
        root.pendingPlaylistCover = ""
        playlistNameInput.text = ""
        root.newPlaylistOpen = true
        playlistNameInput.forceActiveFocus()
    }

    function closeNewPlaylist() {
        root.newPlaylistOpen = false
        root.pendingPlaylistCover = ""
        playlistNameInput.text = ""
    }

    function createPlaylistFromDialog() {
        var cleanName = playlistNameInput.text.trim()
        if (cleanName.length === 0) {
            playlistNameInput.forceActiveFocus()
            return
        }
        var newId = playlistModel.createPlaylistWithCover(cleanName, root.pendingPlaylistCover)
        if (newId > 0) {
            root.closeNewPlaylist()
            root.switchSection("playlist", newId, cleanName)
            root.showToast("Playlist created", "list-music")
        } else {
            root.showToast("A playlist with that name already exists", "x")
        }
    }

    function deletePlaylist(id, name) {
        playlistModel.deletePlaylist(id)
        if (root.currentSection === "playlist" && root.currentPlaylistId === id)
            root.switchSection("all")
        root.showToast("Deleted playlist “" + name + "”", "trash")
    }

    function requestDeletePlaylist(id, name) {
        root.pendingDeletePlaylistId = id
        root.pendingDeletePlaylistName = name
        root.deletePlaylistOpen = true
    }

    function closeDeletePlaylist() {
        root.deletePlaylistOpen = false
        root.pendingDeletePlaylistId = -1
        root.pendingDeletePlaylistName = ""
    }

    function confirmDeletePlaylist() {
        var id = root.pendingDeletePlaylistId
        var name = root.pendingDeletePlaylistName
        root.closeDeletePlaylist()
        if (id > 0) root.deletePlaylist(id, name)
    }

    // ---- Shortcuts ---------------------------------------------------------
    Shortcut {
        sequence: "Space"
        enabled: !root.isTextInputFocused && !root.newPlaylistOpen && !root.deletePlaylistOpen
        onActivated: audioEngine.togglePlayPause()
    }
    Shortcut {
        sequence: "Ctrl+Right"
        onActivated: audioEngine.next()
    }
    Shortcut {
        sequence: "Ctrl+Left"
        onActivated: audioEngine.previous()
    }
    Shortcut {
        sequence: "Ctrl+Up"
        onActivated: appSettings.volume = Math.min(1.0, appSettings.volume + 0.05)
    }
    Shortcut {
        sequence: "Ctrl+Down"
        onActivated: appSettings.volume = Math.max(0.0, appSettings.volume - 0.05)
    }
    Shortcut {
        sequence: "M"
        enabled: !root.isTextInputFocused && !root.newPlaylistOpen && !root.deletePlaylistOpen
        onActivated: audioEngine.muted = !audioEngine.muted
    }
    Shortcut {
        sequence: "Ctrl+F"
        enabled: !root.isMiniPlayer
        onActivated: {
            if (root.pageIndex !== 0) root.switchSection("all")
            libraryView.focusSearch()
        }
    }
    Shortcut {
        sequence: "Ctrl+1"
        enabled: !root.isMiniPlayer
        onActivated: root.switchSection("all")
    }
    Shortcut {
        sequence: "Ctrl+2"
        enabled: !root.isMiniPlayer
        onActivated: root.switchSection("visualizer")
    }
    Shortcut {
        sequence: "Ctrl+3"
        enabled: !root.isMiniPlayer
        onActivated: root.switchSection("settings")
    }
    Shortcut {
        sequence: "Ctrl+E"
        enabled: !root.isMiniPlayer
        onActivated: root.openEqualizer()
    }
    Shortcut {
        sequence: "Ctrl+M"
        onActivated: root.toggleMiniPlayer()
    }
    Shortcut {
        sequence: "Escape"
        enabled: root.activeAutoscroller === null
        onActivated: {
            if (trackDetailsLoader.item && trackDetailsLoader.item.isOpen) {
                trackDetailsLoader.item.closeDialog()
            } else if (root.deletePlaylistOpen) {
                root.closeDeletePlaylist()
            } else if (root.newPlaylistOpen) {
                root.closeNewPlaylist()
            } else if (!root.isMiniPlayer && playerBar.queueOpen) {
                playerBar.queueOpen = false
            }
        }
    }

    // ---- Native OS dialogs (no QtQuick.Dialogs DLL overhead) ---------------
    function pickNewPlaylistCover() {
        var url = nativeDialogs.pickImageFile("Select Playlist Cover Image")
        if (url.toString().length > 0) root.pendingPlaylistCover = url
    }

    function pickPlaylistCover(playlistId) {
        var url = nativeDialogs.pickImageFile("Select Playlist Cover Image")
        if (url.toString().length > 0) {
            var ok = playlistModel.setPlaylistCover(playlistId, url)
            root.showToast(ok ? "Cover updated" : "Could not load that image", ok ? "image" : "x")
        }
    }

    // =========================================================================
    // FULL SHELL
    // =========================================================================
    Item {
        id: shell
        anchors.fill: parent
        visible: !root.isMiniPlayer

        AmbientBackground {
            anchors.fill: parent
        }

        // ---- Custom title bar -------------------------------------------------
        TitleBar {
            id: titleBar
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            height: 38
            isMaximized: root.maximized
            onMinimizeRequested: root.showMinimized()
            onMaximizeToggleRequested: root.toggleMaximize()
            onCloseRequested: root.requestClose()
            onMiniPlayerRequested: root.enterMiniPlayerMode()
        }

        // ---- Top navigation bar -----------------------------------------------
        TopBar {
            id: topBar
            anchors.top: titleBar.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: 12
            anchors.rightMargin: 12
            anchors.topMargin: 4
            height: 50
            currentSection: root.currentSection
            currentPlaylistId: root.currentPlaylistId
            onNavigate: (section) => root.switchSection(section)
            onPlaylistSelected: (id, name) => root.switchSection("playlist", id, name)
            onNewPlaylistRequested: root.openNewPlaylist()
            onSetCoverRequested: (id) => root.pickPlaylistCover(id)
            onDeletePlaylistRequested: (id, name) => root.requestDeletePlaylist(id, name)
        }

        // ---- Stage ------------------------------------------------------------
        Item {
            id: stage
            anchors.top: topBar.bottom
            anchors.topMargin: 2
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: playerBar.top

            LibraryView {
                id: libraryView
                anchors.fill: parent
                visible: root.pageIndex === 0
                onToastRequested: (message, icon) => root.showToast(message, icon)
                onNavigateRequested: (section) => root.switchSection(section)
                onTrackDetailsRequested: (trackId) => {
                    if (trackDetailsLoader.item) {
                        trackDetailsLoader.item.openForTrack(trackId)
                    } else {
                        root.pendingDetailsTrackId = trackId
                        root.detailsDialogActive = true
                    }
                }
            }

            Loader {
                id: visualizerLoader
                anchors.fill: parent
                active: root.pageIndex === 1
                sourceComponent: VisualizerView {}
            }

            Loader {
                id: settingsLoader
                anchors.fill: parent
                active: root.pageIndex === 2
                sourceComponent: SettingsView {
                    onToastRequested: (message, icon) => root.showToast(message, icon)
                    onOpenVisualizerRequested: root.switchSection("visualizer")
                    onMiniModeRequested: root.enterMiniPlayerMode()
                }
                onLoaded: {
                    if (root.pendingOpenEqualizer) {
                        root.pendingOpenEqualizer = false
                        item.openEqualizer()
                    }
                }
            }
        }

        // ---- Unified bottom playback control ----------------------------------
        PlayerBar {
            id: playerBar
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 140
            onOpenVisualizer: root.switchSection("visualizer")
            onOpenEqualizer: root.openEqualizer()
            onToastRequested: (message, icon) => root.showToast(message, icon)
        }
    }

    // =========================================================================
    // MINI PLAYER (lazy-loaded so its second VisualizerCanvas is freed in full mode)
    // =========================================================================
    Loader {
        id: miniPlayerLoader
        anchors.fill: parent
        active: root.isMiniPlayer
        sourceComponent: MiniPlayerView {
            pinned: root.alwaysOnTop
            onTogglePin: root.alwaysOnTop = !root.alwaysOnTop
            onExpandRequested: root.exitMiniPlayerMode()
            onCloseRequested: root.requestClose()
        }
    }

    // =========================================================================
    // DRAG & DROP IMPORT
    // =========================================================================
    DropArea {
        id: dropArea
        anchors.fill: parent
        z: 2000
        onDropped: (drop) => {
            if (!drop.hasUrls) return
            var firstId = libraryScanner.importDroppedUrls(drop.urls)
            if (firstId > 0) {
                audioEngine.playTrackById(firstId)
                root.showToast("Imported and playing", "upload")
            } else {
                root.showToast("No supported audio files found", "music")
            }
        }

        Rectangle {
            anchors.fill: parent
            visible: dropArea.containsDrag
            color: Theme.withAlpha(Theme.bgWindow, 0.86)
            border.color: Theme.accent
            border.width: 3
            radius: 18
            z: 50

            Column {
                anchors.centerIn: parent
                spacing: 12
                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: 68
                    height: 68
                    radius: 22
                    color: Theme.accentSoft
                    border.color: Theme.accent
                    border.width: 1.5
                    AppIcon {
                        anchors.centerIn: parent
                        name: "upload"
                        size: 30
                        color: Theme.accent
                    }
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: root.isMiniPlayer ? "Drop audio to play"
                                            : "Drop audio files or music folders to import & play"
                    font.pixelSize: root.isMiniPlayer ? 13 : 18
                    font.bold: true
                    color: Theme.textPrimary
                }
            }
        }
    }

    // =========================================================================
    // CREATE PLAYLIST OVERLAY
    // =========================================================================
    Item {
        id: newPlaylistOverlay
        anchors.fill: parent
        z: 60
        visible: opacity > 0.001
        opacity: root.newPlaylistOpen ? 1.0 : 0.0
        Behavior on opacity { NumberAnimation { duration: 160 } }

        Rectangle {
            anchors.fill: parent
            color: Theme.scrim
            MouseArea {
                anchors.fill: parent
                onClicked: root.closeNewPlaylist()
            }
        }

        GlassPanel {
            anchors.centerIn: parent
            width: Math.min(440, root.width - 40)
            implicitHeight: plCol.implicitHeight + 44
            tint: Theme.bgCard
            baseOpacity: 0.65
            opacityRange: 0.35
            scale: root.newPlaylistOpen ? 1.0 : 0.94
            Behavior on scale { NumberAnimation { duration: 200; easing.type: Easing.OutBack } }

            ColumnLayout {
                id: plCol
                anchors.fill: parent
                anchors.margins: 22
                spacing: 14

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    Rectangle {
                        width: 34
                        height: 34
                        radius: 11
                        color: Theme.accentSoft
                        AppIcon {
                            anchors.centerIn: parent
                            name: "list-music"
                            size: 17
                            color: Theme.accent
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        text: "Create Playlist"
                        color: Theme.textPrimary
                        font.pixelSize: 17
                        font.bold: true
                    }
                    IconButton {
                        diameter: 30
                        iconSize: 14
                        iconName: "x"
                        tip: "Close"
                        onClicked: root.closeNewPlaylist()
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 14

                    Rectangle {
                        Layout.preferredWidth: 86
                        Layout.preferredHeight: 86
                        radius: 18
                        color: Theme.bgSurface
                        border.color: pickCovMa.containsMouse ? Theme.accent : Theme.borderStrong
                        border.width: 1
                        clip: true

                        Image {
                            anchors.fill: parent
                            source: root.pendingPlaylistCover
                            fillMode: Image.PreserveAspectCrop
                            visible: root.pendingPlaylistCover.toString().length > 0
                        }

                        Column {
                            anchors.centerIn: parent
                            spacing: 4
                            visible: root.pendingPlaylistCover.toString().length === 0
                            AppIcon {
                                anchors.horizontalCenter: parent.horizontalCenter
                                name: "image"
                                size: 22
                                color: pickCovMa.containsMouse ? Theme.accent : Theme.textMuted
                            }
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: "Add cover"
                                font.pixelSize: 10
                                color: Theme.textMuted
                            }
                        }

                        MouseArea {
                            id: pickCovMa
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.pickNewPlaylistCover()
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 40
                            radius: 12
                            color: Theme.withAlpha(Theme.bgSurface, 0.9)
                            border.color: playlistNameInput.activeFocus ? Theme.accent : Theme.borderSubtle
                            border.width: 1
                            Behavior on border.color { ColorAnimation { duration: 120 } }

                            TextInput {
                                id: playlistNameInput
                                anchors.fill: parent
                                anchors.leftMargin: 12
                                anchors.rightMargin: 12
                                color: Theme.textPrimary
                                selectionColor: Theme.accentMedium
                                selectedTextColor: Theme.textPrimary
                                font.pixelSize: 13
                                verticalAlignment: TextInput.AlignVCenter
                                clip: true
                                onAccepted: root.createPlaylistFromDialog()
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    visible: playlistNameInput.text.length === 0
                                    text: "Playlist name, e.g. Late Night Focus"
                                    color: Theme.textMuted
                                    font.pixelSize: 13
                                }
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: root.pendingPlaylistCover.toString().length > 0
                                  ? "Custom cover selected — click the thumbnail to change it."
                                  : "Optional: click the thumbnail to pick a cover image."
                            color: Theme.textMuted
                            font.pixelSize: 11
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Item { Layout.fillWidth: true }
                    PillButton {
                        text: "Cancel"
                        variant: "ghost"
                        onClicked: root.closeNewPlaylist()
                    }
                    PillButton {
                        text: "Create Playlist"
                        icon: "plus"
                        variant: "primary"
                        enabled: playlistNameInput.text.trim().length > 0
                        onClicked: root.createPlaylistFromDialog()
                    }
                }
            }
        }
    }

    // =========================================================================
    // DELETE PLAYLIST CONFIRMATION
    // =========================================================================
    Item {
        id: deletePlaylistOverlay
        anchors.fill: parent
        z: 60
        visible: opacity > 0.001
        opacity: root.deletePlaylistOpen ? 1.0 : 0.0
        Behavior on opacity { NumberAnimation { duration: 160 } }

        Rectangle {
            anchors.fill: parent
            color: Theme.scrim
            MouseArea {
                anchors.fill: parent
                onClicked: root.closeDeletePlaylist()
            }
        }

        GlassPanel {
            anchors.centerIn: parent
            width: Math.min(420, root.width - 40)
            implicitHeight: delCol.implicitHeight + 44
            tint: Theme.bgCard
            baseOpacity: 0.65
            opacityRange: 0.35
            scale: root.deletePlaylistOpen ? 1.0 : 0.94
            Behavior on scale { NumberAnimation { duration: 200; easing.type: Easing.OutBack } }

            ColumnLayout {
                id: delCol
                anchors.fill: parent
                anchors.margins: 22
                spacing: 16

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12

                    Rectangle {
                        Layout.preferredWidth: 42
                        Layout.preferredHeight: 42
                        radius: 13
                        color: Theme.dangerSoft
                        AppIcon {
                            anchors.centerIn: parent
                            name: "trash"
                            size: 18
                            color: Theme.danger
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 3
                        Text {
                            Layout.fillWidth: true
                            text: "Delete playlist?"
                            color: Theme.textPrimary
                            font.pixelSize: 16
                            font.bold: true
                        }
                        Text {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: "“" + root.pendingDeletePlaylistName + "” will be removed. Your tracks stay in the library."
                            color: Theme.textSecondary
                            font.pixelSize: 12
                            lineHeight: 1.15
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Item { Layout.fillWidth: true }
                    PillButton {
                        text: "Cancel"
                        variant: "ghost"
                        onClicked: root.closeDeletePlaylist()
                    }
                    PillButton {
                        text: "Delete Playlist"
                        icon: "trash"
                        variant: "dangerSolid"
                        onClicked: root.confirmDeletePlaylist()
                    }
                }
            }
        }
    }

    // =========================================================================
    // TRACK DETAILS & EDIT DIALOG (lazy-loaded on demand)
    // =========================================================================
    Timer {
        id: detailsUnloadTimer
        interval: 220
        repeat: false
        onTriggered: {
            if (root.pendingDetailsTrackId <= 0
                && (!trackDetailsLoader.item || !trackDetailsLoader.item.isOpen)) {
                root.detailsDialogActive = false
                Qt.callLater(gc)
            }
        }
    }

    Loader {
        id: trackDetailsLoader
        anchors.fill: parent
        z: 65
        active: root.detailsDialogActive
        sourceComponent: TrackDetailsDialog {
            onToastRequested: (message, icon) => root.showToast(message, icon)
            onIsOpenChanged: {
                if (isOpen) detailsUnloadTimer.stop()
                else detailsUnloadTimer.restart()
            }
        }
        onLoaded: {
            if (root.pendingDetailsTrackId > 0) {
                var id = root.pendingDetailsTrackId
                root.pendingDetailsTrackId = -1
                item.openForTrack(id)
            }
        }
    }

    // =========================================================================
    // TOASTS
    // =========================================================================
    ToastHost {
        id: toastHost
        anchors.bottomMargin: root.isMiniPlayer ? 16 : 156
    }

    // =========================================================================
    // FRAMELESS WINDOW RESIZE HANDLES (edges + corners)
    // =========================================================================
    component ResizeHandle: MouseArea {
        property int edges: 0
        acceptedButtons: Qt.LeftButton
        hoverEnabled: true
        enabled: !root.maximized
        z: 1000
        onPressed: (mouse) => {
            if (mouse.button === Qt.LeftButton) root.startSystemResize(edges)
        }
    }

    ResizeHandle {
        x: 12
        y: 0
        width: root.width - 24
        height: 5
        edges: Qt.TopEdge
        cursorShape: Qt.SizeVerCursor
    }
    ResizeHandle {
        x: 12
        y: root.height - 5
        width: root.width - 24
        height: 5
        edges: Qt.BottomEdge
        cursorShape: Qt.SizeVerCursor
    }
    ResizeHandle {
        x: 0
        y: 12
        width: 5
        height: root.height - 24
        edges: Qt.LeftEdge
        cursorShape: Qt.SizeHorCursor
    }
    ResizeHandle {
        x: root.width - 5
        y: 12
        width: 5
        height: root.height - 24
        edges: Qt.RightEdge
        cursorShape: Qt.SizeHorCursor
    }
    ResizeHandle {
        x: 0
        y: 0
        width: 12
        height: 12
        edges: Qt.LeftEdge | Qt.TopEdge
        cursorShape: Qt.SizeFDiagCursor
    }
    ResizeHandle {
        x: root.width - 12
        y: 0
        width: 12
        height: 12
        edges: Qt.RightEdge | Qt.TopEdge
        cursorShape: Qt.SizeBDiagCursor
    }
    ResizeHandle {
        x: 0
        y: root.height - 12
        width: 12
        height: 12
        edges: Qt.LeftEdge | Qt.BottomEdge
        cursorShape: Qt.SizeBDiagCursor
    }
    ResizeHandle {
        x: root.width - 12
        y: root.height - 12
        width: 12
        height: 12
        edges: Qt.RightEdge | Qt.BottomEdge
        cursorShape: Qt.SizeFDiagCursor
    }
}
