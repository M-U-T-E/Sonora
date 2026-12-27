import QtQuick
import QtQuick.Layouts

// Settings card: glass surface with icon + title + subtitle header and default content slot.
GlassPanel {
    id: card
    property string title: ""
    property string subtitle: ""
    property string icon: "sliders"
    default property alias content: body.data

    tint: Theme.bgCard
    radius: Theme.radiusLg
    implicitHeight: body.implicitHeight + 44

    ColumnLayout {
        id: body
        anchors.fill: parent
        anchors.margins: 22
        spacing: 16

        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            Rectangle {
                width: 38
                height: 38
                radius: 12
                color: Theme.accentSoft
                border.color: Theme.accentMedium
                border.width: 1
                AppIcon {
                    anchors.centerIn: parent
                    name: card.icon
                    size: 18
                    color: Theme.accent
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 1
                Text {
                    text: card.title
                    font.pixelSize: 16
                    font.bold: true
                    color: Theme.textPrimary
                }
                Text {
                    visible: card.subtitle.length > 0
                    text: card.subtitle
                    font.pixelSize: 12
                    color: Theme.textSecondary
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: Theme.borderSubtle
        }
    }
}
