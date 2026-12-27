import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

// Rich 10-band audio equalizer: enable switch, 18 ready-made presets with
// curve previews, per-band faders, preamp and a live response graph.
Item {
    id: root

    Layout.fillWidth: true
    implicitHeight: col.implicitHeight
    readonly property bool windowShown: Window.window !== null
                                        && Window.window.visible
                                        && Window.window.visibility !== Window.Minimized

    readonly property int presetColumns: width >= 900 ? 3 : 2
    readonly property var selectedPreset: {
        var list = equalizer.presets
        for (var i = 0; i < list.length; ++i) {
            if (list[i].id === equalizer.preset) return list[i]
        }
        return null
    }
    readonly property string selectedDesc: selectedPreset
                                             ? selectedPreset.description
                                             : "Custom curve — tune any band to make it yours."

    function formatDb(v) {
        return (v > 0.01 ? "+" : "") + (Math.abs(v) < 0.01 ? "0.0" : v.toFixed(1))
    }

    function bandTooltip(index) {
        var labels = equalizer.bandLabels
        if (index < 0 || index >= labels.length) return ""
        var label = labels[index].label
        return label.indexOf("K") >= 0 ? label.replace("K", " kHz") : (label + " Hz")
    }

    ColumnLayout {
        id: col
        width: parent.width
        spacing: 14

        // =====================================================================
        // MASTER
        // =====================================================================
        SectionCard {
            Layout.fillWidth: true
            title: "Audio Equalizer"
            subtitle: "A real 10-band graphic EQ. Every band is applied to decoded audio in real time before it reaches your speakers."
            icon: "sliders"

            RowLayout {
                Layout.fillWidth: true
                spacing: 14

                StyledSwitch {
                    checked: equalizer.enabled
                    onToggled: (checked) => equalizer.enabled = checked
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        text: equalizer.enabled ? "Equalizer is active" : "Equalizer is bypassed"
                        color: Theme.textPrimary
                        font.pixelSize: 13
                        font.bold: true
                    }
                    Text {
                        Layout.fillWidth: true
                        text: equalizer.enabled
                              ? "Live DSP processing on the playback path — changes are audible instantly."
                              : "Audio passes through untouched. Your curve is saved for when you switch it back on."
                        color: Theme.textMuted
                        font.pixelSize: 11
                        wrapMode: Text.WordWrap
                    }
                }

                Rectangle {
                    Layout.alignment: Qt.AlignVCenter
                    Layout.preferredWidth: statusRow.implicitWidth + 20
                    Layout.preferredHeight: 28
                    implicitWidth: statusRow.implicitWidth + 20
                    implicitHeight: 28
                    radius: 14
                    color: equalizer.enabled ? Theme.accentSoft : Theme.withAlpha(Theme.bgSurface, 0.8)
                    border.color: equalizer.enabled ? Theme.accentMedium : Theme.borderSubtle
                    border.width: 1

                    Row {
                        id: statusRow
                        anchors.centerIn: parent
                        spacing: 6

                        Rectangle {
                            width: 7
                            height: 7
                            radius: 4
                            anchors.verticalCenter: parent.verticalCenter
                            color: equalizer.enabled ? Theme.accent : Theme.textMuted
                            SequentialAnimation on opacity {
                                running: equalizer.enabled && root.visible && root.windowShown
                                loops: Animation.Infinite
                                NumberAnimation { from: 1.0; to: 0.3; duration: 700; easing.type: Easing.InOutSine }
                                NumberAnimation { from: 0.3; to: 1.0; duration: 700; easing.type: Easing.InOutSine }
                            }
                        }
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: equalizer.enabled ? "LIVE DSP" : "BYPASSED"
                            color: equalizer.enabled ? Theme.accent : Theme.textMuted
                            font.pixelSize: 10
                            font.bold: true
                            font.letterSpacing: 1.2
                        }
                    }
                }

                PillButton {
                    text: "Reset to Flat"
                    icon: "refresh"
                    compact: true
                    onClicked: equalizer.resetFlat()
                }
            }

            Divider {}

            RowLayout {
                Layout.fillWidth: true
                spacing: 12

                Rectangle {
                    Layout.preferredWidth: 44
                    Layout.preferredHeight: 44
                    implicitWidth: 44
                    implicitHeight: 44
                    radius: 14
                    color: Theme.accentSoft
                    border.color: Theme.accentMedium
                    border.width: 1
                    AppIcon {
                        anchors.centerIn: parent
                        name: "sparkles"
                        size: 20
                        color: Theme.accent
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 1

                    Text {
                        text: "CURRENT PRESET"
                        color: Theme.textMuted
                        font.pixelSize: 9
                        font.bold: true
                        font.letterSpacing: 1.4
                    }
                    Text {
                        text: equalizer.presetName
                        color: Theme.accent
                        font.pixelSize: 19
                        font.bold: true
                    }
                    Text {
                        Layout.fillWidth: true
                        text: root.selectedDesc
                        color: Theme.textSecondary
                        font.pixelSize: 11
                        elide: Text.ElideRight
                    }
                }

                ColumnLayout {
                    spacing: 1
                    Text {
                        Layout.alignment: Qt.AlignRight
                        text: "PREAMP"
                        color: Theme.textMuted
                        font.pixelSize: 9
                        font.bold: true
                        font.letterSpacing: 1.2
                    }
                    Text {
                        Layout.alignment: Qt.AlignRight
                        text: root.formatDb(equalizer.preamp) + " dB"
                        color: Theme.textPrimary
                        font.pixelSize: 16
                        font.bold: true
                        font.family: "Consolas"
                    }
                    Text {
                        Layout.alignment: Qt.AlignRight
                        text: "10 bands · 32 Hz – 16 kHz"
                        color: Theme.textMuted
                        font.pixelSize: 10
                    }
                }
            }
        }

        // =====================================================================
        // PRESETS
        // =====================================================================
        SectionCard {
            Layout.fillWidth: true
            title: "Presets"
            subtitle: "Eighteen hand-tuned curves. Pick one, then nudge any band to make it your own."
            icon: "sparkles"

            GridLayout {
                Layout.fillWidth: true
                columns: root.presetColumns
                columnSpacing: 10
                rowSpacing: 10

                Repeater {
                    model: equalizer.presets

                    delegate: Rectangle {
                        id: presetCard
                        readonly property bool active: equalizer.preset === modelData.id
                        readonly property bool hovered: presetMa.containsMouse

                        Layout.fillWidth: true
                        Layout.preferredHeight: 66
                        radius: 14
                        color: active ? Theme.accentSoft
                             : (hovered ? Theme.withAlpha(Theme.bgCardHover, 0.82)
                                        : Theme.withAlpha(Theme.bgSurface, 0.72))
                        border.color: active ? Theme.accent : (hovered ? Theme.borderStrong : Theme.borderSubtle)
                        border.width: active ? 1.5 : 1
                        scale: presetMa.pressed ? 0.98 : 1.0
                        Behavior on color { ColorAnimation { duration: 130 } }
                        Behavior on scale { NumberAnimation { duration: 90 } }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            spacing: 10

                            EqCurve {
                                Layout.preferredWidth: 58
                                Layout.preferredHeight: 38
                                Layout.alignment: Qt.AlignVCenter
                                mini: true
                                gains: modelData.gains
                                preamp: modelData.preamp
                                includePreamp: true
                                lineColor: presetCard.active || presetCard.hovered ? Theme.accent : Theme.accentA(0.85)
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 1

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 4

                                    Text {
                                        Layout.fillWidth: true
                                        text: modelData.name
                                        color: presetCard.active ? Theme.accent : Theme.textPrimary
                                        font.pixelSize: 12
                                        font.bold: true
                                        elide: Text.ElideRight
                                    }
                                    AppIcon {
                                        visible: presetCard.active
                                        name: "check"
                                        size: 12
                                        color: Theme.accent
                                    }
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: modelData.description
                                    color: Theme.textMuted
                                    font.pixelSize: 10
                                    elide: Text.ElideRight
                                }
                            }
                        }

                        MouseArea {
                            id: presetMa
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: equalizer.setPreset(modelData.id)
                        }
                    }
                }
            }
        }

        // =====================================================================
        // BAND GAINS + GRAPH
        // =====================================================================
        SectionCard {
            Layout.fillWidth: true
            title: "Band Gains"
            subtitle: "Drag a fader, scroll over it, or double-click to reset that band. Preamp compensates for boosted curves."
            icon: "activity"

            RowLayout {
                Layout.fillWidth: true
                spacing: 12

                Text {
                    text: "Preamp"
                    color: Theme.textSecondary
                    font.pixelSize: 12
                    font.bold: true
                }

                StyledSlider {
                    Layout.fillWidth: true
                    Layout.maximumWidth: 320
                    from: -12
                    to: 12
                    stepSize: 0.5
                    value: equalizer.preamp
                    onMoved: (v) => equalizer.preamp = v
                }

                Text {
                    Layout.preferredWidth: 66
                    text: root.formatDb(equalizer.preamp) + " dB"
                    color: Theme.accent
                    font.pixelSize: 12
                    font.bold: true
                    font.family: "Consolas"
                }

                Item { Layout.fillWidth: true }

                PillButton {
                    visible: Math.abs(equalizer.preamp) > 0.01
                    text: "0 dB"
                    variant: "ghost"
                    compact: true
                    fontSize: 10
                    onClicked: equalizer.preamp = 0
                }
            }

            Divider {}

            RowLayout {
                Layout.fillWidth: true
                spacing: 4

                Repeater {
                    model: 10

                    delegate: EqBandSlider {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 178
                        value: equalizer.gains.length === 10 ? equalizer.gains[index] : 0
                        label: equalizer.bandLabels.length === 10 ? equalizer.bandLabels[index].label : ""
                        tooltip: root.bandTooltip(index)
                        onMoved: (v) => equalizer.setBandGain(index, v)
                    }
                }
            }

            EqCurve {
                Layout.fillWidth: true
                Layout.preferredHeight: 132
                gains: equalizer.gains
                preamp: equalizer.preamp
                includePreamp: true
                showGrid: true
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                AppIcon {
                    name: "zap"
                    size: 12
                    color: Theme.accent
                }
                Text {
                    Layout.fillWidth: true
                    text: "32 · 64 · 125 · 250 · 500 Hz  |  1 · 2 · 4 · 8 · 16 kHz   —   ±12 dB per band, ±12 dB preamp"
                    color: Theme.textMuted
                    font.pixelSize: 10
                    elide: Text.ElideRight
                }
            }
        }
    }

    component Divider: Rectangle {
        Layout.fillWidth: true
        height: 1
        color: Theme.borderSubtle
    }
}
