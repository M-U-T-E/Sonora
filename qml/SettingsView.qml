import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

// Center-stage settings: appearance, visualizer, playback, library and system.
Item {
    id: view

    property string tab: "appearance"

    readonly property var tabs: [
        { key: "appearance", label: "Appearance" },
        { key: "equalizer",  label: "Equalizer" },
        { key: "visualizer", label: "Visualizer" },
        { key: "playback",   label: "Playback" },
        { key: "library",    label: "Library" },
        { key: "general",    label: "General" }
    ]

    readonly property var skins: [
        { id: "nebula",  name: "Nebula",  tagline: "Indigo night",   bg: "#070812", card: "#121428" },
        { id: "ember",   name: "Ember",   tagline: "Warm dusk",      bg: "#0C0807", card: "#1B1310" },
        { id: "glacier", name: "Glacier", tagline: "Arctic calm",    bg: "#060B11", card: "#101A24" },
        { id: "void",    name: "Void",    tagline: "Pure monochrome", bg: "#000000", card: "#141414" }
    ]

    readonly property var accentPresets: [
        "#8B5CF6", "#22D3EE", "#A78BFA", "#F472B6",
        "#FBBF24", "#FB7185", "#A3E635", "#60A5FA"
    ]

    readonly property var vizModes: [
        { label: "Neon Bars",   icon: "bar-chart", desc: "Mirrored spectrum bars with neon reflections" },
        { label: "Wave Ribbon", icon: "activity",  desc: "Layered silk ribbons riding the frequencies" },
        { label: "Solar Ring",  icon: "sun",       desc: "A pulsing sun with rotating spectrum rays" },
        { label: "Starburst",   icon: "sparkles",  desc: "Radiant spikes bursting to the beat" },
        { label: "Synthwave",   icon: "sunset",    desc: "Retro horizon, striped sun and a rolling grid" },
        { label: "Orbital",     icon: "orbit",     desc: "Planets circling a spectrum-powered core" },
        { label: "Aurora Flow", icon: "waves",     desc: "Luminous curtains dancing across the night sky" },
        { label: "Pulse Grid",  icon: "grid",      desc: "A living grid of cells reacting to every band" }
    ]

    readonly property var deviceOptions: {
        var out = []
        var list = audioEngine.audioDevices
        for (var i = 0; i < list.length; ++i) {
            var d = list[i]
            out.push({ id: d.id, label: d.name + (d.isDefault ? "  ·  System Default" : "") })
        }
        return out
    }

    readonly property var shortcutList: [
        { keys: "Space",            desc: "Play / Pause" },
        { keys: "Ctrl + ← / →",     desc: "Previous / Next track" },
        { keys: "Ctrl + ↑ / ↓",     desc: "Volume up / down" },
        { keys: "M",                desc: "Mute / Unmute" },
        { keys: "Ctrl + F",         desc: "Search the library" },
        { keys: "Ctrl + 1 / 2 / 3", desc: "Library / Visualizer / Settings" },
        { keys: "Ctrl + E",         desc: "Open the audio equalizer" },
        { keys: "Ctrl + M",         desc: "Toggle mini player" },
        { keys: "Esc",              desc: "Close overlay or queue list" }
    ]

    signal toastRequested(string message, string icon)
    signal openVisualizerRequested()
    signal miniModeRequested()

    function setTab(key) {
        if (tab === key) return
        tab = key
        if (scroll.contentItem) scroll.contentItem.contentY = 0
        contentCol.opacity = 0
        fadeIn.restart()
    }

    function openEqualizer() {
        setTab("equalizer")
    }

    function formatPercent(v) {
        return Math.round(v * 100) + "%"
    }

    NumberAnimation {
        id: fadeIn
        target: contentCol
        property: "opacity"
        to: 1.0
        duration: 220
        easing.type: Easing.OutCubic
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

    function pickAccentColor() {
        var hex = nativeDialogs.pickColor(appSettings.accentColor)
        if (hex.length > 0) {
            appSettings.accentColor = hex
            view.toastRequested("Accent color updated", "palette")
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 22
        anchors.rightMargin: 22
        anchors.topMargin: 16
        anchors.bottomMargin: 8
        spacing: 12

        // ---- Hero ----------------------------------------------------------
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 10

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
                        text: "PREFERENCES"
                        color: Theme.accent
                        font.pixelSize: 10
                        font.bold: true
                        font.letterSpacing: 1.8
                    }
                }
                Text {
                    text: "Settings"
                    color: Theme.textPrimary
                    font.pixelSize: 26
                    font.bold: true
                }
            }

            PillTabs {
                Layout.alignment: Qt.AlignLeft
                pillHeight: 32
                fontSize: 11
                tabs: view.tabs
                currentKey: view.tab
                onSelected: (key) => view.setTab(key)
            }
        }

        // ---- Scrollable content --------------------------------------------
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ScrollView {
                id: scroll
                anchors.fill: parent
                anchors.rightMargin: 14
                clip: true
                contentWidth: availableWidth

                ColumnLayout {
                    id: contentCol
                    x: 2
                    width: scroll.availableWidth - 4
                    spacing: 14

                    // ================= APPEARANCE =================================
                    SectionCard {
                        visible: view.tab === "appearance"
                        Layout.fillWidth: true
                        title: "Skin"
                        subtitle: "Pick the atmosphere — every surface, border and glow adapts."
                        icon: "palette"

                        GridLayout {
                            Layout.fillWidth: true
                            columns: 4
                            columnSpacing: 10
                            rowSpacing: 10

                            Repeater {
                                model: view.skins
                                delegate: Rectangle {
                                    id: skinCard
                                    readonly property bool active: appSettings.skin === modelData.id
                                    readonly property bool hovered: skinMa.containsMouse
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 102
                                    radius: 16
                                    color: modelData.card
                                    border.color: active ? Theme.accent : (hovered ? Theme.borderStrong : Theme.borderSubtle)
                                    border.width: active ? 2 : 1
                                    scale: skinMa.pressed ? 0.97 : 1.0
                                    Behavior on border.color { ColorAnimation { duration: 140 } }
                                    Behavior on scale { NumberAnimation { duration: 100 } }

                                    Rectangle {
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.top: parent.top
                                        anchors.margins: 7
                                        height: 46
                                        radius: 11
                                        gradient: Gradient {
                                            GradientStop { position: 0.0; color: modelData.bg }
                                            GradientStop { position: 1.0; color: modelData.card }
                                        }
                                        Rectangle {
                                            anchors.right: parent.right
                                            anchors.rightMargin: 10
                                            anchors.verticalCenter: parent.verticalCenter
                                            width: 20
                                            height: 20
                                            radius: 10
                                            color: Theme.accent
                                            opacity: 0.9
                                        }
                                        Rectangle {
                                            anchors.left: parent.left
                                            anchors.leftMargin: 10
                                            anchors.bottom: parent.bottom
                                            anchors.bottomMargin: 13
                                            width: parent.width * 0.42
                                            height: 5
                                            radius: 2.5
                                            color: Theme.textSecondary
                                            opacity: 0.6
                                        }
                                        Rectangle {
                                            anchors.left: parent.left
                                            anchors.leftMargin: 10
                                            anchors.top: parent.bottom
                                            anchors.topMargin: -9
                                            width: parent.width * 0.28
                                            height: 4
                                            radius: 2
                                            color: Theme.textMuted
                                            opacity: 0.7
                                        }
                                    }

                                    Text {
                                        anchors.left: parent.left
                                        anchors.leftMargin: 10
                                        anchors.bottom: parent.bottom
                                        anchors.bottomMargin: 20
                                        text: modelData.name
                                        color: Theme.textPrimary
                                        font.pixelSize: 12
                                        font.bold: true
                                    }
                                    Text {
                                        anchors.left: parent.left
                                        anchors.leftMargin: 10
                                        anchors.bottom: parent.bottom
                                        anchors.bottomMargin: 6
                                        text: modelData.tagline
                                        color: Theme.textMuted
                                        font.pixelSize: 9
                                    }
                                    AppIcon {
                                        visible: skinCard.active
                                        anchors.right: parent.right
                                        anchors.rightMargin: 9
                                        anchors.bottom: parent.bottom
                                        anchors.bottomMargin: 8
                                        name: "check"
                                        size: 13
                                        color: Theme.accent
                                    }

                                    MouseArea {
                                        id: skinMa
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: {
                                            appSettings.skin = modelData.id
                                            view.toastRequested("Skin set to " + modelData.name, "palette")
                                        }
                                    }
                                }
                            }
                        }
                    }

                    SectionCard {
                        visible: view.tab === "appearance"
                        Layout.fillWidth: true
                        title: "Accent Color"
                        subtitle: "Drives highlights, controls, glows and every visualizer."
                        icon: "sparkles"

                        Flow {
                            Layout.fillWidth: true
                            spacing: 10

                            Repeater {
                                model: view.accentPresets
                                delegate: Item {
                                    id: swatch
                                    readonly property bool active: appSettings.accentColor.toLowerCase() === modelData.toLowerCase()
                                    width: 32
                                    height: 32

                                    Rectangle {
                                        anchors.fill: parent
                                        radius: 16
                                        color: "transparent"
                                        border.color: Theme.textPrimary
                                        border.width: swatch.active ? 2 : 0
                                    }
                                    Rectangle {
                                        anchors.centerIn: parent
                                        width: 22
                                        height: 22
                                        radius: 11
                                        color: modelData
                                        scale: swMa.pressed ? 0.88 : (swMa.containsMouse ? 1.12 : 1.0)
                                        Behavior on scale { NumberAnimation { duration: 110; easing.type: Easing.OutCubic } }
                                    }
                                    MouseArea {
                                        id: swMa
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: appSettings.accentColor = modelData
                                    }
                                    ToolTip.visible: swMa.containsMouse
                                    ToolTip.text: modelData
                                    ToolTip.delay: 400
                                }
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10
                            PillButton {
                                text: "Custom Color…"
                                icon: "palette"
                                compact: true
                                onClicked: view.pickAccentColor()
                            }
                            Text {
                                text: "Current  " + appSettings.accentColor.toUpperCase()
                                color: Theme.textMuted
                                font.pixelSize: 11
                                font.family: "Consolas"
                            }
                        }
                    }

                    SectionCard {
                        visible: view.tab === "appearance"
                        Layout.fillWidth: true
                        title: "Surface & Motion"
                        subtitle: "Control the ambience and how dense the interface feels."
                        icon: "layers"

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 14
                            SettingLabel {
                                title: "Ambient aurora"
                                subtitle: "Drifting, beat-reactive background glow behind the interface."
                            }
                            StyledSwitch {
                                checked: appSettings.ambientEnabled
                                onToggled: (checked) => appSettings.ambientEnabled = checked
                            }
                        }

                        Divider {}

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 14
                            SettingLabel {
                                title: "Glass opacity"
                                subtitle: "How opaque floating panels appear over the backdrop."
                            }
                            StyledSlider {
                                Layout.preferredWidth: 170
                                from: 0.25
                                to: 1.0
                                value: appSettings.glassOpacity
                                onMoved: (v) => appSettings.glassOpacity = v
                            }
                            Text {
                                Layout.preferredWidth: 38
                                horizontalAlignment: Text.AlignRight
                                text: view.formatPercent(appSettings.glassOpacity)
                                color: Theme.accent
                                font.pixelSize: 11
                                font.bold: true
                                font.family: "Consolas"
                            }
                        }

                        Divider {}

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 14
                            SettingLabel {
                                title: "List density"
                                subtitle: "Compact rows fit more tracks on screen."
                            }
                            PillTabs {
                                pillHeight: 30
                                fontSize: 11
                                tabs: [
                                    { key: "comfortable", label: "Comfortable" },
                                    { key: "compact", label: "Compact" }
                                ]
                                currentKey: appSettings.density
                                onSelected: (key) => appSettings.density = key
                            }
                        }
                    }

                    // ================= EQUALIZER ==================================
                    EqualizerPanel {
                        visible: view.tab === "equalizer"
                        Layout.fillWidth: true
                    }

                    // ================= VISUALIZER =================================
                    SectionCard {
                        visible: view.tab === "visualizer"
                        Layout.fillWidth: true
                        title: "Visualizer Modes"
                        subtitle: "Choose the default stage for the visualizer."
                        icon: "activity"

                        GridLayout {
                            Layout.fillWidth: true
                            columns: 2
                            columnSpacing: 8
                            rowSpacing: 8

                            Repeater {
                                model: view.vizModes
                                delegate: Rectangle {
                                    id: modeCard
                                    readonly property bool active: index === appSettings.visualizerMode
                                    readonly property bool hovered: modeMa.containsMouse
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 56
                                    radius: 14
                                    color: active ? Theme.accentSoft : Theme.withAlpha(Theme.bgSurface, 0.75)
                                    border.color: active ? Theme.accent : (hovered ? Theme.borderStrong : Theme.borderSubtle)
                                    border.width: active ? 1.5 : 1
                                    Behavior on color { ColorAnimation { duration: 130 } }

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 10
                                        anchors.rightMargin: 10
                                        spacing: 10

                                        Rectangle {
                                            Layout.preferredWidth: 32
                                            Layout.preferredHeight: 32
                                            radius: 10
                                            color: modeCard.active ? Theme.accent : Theme.withAlpha(Theme.bgCard, 0.9)
                                            AppIcon {
                                                anchors.centerIn: parent
                                                name: modelData.icon
                                                size: 15
                                                color: modeCard.active ? Theme.textOnAccent : Theme.textSecondary
                                            }
                                        }
                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 0
                                            Text {
                                                Layout.fillWidth: true
                                                text: modelData.label
                                                color: modeCard.active ? Theme.accent : Theme.textPrimary
                                                font.pixelSize: 12
                                                font.bold: true
                                                elide: Text.ElideRight
                                            }
                                            Text {
                                                Layout.fillWidth: true
                                                text: modelData.desc
                                                color: Theme.textMuted
                                                font.pixelSize: 10
                                                elide: Text.ElideRight
                                            }
                                        }
                                        AppIcon {
                                            visible: modeCard.active
                                            name: "check"
                                            size: 14
                                            color: Theme.accent
                                        }
                                    }

                                    MouseArea {
                                        id: modeMa
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: appSettings.visualizerMode = index
                                    }
                                }
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            PillButton {
                                text: "Open Visualizer Stage"
                                icon: "orbit"
                                variant: "primary"
                                compact: true
                                onClicked: view.openVisualizerRequested()
                            }
                        }
                    }

                    SectionCard {
                        visible: view.tab === "visualizer"
                        Layout.fillWidth: true
                        title: "Audio Response"
                        subtitle: "Tune how strongly the stage reacts to your music."
                        icon: "zap"

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 14
                            SettingLabel {
                                title: "Sensitivity"
                                subtitle: "Boost or soften the visual reaction."
                            }
                            StyledSlider {
                                Layout.preferredWidth: 170
                                from: 0.4
                                to: 3.0
                                value: appSettings.visualizerSensitivity
                                onMoved: (v) => appSettings.visualizerSensitivity = v
                            }
                            Text {
                                Layout.preferredWidth: 42
                                horizontalAlignment: Text.AlignRight
                                text: appSettings.visualizerSensitivity.toFixed(2) + "×"
                                color: Theme.accent
                                font.pixelSize: 11
                                font.bold: true
                                font.family: "Consolas"
                            }
                        }

                        Divider {}

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 14
                            SettingLabel {
                                title: "Visual curve"
                                subtitle: "Shapes how the visualizer reacts — independent of the audio equalizer."
                            }
                            StyledComboBox {
                                Layout.preferredWidth: 170
                                implicitHeight: 36
                                options: [
                                    { id: "Flat", label: "Flat" },
                                    { id: "Bass Boost", label: "Bass Boost" },
                                    { id: "Vocal", label: "Vocal Focus" },
                                    { id: "Treble Sparkle", label: "Treble Sparkle" }
                                ]
                                currentId: appSettings.visualizerProfile
                                onSelected: (id) => appSettings.visualizerProfile = id
                            }
                        }

                        Divider {}

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 14
                            SettingLabel {
                                title: "HUD overlay"
                                subtitle: "Show track info and the mode badge on the visualizer stage."
                            }
                            StyledSwitch {
                                checked: appSettings.visualizerHud
                                onToggled: (checked) => appSettings.visualizerHud = checked
                            }
                        }
                    }

                    // ================= PLAYBACK ===================================
                    SectionCard {
                        visible: view.tab === "playback"
                        Layout.fillWidth: true
                        title: "Playback"
                        subtitle: "Sound, speed and queue behaviour."
                        icon: "disc"

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 14
                            SettingLabel {
                                title: "Playback speed"
                                subtitle: "Slow down or speed up the current track."
                            }
                            StyledSlider {
                                Layout.preferredWidth: 180
                                from: 0.5
                                to: 2.0
                                stepSize: 0.05
                                value: appSettings.playbackRate
                                onMoved: (v) => appSettings.playbackRate = v
                            }
                            Text {
                                Layout.preferredWidth: 46
                                horizontalAlignment: Text.AlignRight
                                text: appSettings.playbackRate.toFixed(2) + "×"
                                color: Theme.accent
                                font.pixelSize: 11
                                font.bold: true
                                font.family: "Consolas"
                            }
                            PillButton {
                                visible: Math.abs(appSettings.playbackRate - 1.0) > 0.001
                                text: "Reset"
                                compact: true
                                variant: "ghost"
                                onClicked: appSettings.playbackRate = 1.0
                            }
                        }

                        Divider {}

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 14
                            SettingLabel {
                                title: "Audio output"
                                subtitle: "Choose which device Sonora plays through."
                            }
                            StyledComboBox {
                                Layout.preferredWidth: 230
                                implicitHeight: 36
                                options: view.deviceOptions
                                currentId: audioEngine.currentDeviceId
                                placeholder: "System default"
                                onSelected: (id) => audioEngine.setAudioDevice(id)
                            }
                            IconButton {
                                diameter: 34
                                variant: "solid"
                                iconName: "refresh"
                                tip: "Refresh audio devices"
                                onClicked: audioEngine.refreshAudioDevices()
                            }
                        }

                        Divider {}

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 14
                            SettingLabel {
                                title: "Shuffle"
                                subtitle: "Play the queue in a random order."
                            }
                            StyledSwitch {
                                checked: appSettings.shuffle
                                onToggled: (checked) => appSettings.shuffle = checked
                            }
                        }

                        Divider {}

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 14
                            SettingLabel {
                                title: "Repeat"
                                subtitle: "Repeat off, the whole queue, or the current track."
                            }
                            PillTabs {
                                pillHeight: 30
                                fontSize: 11
                                tabs: [
                                    { key: "0", label: "Off" },
                                    { key: "1", label: "All" },
                                    { key: "2", label: "One" }
                                ]
                                currentKey: String(appSettings.repeatMode)
                                onSelected: (key) => appSettings.repeatMode = parseInt(key)
                            }
                        }
                    }

                    // ================= LIBRARY ====================================
                    SectionCard {
                        visible: view.tab === "library"
                        Layout.fillWidth: true
                        title: "Music Folders"
                        subtitle: "Sonora scans these folders and keeps the library in sync."
                        icon: "folder"

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 6

                            Repeater {
                                model: libraryScanner.watchFolders
                                delegate: Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 40
                                    radius: 11
                                    color: Theme.withAlpha(Theme.bgSurface, 0.8)
                                    border.color: Theme.borderSubtle
                                    border.width: 1

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 10
                                        anchors.rightMargin: 4
                                        spacing: 8
                                        AppIcon {
                                            name: "folder"
                                            size: 15
                                            color: Theme.accent
                                        }
                                        Text {
                                            Layout.fillWidth: true
                                            text: modelData
                                            color: Theme.textPrimary
                                            font.pixelSize: 12
                                            elide: Text.ElideMiddle
                                        }
                                        IconButton {
                                            diameter: 28
                                            iconSize: 14
                                            variant: "danger"
                                            iconName: "trash"
                                            tip: "Remove folder"
                                            onClicked: {
                                                libraryScanner.removeFolder(modelData)
                                                view.toastRequested("Folder removed", "trash")
                                            }
                                        }
                                    }
                                }
                            }

                            Text {
                                visible: libraryScanner.watchFolders.length === 0
                                text: "No folders yet — add a music folder to get started."
                                color: Theme.textMuted
                                font.pixelSize: 12
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            PillButton {
                                text: "Add Folder"
                                icon: "folder"
                                variant: "primary"
                                compact: true
                                onClicked: view.pickAndAddFolder()
                            }
                            PillButton {
                                text: "Import Files"
                                icon: "upload"
                                compact: true
                                onClicked: view.pickAndImportFiles()
                            }
                            PillButton {
                                text: libraryScanner.scanning ? "Scanning…" : "Scan Now"
                                icon: "refresh"
                                compact: true
                                enabled: !libraryScanner.scanning
                                onClicked: {
                                    libraryScanner.scanAllFolders()
                                    view.toastRequested("Scanning library…", "refresh")
                                }
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            visible: libraryScanner.scanning
                            spacing: 8
                            Rectangle {
                                width: 7
                                height: 7
                                radius: 4
                                color: Theme.accent
                                SequentialAnimation on opacity {
                                    running: libraryScanner.scanning && view.visible
                                             && Window.window !== null && Window.window.visible
                                             && Window.window.visibility !== Window.Minimized
                                    loops: Animation.Infinite
                                    NumberAnimation { from: 1; to: 0.25; duration: 620; easing.type: Easing.InOutSine }
                                    NumberAnimation { from: 0.25; to: 1; duration: 620; easing.type: Easing.InOutSine }
                                }
                            }
                            Text {
                                text: "Discovering music… " + libraryScanner.scannedCount + " files checked"
                                color: Theme.textSecondary
                                font.pixelSize: 11
                            }
                        }

                        Text {
                            text: "Supported formats: MP3 · FLAC · WAV · OGG · M4A · AAC · OPUS · WMA · AIFF"
                            color: Theme.textMuted
                            font.pixelSize: 10
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }
                    }

                    // ================= GENERAL ====================================
                    SectionCard {
                        visible: view.tab === "general"
                        Layout.fillWidth: true
                        title: "System"
                        subtitle: "Tray behaviour and compact mode."
                        icon: "settings"

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 14
                            SettingLabel {
                                title: "Minimize to tray"
                                subtitle: "Closing the window keeps Sonora playing in the system tray."
                            }
                            StyledSwitch {
                                checked: appSettings.minimizeToTray
                                onToggled: (checked) => appSettings.minimizeToTray = checked
                            }
                        }

                        Divider {}

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 14
                            SettingLabel {
                                title: "Hardware acceleration"
                                subtitle: "Enable GPU rendering (Direct3D 11) for smoother animations and visualizers. When off, Sonora uses software rendering for significantly lower RAM usage."
                            }
                            StyledSwitch {
                                checked: appSettings.hardwareAcceleration
                                onToggled: (checked) => appSettings.hardwareAcceleration = checked
                            }
                        }

                        Rectangle {
                            visible: appSettings.hardwareAcceleration !== appSettings.activeHardwareAcceleration
                            Layout.fillWidth: true
                            implicitHeight: restartRow.implicitHeight + 16
                            radius: 12
                            color: Theme.accentSoft
                            border.color: Theme.accentA(0.45)
                            border.width: 1

                            RowLayout {
                                id: restartRow
                                anchors.fill: parent
                                anchors.leftMargin: 12
                                anchors.rightMargin: 10
                                spacing: 10
                                AppIcon {
                                    name: "info"
                                    size: 15
                                    color: Theme.accent
                                }
                                Text {
                                    Layout.fillWidth: true
                                    wrapMode: Text.WordWrap
                                    text: "Restart Sonora to switch to "
                                          + (appSettings.hardwareAcceleration ? "hardware acceleration (GPU)." : "software rendering (low RAM).")
                                    color: Theme.textPrimary
                                    font.pixelSize: 11
                                }
                                PillButton {
                                    text: "Restart Now"
                                    icon: "refresh"
                                    variant: "primary"
                                    compact: true
                                    onClicked: appSettings.restartApplication()
                                }
                            }
                        }

                        Divider {}

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 14
                            SettingLabel {
                                title: "Mini player"
                                subtitle: "A compact always-on-top window. Shrinking below 560×440 also switches automatically."
                            }
                            PillButton {
                                text: "Enter Mini Player"
                                icon: "minimize-2"
                                compact: true
                                onClicked: view.miniModeRequested()
                            }
                        }
                    }

                    SectionCard {
                        visible: view.tab === "general"
                        Layout.fillWidth: true
                        title: "Keyboard Shortcuts"
                        subtitle: "Everything important is one keystroke away."
                        icon: "zap"

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            Repeater {
                                model: view.shortcutList
                                delegate: RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 12
                                    KeyCap { label: modelData.keys }
                                    Text {
                                        Layout.fillWidth: true
                                        text: modelData.desc
                                        color: Theme.textSecondary
                                        font.pixelSize: 12
                                    }
                                }
                            }
                        }
                    }

                    SectionCard {
                        visible: view.tab === "general"
                        Layout.fillWidth: true
                        title: "About Sonora"
                        icon: "music"

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 12
                            AppLogo {
                                size: 48
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Text {
                                    text: "Sonora 1.0"
                                    color: Theme.textPrimary
                                    font.pixelSize: 15
                                    font.bold: true
                                }
                                Text {
                                    text: "A local-first music player built with Qt 6 & QML."
                                    color: Theme.textSecondary
                                    font.pixelSize: 12
                                }
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: "Your music never leaves this device. Artwork and metadata are cached locally in your app data folder, and your library, playlists and settings stay in a local SQLite database."
                            color: Theme.textMuted
                            font.pixelSize: 11
                        }
                    }

                    Item { Layout.preferredHeight: 8 }
                }
            }

            StylizedScrollBar {
                flickable: scroll.contentItem
                anchors.top: scroll.top
                anchors.bottom: scroll.bottom
                anchors.right: parent.right
            }

            MiddleClickScroller {
                flickable: scroll.contentItem
                anchors.fill: parent
            }
        }
    }

    // ---- Inline building blocks ---------------------------------------------
    component SettingLabel: ColumnLayout {
        id: sl
        property string title: ""
        property string subtitle: ""
        Layout.fillWidth: true
        spacing: 2
        Text {
            text: sl.title
            color: Theme.textPrimary
            font.pixelSize: 13
            font.bold: true
        }
        Text {
            visible: sl.subtitle.length > 0
            Layout.fillWidth: true
            text: sl.subtitle
            color: Theme.textMuted
            font.pixelSize: 11
            wrapMode: Text.WordWrap
        }
    }

    component Divider: Rectangle {
        Layout.fillWidth: true
        height: 1
        color: Theme.borderSubtle
    }

    component KeyCap: Rectangle {
        id: cap
        property string label: ""
        implicitWidth: capText.implicitWidth + 18
        implicitHeight: 24
        radius: 7
        color: Theme.withAlpha(Theme.bgSurface, 0.9)
        border.color: Theme.borderStrong
        border.width: 1
        Text {
            id: capText
            anchors.centerIn: parent
            text: cap.label
            color: Theme.textPrimary
            font.pixelSize: 10
            font.bold: true
            font.family: "Consolas"
        }
    }
}
