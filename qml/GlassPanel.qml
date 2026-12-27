import QtQuick

// Frosted glass surface: skin-tinted translucent fill, top sheen, subtle border.
Rectangle {
    id: panel
    property color tint: Theme.bgCard
    property bool glow: false
    property real baseOpacity: 0.34
    property real opacityRange: 0.52

    radius: Theme.radiusLg
    color: Theme.withAlpha(tint, Math.min(1.0, baseOpacity + appSettings.glassOpacity * opacityRange))
    border.color: glow ? Theme.accentMedium : Theme.borderSubtle
    border.width: 1

    Behavior on color { ColorAnimation { duration: Theme.durMed } }
    Behavior on border.color { ColorAnimation { duration: Theme.durMed } }

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: Math.min(parent.height * 0.5, 180)
        radius: parent.radius
        gradient: Gradient {
            GradientStop { position: 0.0; color: Theme.sheen }
            GradientStop { position: 1.0; color: "transparent" }
        }
    }
}
