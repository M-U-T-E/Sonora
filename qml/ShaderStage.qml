import QtQuick
import QtQuick.Window

// GPU-accelerated custom shader stage (Shader Contract v1 & v2).
// Loaded lazily ONLY when a .qsb shader preset is selected AND Hardware
// acceleration is active — adds zero memory overhead otherwise.
// Supports 32 live numeric/bool/choice uniforms (uP0..uP7, uP0 aliased as uParams)
// and 4 live custom color pickers (uColor0..uColor3) with zero recompilation.
Item {
    id: root

    property string presetId: ""
    property url qsbUrl: ""
    property bool playing: audioEngine.isPlaying
    property real shaderTime: 0

    property url tex0Url: ""
    property url tex1Url: ""
    property url modelUrl: ""
    property var modelCfg: ({})
    property bool hasModulation: false
    property vector4d p0: Qt.vector4d(1, 1, 1, 1)
    property vector4d p1: Qt.vector4d(0, 0, 0, 0)
    property vector4d p2: Qt.vector4d(0, 0, 0, 0)
    property vector4d p3: Qt.vector4d(0, 0, 0, 0)
    property vector4d p4: Qt.vector4d(0, 0, 0, 0)
    property vector4d p5: Qt.vector4d(0, 0, 0, 0)
    property vector4d p6: Qt.vector4d(0, 0, 0, 0)
    property vector4d p7: Qt.vector4d(0, 0, 0, 0)
    property color c0: Theme.accent
    property color c1: Theme.accentShift(0.42, 1.0, 0.62)
    property color c2: "#F472B6"
    property color c3: Theme.bgWindow

    readonly property bool windowShown: Window.window !== null
                                        && Window.window.visible
                                        && Window.window.visibility !== Window.Minimized

    function refreshParams() {
        if (root.presetId.length === 0) return
        root.hasModulation = shaderPresetManager.presetHasModulation(root.presetId)
        const bass = root.playing ? spectrumAnalyzer.bassEnergy : 0.14
        const mid = root.playing ? spectrumAnalyzer.midEnergy : 0.12
        const high = root.playing ? spectrumAnalyzer.trebleEnergy : 0.10
        if (root.hasModulation) {
            root.p0 = shaderPresetManager.modulatedParamBank(root.presetId, 0, root.shaderTime, bass, mid, high)
            root.p1 = shaderPresetManager.modulatedParamBank(root.presetId, 1, root.shaderTime, bass, mid, high)
            root.p2 = shaderPresetManager.modulatedParamBank(root.presetId, 2, root.shaderTime, bass, mid, high)
            root.p3 = shaderPresetManager.modulatedParamBank(root.presetId, 3, root.shaderTime, bass, mid, high)
            root.p4 = shaderPresetManager.modulatedParamBank(root.presetId, 4, root.shaderTime, bass, mid, high)
            root.p5 = shaderPresetManager.modulatedParamBank(root.presetId, 5, root.shaderTime, bass, mid, high)
            root.p6 = shaderPresetManager.modulatedParamBank(root.presetId, 6, root.shaderTime, bass, mid, high)
            root.p7 = shaderPresetManager.modulatedParamBank(root.presetId, 7, root.shaderTime, bass, mid, high)
        } else {
            root.p0 = shaderPresetManager.paramBank(root.presetId, 0)
            root.p1 = shaderPresetManager.paramBank(root.presetId, 1)
            root.p2 = shaderPresetManager.paramBank(root.presetId, 2)
            root.p3 = shaderPresetManager.paramBank(root.presetId, 3)
            root.p4 = shaderPresetManager.paramBank(root.presetId, 4)
            root.p5 = shaderPresetManager.paramBank(root.presetId, 5)
            root.p6 = shaderPresetManager.paramBank(root.presetId, 6)
            root.p7 = shaderPresetManager.paramBank(root.presetId, 7)
        }
        root.c0 = shaderPresetManager.colorSlot(root.presetId, 0)
        root.c1 = shaderPresetManager.colorSlot(root.presetId, 1)
        root.c2 = shaderPresetManager.colorSlot(root.presetId, 2)
        root.c3 = shaderPresetManager.colorSlot(root.presetId, 3)
        root.tex0Url = shaderPresetManager.textureSlotUrl(root.presetId, 0)
        root.tex1Url = shaderPresetManager.textureSlotUrl(root.presetId, 1)
        root.modelUrl = shaderPresetManager.activeModelUrl(root.presetId)
        root.modelCfg = shaderPresetManager.modelConfig(root.presetId)
    }

    onPresetIdChanged: refreshParams()
    Component.onCompleted: refreshParams()

    Connections {
        target: shaderPresetManager
        function onParamsChanged(id) {
            if (id === root.presetId) root.refreshParams()
        }
        function onPresetsChanged() {
            root.refreshParams()
        }
        function onLivePreviewChanged() {
            if (root.presetId === "_live_preview") root.refreshParams()
        }
    }

    FrameAnimation {
        running: root.visible && root.windowShown && root.qsbUrl.toString().length > 0
        onTriggered: {
            const dt = Math.min(0.1, frameTime)
            root.shaderTime += root.playing ? dt : dt * 0.35
            if (root.hasModulation && root.presetId.length > 0) {
                const bass = root.playing ? spectrumAnalyzer.bassEnergy : 0.14
                const mid = root.playing ? spectrumAnalyzer.midEnergy : 0.12
                const high = root.playing ? spectrumAnalyzer.trebleEnergy : 0.10
                root.p0 = shaderPresetManager.modulatedParamBank(root.presetId, 0, root.shaderTime, bass, mid, high)
                root.p1 = shaderPresetManager.modulatedParamBank(root.presetId, 1, root.shaderTime, bass, mid, high)
                root.p2 = shaderPresetManager.modulatedParamBank(root.presetId, 2, root.shaderTime, bass, mid, high)
                root.p3 = shaderPresetManager.modulatedParamBank(root.presetId, 3, root.shaderTime, bass, mid, high)
                root.p4 = shaderPresetManager.modulatedParamBank(root.presetId, 4, root.shaderTime, bass, mid, high)
                root.p5 = shaderPresetManager.modulatedParamBank(root.presetId, 5, root.shaderTime, bass, mid, high)
                root.p6 = shaderPresetManager.modulatedParamBank(root.presetId, 6, root.shaderTime, bass, mid, high)
                root.p7 = shaderPresetManager.modulatedParamBank(root.presetId, 7, root.shaderTime, bass, mid, high)
            }
        }
    }

    // Hidden GPU texture sources bound to uTex0 / uTex1 only when preset supplies images.
    Image {
        id: texSource0
        visible: false
        asynchronous: true
        cache: false
        source: root.tex0Url
    }
    Image {
        id: texSource1
        visible: false
        asynchronous: true
        cache: false
        source: root.tex1Url
    }

    ShaderEffect {
        id: fx
        anchors.fill: parent
        fragmentShader: root.qsbUrl

        property real uTime: root.shaderTime
        property real uBeat: root.playing ? Math.min(1.0, spectrumAnalyzer.beatEnergy) : 0.08
        property real uBass: root.playing ? spectrumAnalyzer.bassEnergy : 0.14
        property real uMid: root.playing ? spectrumAnalyzer.midEnergy : 0.12
        property real uTreble: root.playing ? spectrumAnalyzer.trebleEnergy : 0.10
        property vector2d uResolution: Qt.vector2d(Math.max(1, width), Math.max(1, height))
        property color uAccent: Theme.accent
        property color uSecondary: Theme.accentShift(0.42, 1.0, 0.62)
        property color uBgColor: Theme.bgWindow

        // v1 alias + v2 typed parameter banks (32 float/bool/choice + 4 colors)
        property vector4d uParams: root.p0
        property vector4d uP0: root.p0
        property vector4d uP1: root.p1
        property vector4d uP2: root.p2
        property vector4d uP3: root.p3
        property vector4d uP4: root.p4
        property vector4d uP5: root.p5
        property vector4d uP6: root.p6
        property vector4d uP7: root.p7
        property color uColor0: root.c0
        property color uColor1: root.c1
        property color uColor2: root.c2
        property color uColor3: root.c3

        property variant uTex0: texSource0
        property variant uTex1: texSource1

        property vector4d uBands0: root.playing ? spectrumAnalyzer.bands0 : Qt.vector4d(0.16, 0.18, 0.15, 0.12)
        property vector4d uBands1: root.playing ? spectrumAnalyzer.bands1 : Qt.vector4d(0.11, 0.13, 0.15, 0.14)
        property vector4d uBands2: root.playing ? spectrumAnalyzer.bands2 : Qt.vector4d(0.12, 0.10, 0.12, 0.14)
        property vector4d uBands3: root.playing ? spectrumAnalyzer.bands3 : Qt.vector4d(0.15, 0.13, 0.11, 0.10)
        property vector4d uBands4: root.playing ? spectrumAnalyzer.bands4 : Qt.vector4d(0.09, 0.11, 0.12, 0.10)
        property vector4d uBands5: root.playing ? spectrumAnalyzer.bands5 : Qt.vector4d(0.08, 0.09, 0.11, 0.10)
        property vector4d uBands6: root.playing ? spectrumAnalyzer.bands6 : Qt.vector4d(0.08, 0.07, 0.09, 0.08)
        property vector4d uBands7: root.playing ? spectrumAnalyzer.bands7 : Qt.vector4d(0.07, 0.06, 0.06, 0.05)
    }

    // Zero-bloat 3D model overlay (active ONLY when preset includes a .obj/.glb/.stl model).
    Model3DItem {
        anchors.fill: parent
        visible: root.modelUrl.toString().length > 0
        source: root.modelUrl
        renderMode: root.modelCfg.renderMode || "hologram"
        modelScale: root.modelCfg.scale !== undefined ? root.modelCfg.scale : 1.0
        spinSpeed: root.modelCfg.spinSpeed !== undefined ? root.modelCfg.spinSpeed : 0.55
        audioPulse: root.modelCfg.audioPulse !== undefined ? root.modelCfg.audioPulse : 0.35
        posX: root.modelCfg.posX !== undefined ? root.modelCfg.posX : 0.0
        posY: root.modelCfg.posY !== undefined ? root.modelCfg.posY : 0.0
        tiltX: root.modelCfg.tiltX !== undefined ? root.modelCfg.tiltX : 0.25
        modelOpacity: root.modelCfg.opacity !== undefined ? root.modelCfg.opacity : 0.92
        primaryColor: root.modelCfg.primaryColor || Theme.accent
        secondaryColor: root.modelCfg.secondaryColor || "#FF2A85"
        timeSec: root.shaderTime
        beat: root.playing ? Math.min(1.0, spectrumAnalyzer.beatEnergy) : 0.06
        bass: root.playing ? spectrumAnalyzer.bassEnergy : 0.12
        mid: root.playing ? spectrumAnalyzer.midEnergy : 0.10
        treble: root.playing ? spectrumAnalyzer.trebleEnergy : 0.08
    }
}
