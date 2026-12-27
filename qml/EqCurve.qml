import QtQuick
import QtQuick.Shapes

// Equalizer response curve rendered with QtQuick.Shapes (pure GPU vector geometry,
// zero Canvas QImage/FBO backing stores even with 18+ preset preview cards).
Item {
    id: root

    property var gains: []
    property real preamp: 0
    property bool includePreamp: false
    property bool mini: false
    property bool showGrid: false
    property color lineColor: Theme.accent

    readonly property int bandCount: 10
    readonly property real padL: showGrid ? 30 : (mini ? 3 : 10)
    readonly property real padR: mini ? 3 : 10
    readonly property real padT: mini ? 5 : 12
    readonly property real padB: mini ? 5 : 10
    readonly property real plotW: Math.max(1, width - padL - padR)
    readonly property real plotH: Math.max(1, height - padT - padB)
    readonly property real midY: padT + plotH / 2
    readonly property real halfH: plotH / 2

    readonly property var points: {
        var g = (root.gains && root.gains.length === root.bandCount)
                ? root.gains
                : [0, 0, 0, 0, 0, 0, 0, 0, 0, 0]
        var pre = root.includePreamp ? root.preamp : 0
        var out = []
        for (var i = 0; i < root.bandCount; ++i) {
            var x = root.padL + root.plotW * i / (root.bandCount - 1)
            var val = Math.max(-12, Math.min(12, g[i] + pre))
            var y = root.midY - (val / 12) * root.halfH
            out.push({ x: x, y: y })
        }
        return out
    }

    readonly property string curvePath: {
        if (width < 4 || height < 4) return ""
        var pts = root.points
        if (pts.length < 2) return ""
        var d = "M " + pts[0].x.toFixed(1) + " " + pts[0].y.toFixed(1)
        for (var j = 1; j < pts.length - 1; ++j) {
            var mx = (pts[j].x + pts[j + 1].x) / 2
            var my = (pts[j].y + pts[j + 1].y) / 2
            d += " Q " + pts[j].x.toFixed(1) + " " + pts[j].y.toFixed(1)
                 + " " + mx.toFixed(1) + " " + my.toFixed(1)
        }
        var last = pts[pts.length - 1]
        d += " L " + last.x.toFixed(1) + " " + last.y.toFixed(1)
        return d
    }

    readonly property string fillPath: {
        if (curvePath.length === 0) return ""
        var pts = root.points
        var bot = root.height - root.padB
        return curvePath
               + " L " + pts[pts.length - 1].x.toFixed(1) + " " + bot.toFixed(1)
               + " L " + pts[0].x.toFixed(1) + " " + bot.toFixed(1)
               + " Z"
    }

    implicitHeight: mini ? 38 : 132

    // ---- Grid lines & dB labels --------------------------------------------
    Repeater {
        model: root.showGrid ? [12, 6, 0, -6, -12] : []
        delegate: Item {
            width: root.width
            height: 1
            y: root.midY - (modelData / 12) * root.halfH

            Rectangle {
                x: root.padL
                width: Math.max(0, root.plotW)
                height: 1
                color: modelData === 0
                       ? Theme.withAlpha(Theme.textSecondary, 0.45)
                       : Theme.withAlpha(Theme.textSecondary, 0.15)
            }
            Text {
                x: 2
                anchors.verticalCenter: parent.verticalCenter
                text: (modelData > 0 ? "+" : "") + modelData
                color: Theme.withAlpha(Theme.textMuted, 0.95)
                font.pixelSize: 9
                font.family: "Consolas"
            }
        }
    }

    Repeater {
        model: root.showGrid ? root.bandCount : 0
        delegate: Rectangle {
            x: root.padL + root.plotW * index / (root.bandCount - 1)
            y: root.padT
            width: 1
            height: root.plotH
            color: Theme.withAlpha(Theme.textSecondary, 0.08)
        }
    }

    // Zero baseline for mini previews
    Rectangle {
        visible: !root.showGrid
        x: root.padL
        y: root.midY
        width: root.plotW
        height: 1
        color: Theme.withAlpha(Theme.textSecondary, 0.28)
    }

    // ---- Curve fill & stroke -----------------------------------------------
    Shape {
        anchors.fill: parent
        visible: root.width >= 4 && root.height >= 4

        ShapePath {
            strokeWidth: 0
            strokeColor: "transparent"
            fillGradient: LinearGradient {
                x1: 0; y1: root.padT
                x2: 0; y2: root.height - root.padB
                GradientStop {
                    position: 0.0
                    color: Theme.withAlpha(root.lineColor, root.mini ? 0.34 : 0.28)
                }
                GradientStop {
                    position: 1.0
                    color: Theme.withAlpha(root.lineColor, 0.02)
                }
            }
            PathSvg { path: root.fillPath }
        }

        ShapePath {
            strokeColor: Theme.withAlpha(root.lineColor, 0.96)
            strokeWidth: root.mini ? 1.8 : 2.4
            joinStyle: ShapePath.RoundJoin
            capStyle: ShapePath.RoundCap
            fillColor: "transparent"
            PathSvg { path: root.curvePath }
        }
    }

    // ---- Band nodes --------------------------------------------------------
    Repeater {
        model: root.mini ? 0 : root.points.length
        delegate: Rectangle {
            readonly property var pt: root.points[index]
            width: 8
            height: 8
            radius: 4
            x: pt.x - width / 2
            y: pt.y - height / 2
            color: Theme.bgWindow
            border.color: Theme.withAlpha(root.lineColor, 0.95)
            border.width: 2
        }
    }
}
