import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Immersive visualizer stage: 8 built-in modes + portable cross-platform .qsb
// 3D shaders with unlimited grouped typed controls (sliders, toggles, choices,
// color pickers) generated automatically from each preset's manifest.
Item {
    id: view

    readonly property var modes: [
        { label: "Neon Bars",   icon: "bar-chart", desc: "Mirrored spectrum bars with neon reflections" },
        { label: "Wave Ribbon", icon: "activity",  desc: "Layered silk ribbons riding the frequencies" },
        { label: "Solar Ring",  icon: "sun",       desc: "A pulsing sun with rotating spectrum rays" },
        { label: "Starburst",   icon: "sparkles",  desc: "Radiant spikes bursting to the beat" },
        { label: "Synthwave",   icon: "sunset",    desc: "Retro horizon, striped sun and a rolling grid" },
        { label: "Orbital",     icon: "orbit",     desc: "Planets circling a spectrum-powered core" },
        { label: "Aurora Flow", icon: "waves",     desc: "Luminous curtains dancing across the night sky" },
        { label: "Pulse Grid",  icon: "grid",      desc: "A living grid of cells reacting to every band" }
    ]

    readonly property int currentMode: Math.max(0, Math.min(view.modes.length - 1, appSettings.visualizerMode))
    readonly property var shaderPresets: shaderPresetManager.presets
    readonly property bool liveMode: shaderPresetManager.liveActive
    readonly property bool shaderSelected: view.liveMode || appSettings.visualizerShaderId.length > 0
    readonly property var activeShader: {
        if (view.liveMode) return shaderPresetManager.livePreset
        if (!appSettings.visualizerShaderId.length) return null
        var list = view.shaderPresets
        for (var i = 0; i < list.length; ++i) {
            if (list[i].id === appSettings.visualizerShaderId) return list[i]
        }
        return null
    }
    readonly property bool shaderRunning: view.activeShader !== null && appSettings.activeHardwareAcceleration
    readonly property bool shaderNeedsGpu: view.activeShader !== null && !appSettings.activeHardwareAcceleration

    // Only show parameters explicitly marked "exposed": true so Sonora stays clean.
    // All remaining controls live inside Sonora Visualizer Studio!
    readonly property var exposedCounts: {
        if (!view.activeShader || !view.activeShader.params) return { exposed: 0, total: 0 }
        var exp = 0
        var params = view.activeShader.params
        for (var i = 0; i < params.length; ++i) {
            if (params[i].exposed !== false) exp++
        }
        return { exposed: exp, total: params.length }
    }

    readonly property var groupedParams: {
        if (!view.activeShader || !view.activeShader.params) return []
        var order = []
        var buckets = {}
        var params = view.activeShader.params
        for (var i = 0; i < params.length; ++i) {
            var p = params[i]
            if (p.exposed === false) continue
            var g = p.group && p.group.length > 0 ? p.group : "Controls"
            if (!buckets[g]) {
                buckets[g] = []
                order.push(g)
            }
            buckets[g].push(p)
        }
        var out = []
        for (var j = 0; j < order.length; ++j) {
            out.push({ group: order[j], items: buckets[order[j]] })
        }
        return out
    }

    readonly property string badgeIcon: view.activeShader ? view.activeShader.icon : view.modes[view.currentMode].icon
    readonly property string badgeLabel: view.activeShader ? view.activeShader.name : view.modes[view.currentMode].label
    readonly property string badgeDesc: view.activeShader ? view.activeShader.description : view.modes[view.currentMode].desc

    property bool showKnobs: true
    property int paramSyncTick: 0
    property string statusHint: ""

    readonly property bool dockRevealed: dockZoneHover.hovered || dockPanelHover.hovered
                                         || curveCombo.open || sensitivitySlider.pressed

    Connections {
        target: shaderPresetManager
        function onParamsChanged(id) {
            if (view.activeShader && id === view.activeShader.id) view.paramSyncTick++
        }
    }

    Timer {
        id: hintClearTimer
        interval: 2600
        onTriggered: view.statusHint = ""
    }

    function flashHint(msg) {
        view.statusHint = msg
        hintClearTimer.restart()
    }

    function currentFloatFor(paramDef) {
        var _t = view.paramSyncTick
        if (!view.activeShader) return paramDef.defaultValue
        var bank = Math.floor(paramDef.slot / 4)
        var lane = paramDef.slot % 4
        var vec = shaderPresetManager.paramBank(view.activeShader.id, bank)
        return lane === 0 ? vec.x : (lane === 1 ? vec.y : (lane === 2 ? vec.z : vec.w))
    }

    function currentFloatYFor(paramDef) {
        var _t = view.paramSyncTick
        if (!view.activeShader) return 0
        var s = paramDef.slot + 1
        var bank = Math.floor(s / 4)
        var lane = s % 4
        var vec = shaderPresetManager.paramBank(view.activeShader.id, bank)
        return lane === 0 ? vec.x : (lane === 1 ? vec.y : (lane === 2 ? vec.z : vec.w))
    }

    function currentColorFor(paramDef) {
        var _t = view.paramSyncTick
        if (!view.activeShader) return paramDef.defaultColor
        return shaderPresetManager.colorSlot(view.activeShader.id, paramDef.slot).toString()
    }

    function choiceOptions(arr) {
        var out = []
        if (!arr) return out
        for (var i = 0; i < arr.length; ++i) {
            out.push({ id: String(i), label: arr[i] })
        }
        return out
    }

    function importShaderPreset() {
        var url = nativeDialogs.pickShaderFile("Import shader preset (.qsb or preset.json)")
        if (url.toString().length === 0) return
        var id = shaderPresetManager.importPresetFromUrl(url)
        if (id.length > 0) {
            shaderPresetManager.stopLivePreview()
            appSettings.visualizerShaderId = id
            view.showKnobs = true
            view.flashHint("Shader preset imported")
        } else {
            view.flashHint("Could not import preset")
        }
    }

    // ---- Stage Canvas: Built-in OR Lazy-Loaded 3D Shader --------------------
    VisualizerCanvas {
        anchors.fill: parent
        visible: !view.shaderRunning
        mode: view.currentMode
    }

    Loader {
        id: shaderLoader
        anchors.fill: parent
        active: view.shaderRunning
        sourceComponent: ShaderStage {
            presetId: view.activeShader ? view.activeShader.id : ""
            qsbUrl: view.activeShader ? view.activeShader.qsbUrl : ""
        }
    }

    // Friendly prompt when a 3D shader is picked while in Software rendering mode
    GlassPanel {
        visible: view.shaderNeedsGpu
        anchors.centerIn: parent
        width: Math.min(440, view.width - 48)
        implicitHeight: gpuCol.implicitHeight + 36
        tint: Theme.bgCard
        baseOpacity: 0.78
        opacityRange: 0.22
        z: 6

        ColumnLayout {
            id: gpuCol
            anchors.fill: parent
            anchors.margins: 18
            spacing: 10

            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                Rectangle {
                    width: 34; height: 34; radius: 11
                    color: Theme.accentSoft
                    AppIcon {
                        anchors.centerIn: parent
                        name: "sparkles"
                        size: 16
                        color: Theme.accent
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 1
                    Text {
                        text: view.activeShader ? (view.activeShader.name + " requires GPU mode") : "GPU mode required"
                        color: Theme.textPrimary
                        font.pixelSize: 14
                        font.bold: true
                    }
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: "Custom 3D .qsb shaders run on Direct3D 11 / Vulkan / Metal. Enable Hardware acceleration to launch this shader."
                        color: Theme.textSecondary
                        font.pixelSize: 11
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Item { Layout.fillWidth: true }
                PillButton {
                    text: "Use Built-in"
                    variant: "ghost"
                    compact: true
                    onClicked: {
                        shaderPresetManager.stopLivePreview()
                        appSettings.visualizerShaderId = ""
                    }
                }
                PillButton {
                    text: "Enable GPU & Restart"
                    icon: "zap"
                    variant: "primary"
                    compact: true
                    onClicked: {
                        appSettings.hardwareAcceleration = true
                        appSettings.restartApplication()
                    }
                }
            }
        }
    }

    // ---- HUD: now playing + engine ------------------------------------------
    RowLayout {
        visible: appSettings.visualizerHud
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.leftMargin: 22
        anchors.rightMargin: 22
        anchors.topMargin: 18
        spacing: 12

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2

            Row {
                spacing: 8
                Rectangle {
                    width: 7; height: 7; radius: 4
                    color: audioEngine.isPlaying ? Theme.accent : Theme.textMuted
                    anchors.verticalCenter: parent.verticalCenter
                }
                Text {
                    text: audioEngine.currentTrackId > 0 ? "NOW PLAYING" : "SONORA VISUALIZER"
                    color: Theme.textSecondary
                    font.pixelSize: 10
                    font.bold: true
                    font.letterSpacing: 1.8
                }
            }
            Text {
                Layout.fillWidth: true
                text: audioEngine.currentTrackId > 0 ? audioEngine.currentTitle : view.badgeLabel
                color: Theme.textPrimary
                font.pixelSize: 22
                font.bold: true
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignLeft
            }
            Text {
                Layout.fillWidth: true
                text: audioEngine.currentTrackId > 0
                      ? audioEngine.currentArtist + (audioEngine.currentAlbum.length > 0 ? "  ·  " + audioEngine.currentAlbum : "")
                      : view.badgeDesc
                color: Theme.textSecondary
                font.pixelSize: 12
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignLeft
            }
        }

        ColumnLayout {
            Layout.alignment: Qt.AlignTop
            spacing: 6

            Rectangle {
                Layout.alignment: Qt.AlignRight
                width: badgeRow.implicitWidth + 20
                height: 28
                radius: 14
                color: Theme.withAlpha(Theme.bgElevated, 0.7)
                border.color: Theme.accentMedium
                border.width: 1
                Row {
                    id: badgeRow
                    anchors.centerIn: parent
                    spacing: 7
                    AppIcon {
                        name: view.badgeIcon
                        size: 13
                        color: Theme.accent
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    Text {
                        text: view.badgeLabel
                        color: Theme.textPrimary
                        font.pixelSize: 11
                        font.bold: true
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
            }

            Rectangle {
                Layout.alignment: Qt.AlignRight
                width: engineRow.implicitWidth + 16
                height: 22
                radius: 11
                color: Theme.withAlpha(Theme.bgWindow, 0.55)
                border.color: Theme.borderSubtle
                border.width: 1
                Row {
                    id: engineRow
                    anchors.centerIn: parent
                    spacing: 6
                    AppIcon {
                        name: "zap"
                        size: 11
                        color: view.shaderRunning ? Theme.accent : (spectrumAnalyzer.realFftActive ? Theme.accent : Theme.warning)
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    Text {
                        text: view.liveMode ? "LIVE STUDIO · GPU"
                                            : (view.shaderRunning ? "QSB SHADER · GPU"
                                                                  : (spectrumAnalyzer.realFftActive ? "REAL FFT ENGINE" : "WAVE ENGINE"))
                        color: Theme.textSecondary
                        font.pixelSize: 9
                        font.bold: true
                        font.letterSpacing: 1.2
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
            }
        }
    }

    // ---- Floating control dock ----------------------------------------------
    Item {
        id: dockZone
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: dockPanel.height + 36
        z: 9

        HoverHandler { id: dockZoneHover }
    }

    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 11
        width: 46; height: 4; radius: 2
        z: 8
        color: dockZoneHover.hovered ? Theme.accentA(0.8) : Theme.accentA(0.42)
        opacity: view.dockRevealed ? 0.0 : 1.0
        visible: opacity > 0.001
        Behavior on opacity { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
        Behavior on color { ColorAnimation { duration: 140 } }
    }

    GlassPanel {
        id: dockPanel
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: 18
        anchors.rightMargin: 18
        anchors.bottomMargin: 18
        implicitHeight: Math.min(view.height - 96, dockCol.implicitHeight + 28)
        radius: Theme.radiusLg
        tint: Theme.bgElevated
        baseOpacity: 0.38
        opacityRange: 0.45
        z: 10
        enabled: view.dockRevealed
        visible: view.dockRevealed || opacity > 0.001
        opacity: view.dockRevealed ? 1.0 : 0.0
        Behavior on opacity { NumberAnimation { duration: 190; easing.type: Easing.OutCubic } }
        transform: Translate {
            y: view.dockRevealed ? 0 : 26
            Behavior on y { NumberAnimation { duration: 210; easing.type: Easing.OutCubic } }
        }

        HoverHandler { id: dockPanelHover }

        ColumnLayout {
            id: dockCol
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 14
            spacing: 10

            // Built-in mode chips + 3D shader preset chips
            Flow {
                id: chipFlow
                Layout.fillWidth: true
                Layout.preferredHeight: childrenRect.height
                spacing: 6

                Repeater {
                    model: view.modes
                    delegate: Rectangle {
                        id: chip
                        readonly property bool active: !view.activeShader && index === view.currentMode
                        readonly property bool hovered: chipMa.containsMouse
                        width: chipRow.implicitWidth + 24
                        height: 32
                        radius: 16
                        color: active ? Theme.accent : (hovered ? Theme.bgCardHover : Theme.withAlpha(Theme.bgSurface, 0.72))
                        border.color: active ? "transparent" : Theme.borderSubtle
                        border.width: 1
                        scale: chipMa.pressed ? 0.95 : 1.0
                        Behavior on color { ColorAnimation { duration: 140 } }
                        Behavior on scale { NumberAnimation { duration: 100 } }

                        Row {
                            id: chipRow
                            anchors.centerIn: parent
                            spacing: 6
                            AppIcon {
                                name: modelData.icon
                                size: 13
                                color: chip.active ? Theme.textOnAccent : Theme.textSecondary
                                anchors.verticalCenter: parent.verticalCenter
                            }
                            Text {
                                text: modelData.label
                                color: chip.active ? Theme.textOnAccent : Theme.textPrimary
                                font.pixelSize: 11
                                font.bold: chip.active
                                anchors.verticalCenter: parent.verticalCenter
                            }
                        }

                        MouseArea {
                            id: chipMa
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                shaderPresetManager.stopLivePreview()
                                appSettings.visualizerShaderId = ""
                                appSettings.visualizerMode = index
                            }
                        }
                    }
                }

                Item {
                    width: shaderTag.implicitWidth + 12
                    height: 32
                    Text {
                        id: shaderTag
                        anchors.centerIn: parent
                        text: "·  3D SHADERS"
                        color: Theme.accent
                        font.pixelSize: 9
                        font.bold: true
                        font.letterSpacing: 1.1
                    }
                }

                Repeater {
                    model: view.shaderPresets
                    delegate: Rectangle {
                        id: sChip
                        readonly property bool active: view.activeShader !== null && view.activeShader.id === modelData.id
                        readonly property bool hovered: sChipMa.containsMouse
                        width: sChipRow.implicitWidth + 24
                        height: 32
                        radius: 16
                        color: active ? Theme.accent : (hovered ? Theme.bgCardHover : Theme.accentSoft)
                        border.color: active ? "transparent" : Theme.accentA(0.45)
                        border.width: 1
                        scale: sChipMa.pressed ? 0.95 : 1.0
                        Behavior on color { ColorAnimation { duration: 140 } }
                        Behavior on scale { NumberAnimation { duration: 100 } }

                        Row {
                            id: sChipRow
                            anchors.centerIn: parent
                            spacing: 6
                            AppIcon {
                                name: modelData.icon
                                size: 13
                                color: sChip.active ? Theme.textOnAccent : Theme.accent
                                anchors.verticalCenter: parent.verticalCenter
                            }
                            Text {
                                text: modelData.name
                                color: sChip.active ? Theme.textOnAccent : Theme.textPrimary
                                font.pixelSize: 11
                                font.bold: true
                                anchors.verticalCenter: parent.verticalCenter
                            }
                        }

                        MouseArea {
                            id: sChipMa
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                shaderPresetManager.stopLivePreview()
                                appSettings.visualizerShaderId = modelData.id
                                view.showKnobs = true
                            }
                        }
                    }
                }
            }

            // Clean curated quick controls (ONLY parameters marked exposed in Studio!)
            Rectangle {
                visible: view.activeShader !== null && view.showKnobs
                Layout.fillWidth: true
                Layout.preferredHeight: view.groupedParams.length > 0
                                        ? Math.min(200, knobsScrollContent.implicitHeight + 48)
                                        : 46
                radius: 14
                color: Theme.withAlpha(Theme.bgWindow, 0.45)
                border.color: Theme.accentA(0.32)
                border.width: 1

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 6

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        AppIcon { name: "sparkles"; size: 13; color: Theme.accent }
                        Text {
                            text: {
                                if (!view.activeShader) return ""
                                var hidden = view.exposedCounts.total - view.exposedCounts.exposed
                                if (view.exposedCounts.exposed === 0)
                                    return view.activeShader.name + "  ·  all controls in Studio"
                                return view.activeShader.name + "  ·  " + view.exposedCounts.exposed + " quick controls"
                                       + (hidden > 0 ? ("  (" + hidden + " more in Studio)") : "")
                            }
                            color: Theme.textPrimary
                            font.pixelSize: 11
                            font.bold: true
                        }
                        Text {
                            visible: view.statusHint.length > 0
                            text: "·  " + view.statusHint
                            color: Theme.accent
                            font.pixelSize: 11
                        }
                        Item { Layout.fillWidth: true }
                        PillButton {
                            visible: view.activeShader !== null && !view.liveMode
                            text: "Edit in Studio"
                            icon: "edit"
                            compact: true
                            variant: "primary"
                            onClicked: {
                                if (!shaderPresetManager.launchEditor(view.activeShader.id)) {
                                    view.flashHint("sonora-viz-editor not found")
                                }
                            }
                        }
                        PillButton {
                            visible: view.activeShader !== null && !view.liveMode
                            text: "Reset"
                            compact: true
                            variant: "ghost"
                            onClicked: {
                                shaderPresetManager.resetPresetParams(view.activeShader.id)
                                view.flashHint("Controls reset")
                            }
                        }
                        PillButton {
                            visible: view.activeShader !== null && !view.activeShader.builtin && !view.liveMode
                            text: "Delete"
                            icon: "trash"
                            compact: true
                            variant: "ghost"
                            onClicked: {
                                var id = view.activeShader.id
                                appSettings.visualizerShaderId = ""
                                shaderPresetManager.deletePreset(id)
                                view.flashHint("Preset deleted")
                            }
                        }
                    }

                    ScrollView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        contentWidth: availableWidth

                        ColumnLayout {
                            id: knobsScrollContent
                            width: parent.width
                            spacing: 10

                            Repeater {
                                model: view.groupedParams
                                delegate: ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 6

                                    Text {
                                        text: modelData.group.toUpperCase()
                                        color: Theme.accent
                                        font.pixelSize: 9
                                        font.bold: true
                                        font.letterSpacing: 1.4
                                    }

                                    GridLayout {
                                        Layout.fillWidth: true
                                        columns: view.width > 960 ? 4 : 2
                                        columnSpacing: 16
                                        rowSpacing: 8

                                        Repeater {
                                            model: modelData.items
                                            delegate: Item {
                                                id: paramCell
                                                readonly property var p: modelData
                                                Layout.fillWidth: true
                                                implicitHeight: p.type === "float" ? floatCol.implicitHeight : rowCtrl.implicitHeight

                                                // FLOAT SLIDER
                                                ColumnLayout {
                                                    id: floatCol
                                                    visible: paramCell.p.type === "float"
                                                    anchors.fill: parent
                                                    spacing: 2
                                                    readonly property real curVal: view.currentFloatFor(paramCell.p)
                                                    RowLayout {
                                                        Layout.fillWidth: true
                                                        Text {
                                                            Layout.fillWidth: true
                                                            text: paramCell.p.label
                                                            color: Theme.textSecondary
                                                            font.pixelSize: 10
                                                            font.bold: true
                                                            elide: Text.ElideRight
                                                        }
                                                        Text {
                                                            text: floatCol.curVal.toFixed(paramCell.p.step < 0.05 ? 2 : 2)
                                                            color: Theme.accent
                                                            font.pixelSize: 10
                                                            font.family: "Consolas"
                                                        }
                                                    }
                                                    StyledSlider {
                                                        Layout.fillWidth: true
                                                        from: paramCell.p.min
                                                        to: paramCell.p.max
                                                        stepSize: paramCell.p.step
                                                        value: floatCol.curVal
                                                        onMoved: (v) => {
                                                            if (view.activeShader) {
                                                                shaderPresetManager.setParamValue(view.activeShader.id, paramCell.p.id, v)
                                                            }
                                                        }
                                                    }
                                                }

                                                // BOOL / CHOICE / COLOR / XY
                                                RowLayout {
                                                    id: rowCtrl
                                                    visible: paramCell.p.type !== "float"
                                                    anchors.left: parent.left
                                                    anchors.right: parent.right
                                                    anchors.verticalCenter: parent.verticalCenter
                                                    implicitHeight: 30
                                                    spacing: 8

                                                    Text {
                                                        Layout.fillWidth: true
                                                        text: paramCell.p.label
                                                        color: Theme.textSecondary
                                                        font.pixelSize: 10
                                                        font.bold: true
                                                        elide: Text.ElideRight
                                                    }

                                                    RowLayout {
                                                        visible: paramCell.p.type === "xy"
                                                        spacing: 6
                                                        readonly property real curX: view.currentFloatFor(paramCell.p)
                                                        readonly property real curY: view.currentFloatYFor(paramCell.p)
                                                        Text {
                                                            text: "X:" + parent.curX.toFixed(1) + " Y:" + parent.curY.toFixed(1)
                                                            color: Theme.accent
                                                            font.pixelSize: 9
                                                            font.family: "Consolas"
                                                        }
                                                        Rectangle {
                                                            width: 28; height: 28; radius: 7
                                                            color: Theme.withAlpha(Theme.bgSurface, 0.9)
                                                            border.color: Theme.borderStrong
                                                            border.width: 1
                                                            Rectangle { width: parent.width - 4; height: 1; anchors.centerIn: parent; color: Theme.withAlpha(Theme.textMuted, 0.35) }
                                                            Rectangle { width: 1; height: parent.height - 4; anchors.centerIn: parent; color: Theme.withAlpha(Theme.textMuted, 0.35) }
                                                            Rectangle {
                                                                width: 7; height: 7; radius: 4
                                                                color: Theme.accent
                                                                x: (parent.width - width) * (0.5 + 0.5 * Math.max(-1, Math.min(1, parent.parent.curX)))
                                                                y: (parent.height - height) * (0.5 - 0.5 * Math.max(-1, Math.min(1, parent.parent.curY)))
                                                            }
                                                            MouseArea {
                                                                anchors.fill: parent
                                                                cursorShape: Qt.CrossCursor
                                                                function pushPos(mx, my) {
                                                                    if (!view.activeShader) return
                                                                    var nx = Math.max(-1, Math.min(1, (mx / width) * 2 - 1))
                                                                    var ny = Math.max(-1, Math.min(1, 1 - (my / height) * 2))
                                                                    shaderPresetManager.setParamXY(view.activeShader.id, paramCell.p.id, nx, ny)
                                                                }
                                                                onPressed: (m) => pushPos(m.x, m.y)
                                                                onPositionChanged: (m) => { if (pressed) pushPos(m.x, m.y) }
                                                                onDoubleClicked: {
                                                                    if (view.activeShader) shaderPresetManager.setParamXY(view.activeShader.id, paramCell.p.id, 0, 0)
                                                                }
                                                            }
                                                        }
                                                    }

                                                    RowLayout {
                                                        visible: paramCell.p.type === "file"
                                                        spacing: 6
                                                        Text {
                                                            readonly property string fp: String(paramCell.p.filePath || "")
                                                            text: fp.length > 0 ? fp.split(/[\\/]/).pop() : "None"
                                                            color: fp.length > 0 ? Theme.textPrimary : Theme.textMuted
                                                            font.pixelSize: 10
                                                            elide: Text.ElideMiddle
                                                            Layout.maximumWidth: 96
                                                        }
                                                        PillButton {
                                                            text: "Pick…"
                                                            compact: true
                                                            variant: "solid"
                                                            onClicked: {
                                                                if (!view.activeShader) return
                                                                var picked = nativeDialogs.pickAssetFile(paramCell.p.fileKind || "any", "Choose " + paramCell.p.label)
                                                                if (picked.toString().length > 0) {
                                                                    shaderPresetManager.setFileParamValue(view.activeShader.id, paramCell.p.id, picked)
                                                                    view.flashHint("Updated " + paramCell.p.label)
                                                                }
                                                            }
                                                        }
                                                    }

                                                    StyledSwitch {
                                                        visible: paramCell.p.type === "bool"
                                                        checked: view.currentFloatFor(paramCell.p) >= 0.5
                                                        onToggled: (chk) => {
                                                            if (view.activeShader) {
                                                                shaderPresetManager.setParamValue(view.activeShader.id, paramCell.p.id, chk ? 1.0 : 0.0)
                                                            }
                                                        }
                                                    }

                                                    StyledComboBox {
                                                        visible: paramCell.p.type === "choice"
                                                        Layout.preferredWidth: 112
                                                        implicitHeight: 28
                                                        options: view.choiceOptions(paramCell.p.options)
                                                        currentId: String(Math.round(view.currentFloatFor(paramCell.p)))
                                                        onSelected: (id) => {
                                                            if (view.activeShader) {
                                                                shaderPresetManager.setParamValue(view.activeShader.id, paramCell.p.id, parseInt(id))
                                                            }
                                                        }
                                                    }

                                                    Rectangle {
                                                        visible: paramCell.p.type === "color"
                                                        readonly property string hexVal: view.currentColorFor(paramCell.p)
                                                        implicitWidth: cRow.implicitWidth + 14
                                                        height: 26
                                                        radius: 8
                                                        color: Theme.withAlpha(Theme.bgSurface, 0.9)
                                                        border.color: Theme.borderStrong
                                                        border.width: 1
                                                        Row {
                                                            id: cRow
                                                            anchors.centerIn: parent
                                                            spacing: 6
                                                            Rectangle {
                                                                width: 14; height: 14; radius: 4
                                                                color: parent.parent.hexVal
                                                                border.color: Theme.borderStrong
                                                                border.width: 1
                                                                anchors.verticalCenter: parent.verticalCenter
                                                            }
                                                            Text {
                                                                text: parent.parent.hexVal.toUpperCase()
                                                                color: Theme.textPrimary
                                                                font.pixelSize: 10
                                                                font.family: "Consolas"
                                                                anchors.verticalCenter: parent.verticalCenter
                                                            }
                                                        }
                                                        MouseArea {
                                                            anchors.fill: parent
                                                            cursorShape: Qt.PointingHandCursor
                                                            onClicked: {
                                                                if (!view.activeShader) return
                                                                var picked = nativeDialogs.pickColor(parent.hexVal)
                                                                if (picked.length > 0) {
                                                                    shaderPresetManager.setColorValue(view.activeShader.id, paramCell.p.id, picked)
                                                                }
                                                            }
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // Tuning controls + Studio actions
            Flow {
                id: tuningFlow
                Layout.fillWidth: true
                Layout.preferredHeight: childrenRect.height
                spacing: 14

                Row {
                    height: 34
                    spacing: 8
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: "Visual curve"
                        color: Theme.textSecondary
                        font.pixelSize: 11
                    }
                    StyledComboBox {
                        id: curveCombo
                        width: 150
                        height: 34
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

                Row {
                    height: 34
                    spacing: 8
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: "Sensitivity"
                        color: Theme.textSecondary
                        font.pixelSize: 11
                    }
                    StyledSlider {
                        id: sensitivitySlider
                        anchors.verticalCenter: parent.verticalCenter
                        width: 120
                        from: 0.4
                        to: 3.0
                        value: appSettings.visualizerSensitivity
                        onMoved: (v) => appSettings.visualizerSensitivity = v
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 36
                        text: appSettings.visualizerSensitivity.toFixed(2) + "×"
                        color: Theme.accent
                        font.pixelSize: 11
                        font.bold: true
                        font.family: "Consolas"
                    }
                }

                Row {
                    height: 34
                    spacing: 8
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: "HUD"
                        color: Theme.textSecondary
                        font.pixelSize: 11
                    }
                    StyledSwitch {
                        anchors.verticalCenter: parent.verticalCenter
                        checked: appSettings.visualizerHud
                        onToggled: (checked) => appSettings.visualizerHud = checked
                    }
                }

                Row {
                    height: 34
                    spacing: 6
                    PillButton {
                        visible: view.activeShader !== null
                        anchors.verticalCenter: parent.verticalCenter
                        text: view.showKnobs ? "Hide Controls" : "Controls"
                        compact: true
                        variant: "ghost"
                        onClicked: view.showKnobs = !view.showKnobs
                    }
                    PillButton {
                        anchors.verticalCenter: parent.verticalCenter
                        text: vizLiveServer.editorConnected ? "Studio Connected" : "Open Studio"
                        icon: "sparkles"
                        variant: vizLiveServer.editorConnected ? "primary" : "solid"
                        compact: true
                        onClicked: {
                            if (!shaderPresetManager.launchEditor(view.activeShader ? view.activeShader.id : "")) {
                                view.flashHint("sonora-viz-editor not found next to SonoraApp")
                            }
                        }
                    }
                    PillButton {
                        anchors.verticalCenter: parent.verticalCenter
                        text: "Import Shader"
                        icon: "upload"
                        compact: true
                        onClicked: view.importShaderPreset()
                    }
                    PillButton {
                        anchors.verticalCenter: parent.verticalCenter
                        text: "Copy AI Spec"
                        icon: "edit"
                        compact: true
                        variant: "ghost"
                        onClicked: {
                            var ok = shaderPresetManager.copyShaderSpec()
                            view.flashHint(ok ? "Copied Shader Spec v2 to clipboard" : "Failed to copy spec")
                        }
                    }
                    IconButton {
                        anchors.verticalCenter: parent.verticalCenter
                        diameter: 30
                        variant: "solid"
                        iconName: "folder"
                        tip: "Open custom shaders folder"
                        onClicked: shaderPresetManager.openPresetsFolder()
                    }
                }
            }
        }
    }
}
