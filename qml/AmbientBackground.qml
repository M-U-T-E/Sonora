import QtQuick
import QtQuick.Window

// Living aurora backdrop: fixed-size low-resolution canvas (zero reallocations on
// window resize!) smoothly upscaled on the GPU over a static base wash.
Item {
    id: root
    property bool ambientOn: appSettings.ambientEnabled
    property bool playing: audioEngine.isPlaying
    property real phase: 0
    readonly property bool windowShown: Window.window !== null
                                        && Window.window.visible
                                        && Window.window.visibility !== Window.Minimized

    // Constant small backing store (~98 KB) — resizing the window never reallocates
    // the Canvas QImage or GPU layer texture.
    readonly property int bufferWidth: 192
    readonly property int bufferHeight: 128

    // Static GPU gradient base wash (zero CPU painting).
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: Theme.bgWindow }
            GradientStop { position: 0.55; color: Theme.bgSidebar }
            GradientStop { position: 1.0; color: Theme.bgWindow }
        }
    }

    Item {
        id: surface
        visible: root.ambientOn
        width: root.bufferWidth
        height: root.bufferHeight
        transformOrigin: Item.TopLeft
        transform: Scale {
            origin.x: 0
            origin.y: 0
            xScale: root.width / root.bufferWidth
            yScale: root.height / root.bufferHeight
        }

        Canvas {
            id: cv
            anchors.fill: parent
            canvasSize: Qt.size(root.bufferWidth, root.bufferHeight)
            smooth: true
            antialiasing: false

            onPaint: {
                var ctx = getContext("2d")
                var w = root.bufferWidth
                var h = root.bufferHeight
                var t = root.phase
                var energy = root.playing ? Math.min(1.0, spectrumAnalyzer.beatEnergy) : 0.0

                function rgba(c, a) {
                    return "rgba(" + Math.round(c.r * 255) + "," + Math.round(c.g * 255) + "," + Math.round(c.b * 255) + "," + a + ")"
                }
                function blob(x, y, r, color, alpha) {
                    var g = ctx.createRadialGradient(x, y, 0, x, y, r)
                    g.addColorStop(0.0, rgba(color, alpha))
                    g.addColorStop(0.55, rgba(color, alpha * 0.45))
                    g.addColorStop(1.0, rgba(color, 0.0))
                    ctx.fillStyle = g
                    ctx.beginPath()
                    ctx.arc(x, y, r, 0, Math.PI * 2)
                    ctx.fill()
                }

                ctx.clearRect(0, 0, w, h)
                if (!root.ambientOn) return

                var span = Math.max(w, h)
                var c1 = Theme.accent
                var c2 = Theme.accentShift(0.42, 1.0, 0.60)
                var c3 = Theme.accentShift(-0.30, 1.0, 0.50)

                var pulse = 1.0 + energy * 0.16
                blob(w * (0.22 + 0.10 * Math.sin(t * 0.23)),
                     h * (0.30 + 0.14 * Math.cos(t * 0.19)),
                     span * 0.52 * pulse, c1, 0.20)
                blob(w * (0.80 + 0.08 * Math.cos(t * 0.17)),
                     h * (0.22 + 0.12 * Math.sin(t * 0.21)),
                     span * 0.46 * pulse, c2, 0.17)
                blob(w * (0.55 + 0.12 * Math.sin(t * 0.13 + 1.7)),
                     h * (0.86 + 0.08 * Math.cos(t * 0.16)),
                     span * 0.50 * pulse, c3, 0.14)
            }
        }
    }

    // Soft vignette composited directly on the GPU.
    Rectangle {
        anchors.fill: parent
        visible: root.ambientOn
        gradient: Gradient {
            GradientStop { position: 0.0; color: Theme.withAlpha(Theme.bgWindow, 0.25) }
            GradientStop { position: 0.5; color: "transparent" }
            GradientStop { position: 1.0; color: Theme.withAlpha(Theme.bgWindow, 0.55) }
        }
    }

    Connections {
        target: Theme
        function onAccentChanged() { cv.requestPaint() }
        function onSkinChanged() { cv.requestPaint() }
    }

    Timer {
        interval: 40 // ~25 FPS is indistinguishable for slow aurora drift
        repeat: true
        running: root.ambientOn && root.visible && root.playing && root.windowShown
        onTriggered: {
            root.phase += interval / 1000.0
            cv.requestPaint()
        }
    }

    onAmbientOnChanged: cv.requestPaint()
    onWindowShownChanged: if (windowShown) cv.requestPaint()
    Component.onCompleted: cv.requestPaint()
}
