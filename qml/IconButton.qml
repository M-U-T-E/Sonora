import QtQuick
import QtQuick.Controls

// Circular icon button with tooltip, active dot and press animation.
Rectangle {
    id: btn
    property string iconName: ""
    property int iconSize: Theme.iconMd
    property bool active: false
    property bool showDot: false
    property string tip: ""
    property string variant: "ghost"   // ghost | solid | accent | danger
    property int diameter: 36
    property color iconColorOverride: "transparent"
    signal clicked()

    readonly property bool hovered: ma.containsMouse
    readonly property bool accentVariant: variant === "accent"

    width: diameter
    height: diameter
    radius: diameter / 2
    opacity: enabled ? 1.0 : 0.35
    scale: ma.pressed ? 0.9 : (hovered ? 1.06 : 1.0)

    color: {
        if (accentVariant) return ma.containsMouse ? Qt.lighter(Theme.accent, 1.1) : Theme.accent
        if (variant === "danger") return ma.containsMouse ? Theme.dangerSoft : "transparent"
        if (variant === "solid") return ma.containsMouse ? Theme.bgCardHover : Theme.withAlpha(Theme.bgSurface, 0.9)
        if (active) return Theme.accentSoft
        return ma.containsMouse ? Theme.bgCardHover : "transparent"
    }
    border.width: variant === "solid" ? 1 : 0
    border.color: Theme.borderSubtle

    Behavior on scale { NumberAnimation { duration: 110; easing.type: Easing.OutCubic } }
    Behavior on color { ColorAnimation { duration: Theme.durFast } }

    AppIcon {
        anchors.centerIn: parent
        name: btn.iconName
        size: btn.iconSize
        color: btn.iconColorOverride.a > 0 ? btn.iconColorOverride
            : accentVariant ? Theme.textOnAccent
            : (variant === "danger" && btn.hovered) ? Theme.danger
            : (btn.active || btn.hovered) ? Theme.accent
            : (variant === "accent" ? Theme.textOnAccent : Theme.textSecondary)
    }

    Rectangle {
        visible: btn.showDot && btn.active
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 1
        width: 4
        height: 4
        radius: 2
        color: Theme.accent
    }

    ToolTip.visible: tip.length > 0 && hovered
    ToolTip.text: tip
    ToolTip.delay: 350

    MouseArea {
        id: ma
        anchors.fill: parent
        hoverEnabled: true
        enabled: btn.enabled
        cursorShape: Qt.PointingHandCursor
        onClicked: btn.clicked()
    }
}
