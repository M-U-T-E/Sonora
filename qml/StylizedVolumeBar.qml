import QtQuick
import QtQuick.Layouts

// Mute toggle + glowing volume slider.
Item {
    id: root
    property real value: 0.75
    property bool muted: false
    property bool compact: false
    property int sliderWidth: compact ? 90 : 150

    signal volumeRequested(real value)
    signal muteToggled()

    implicitWidth: row.implicitWidth
    implicitHeight: 32

    RowLayout {
        id: row
        anchors.verticalCenter: parent.verticalCenter
        spacing: compact ? 4 : 8

        IconButton {
            diameter: root.compact ? 28 : 32
            iconSize: root.compact ? 15 : 17
            iconName: (root.muted || root.value <= 0.001) ? "volume-x"
                      : (root.value < 0.5 ? "volume-1" : "volume-2")
            tip: root.muted ? "Unmute (M)" : "Mute (M)"
            onClicked: root.muteToggled()
        }

        StyledSlider {
            Layout.preferredWidth: root.sliderWidth
            implicitWidth: root.sliderWidth
            from: 0
            to: 1
            value: root.muted ? 0 : root.value
            onMoved: (v) => root.volumeRequested(v)
        }
    }
}
