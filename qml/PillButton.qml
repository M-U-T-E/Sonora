import QtQuick

// Pill action button with variants and tactile press/hover motion.
Rectangle {
    id: btn
    property string text: ""
    property string icon: ""
    property string variant: "secondary"   // primary | secondary | ghost | danger | dangerSolid
    property bool active: false
    property bool compact: false
    property int fontSize: compact ? 11 : 12
    signal clicked()

    readonly property bool isPrimary: variant === "primary"
    readonly property bool isDanger: variant === "danger"
    readonly property bool isDangerSolid: variant === "dangerSolid"
    readonly property bool isGhost: variant === "ghost"
    readonly property bool hovered: ma.containsMouse

    readonly property color fg: (isPrimary || isDangerSolid) ? Theme.textOnAccent
        : isDanger ? Theme.danger
        : (active ? Theme.accent : (isGhost ? Theme.textSecondary : Theme.textPrimary))

    readonly property color bgColor: isPrimary
        ? (ma.containsMouse ? Qt.lighter(Theme.accent, 1.12) : Theme.accent)
        : isDangerSolid
            ? (ma.containsMouse ? Qt.lighter(Theme.danger, 1.10) : Theme.danger)
            : isDanger
                ? (ma.containsMouse ? Theme.dangerSoft : "transparent")
                : isGhost
                    ? (ma.containsMouse ? Theme.bgCardHover : (active ? Theme.accentSoft : "transparent"))
                    : (active ? Theme.accentSoft : (ma.containsMouse ? Theme.bgCardHover : Theme.withAlpha(Theme.bgSurface, 0.85)))

    readonly property color borderColor: (isPrimary || isDangerSolid) ? "transparent"
        : (active ? Theme.accentMedium : (isGhost ? "transparent" : Theme.borderSubtle))

    implicitWidth: row.implicitWidth + (compact ? 24 : 32)
    implicitHeight: compact ? 30 : 36
    width: implicitWidth
    height: implicitHeight
    radius: height / 2
    color: bgColor
    border.color: borderColor
    border.width: 1
    opacity: enabled ? 1.0 : 0.4
    scale: ma.pressed ? 0.95 : (ma.containsMouse && !isPrimary ? 1.03 : 1.0)

    Behavior on scale { NumberAnimation { duration: 110; easing.type: Easing.OutCubic } }
    Behavior on color { ColorAnimation { duration: Theme.durFast } }
    Behavior on border.color { ColorAnimation { duration: Theme.durFast } }

    Row {
        id: row
        anchors.centerIn: parent
        spacing: 6

        AppIcon {
            anchors.verticalCenter: parent.verticalCenter
            visible: btn.icon.length > 0
            name: btn.icon
            size: btn.compact ? 13 : 14
            color: btn.fg
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            visible: btn.text.length > 0
            text: btn.text
            font.pixelSize: btn.fontSize
            font.bold: btn.isPrimary || btn.isDangerSolid || btn.active
            color: btn.fg
        }
    }

    MouseArea {
        id: ma
        anchors.fill: parent
        hoverEnabled: true
        enabled: btn.enabled
        cursorShape: Qt.PointingHandCursor
        onClicked: btn.clicked()
    }
}
