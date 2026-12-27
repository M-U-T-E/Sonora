import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Centered GlassPanel overlay for inspecting and editing a track's library metadata & cover art.
Item {
    id: dialog

    property bool isOpen: false
    property int trackId: -1
    property var details: ({})
    property url pendingArtworkUrl: ""
    property bool removeArtwork: false
    property bool isFavorite: false

    readonly property bool hasDisplayedArtwork:
        pendingArtworkUrl.toString().length > 0
        || (!removeArtwork && Boolean(details.hasArtwork))

    signal toastRequested(string message, string icon)

    anchors.fill: parent
    z: 65
    visible: opacity > 0.001
    opacity: isOpen ? 1.0 : 0.0
    Behavior on opacity { NumberAnimation { duration: 160 } }

    function openForTrack(id) {
        var data = trackModel.getTrackDetails(id)
        if (!data || !data.trackId) {
            dialog.toastRequested("Could not load track details", "x")
            return
        }
        trackId = data.trackId
        details = data
        titleInput.text = data.title || ""
        artistInput.text = data.artist || ""
        albumInput.text = data.album || ""
        isFavorite = Boolean(data.isFavorite)
        pendingArtworkUrl = ""
        removeArtwork = false
        isOpen = true
        Qt.callLater(function() {
            titleInput.forceActiveFocus()
            titleInput.selectAll()
        })
    }

    function closeDialog() {
        isOpen = false
    }

    function saveChanges() {
        var cleanTitle = titleInput.text.trim()
        if (cleanTitle.length === 0) {
            titleInput.forceActiveFocus()
            return
        }
        var ok = trackModel.updateTrackDetails(
            trackId,
            cleanTitle,
            artistInput.text,
            albumInput.text,
            pendingArtworkUrl,
            removeArtwork
        )
        if (ok) {
            isOpen = false
            dialog.toastRequested("Track details saved", "check")
        } else {
            dialog.toastRequested("Could not save changes (check cover image)", "x")
        }
    }

    function toggleFavoriteNow() {
        if (trackId <= 0) return
        trackModel.toggleFavorite(trackId)
        isFavorite = !isFavorite
    }

    function pickCoverImage() {
        var url = nativeDialogs.pickImageFile("Select Track Cover Image")
        if (url.toString().length > 0) {
            dialog.pendingArtworkUrl = url
            dialog.removeArtwork = false
        }
    }

    // Dim backdrop
    Rectangle {
        anchors.fill: parent
        color: Theme.scrim
        MouseArea {
            anchors.fill: parent
            onClicked: dialog.closeDialog()
        }
    }

    GlassPanel {
        anchors.centerIn: parent
        width: Math.min(540, dialog.width - 36)
        height: Math.min(cardCol.implicitHeight + 44, dialog.height - 36)
        tint: Theme.bgCard
        baseOpacity: 0.72
        opacityRange: 0.28
        scale: dialog.isOpen ? 1.0 : 0.94
        Behavior on scale { NumberAnimation { duration: 200; easing.type: Easing.OutBack } }

        // Swallow clicks inside the card so they don't close the backdrop.
        MouseArea { anchors.fill: parent }

        Flickable {
            anchors.fill: parent
            anchors.margins: 22
            contentWidth: width
            contentHeight: cardCol.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            ColumnLayout {
                id: cardCol
                width: parent.width
                spacing: 16

                // ---- Header ------------------------------------------------
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Rectangle {
                        Layout.preferredWidth: 36
                        Layout.preferredHeight: 36
                        radius: 11
                        color: Theme.accentSoft
                        AppIcon {
                            anchors.centerIn: parent
                            name: "edit"
                            size: 16
                            color: Theme.accent
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1
                        Text {
                            Layout.fillWidth: true
                            text: "Track Details"
                            color: Theme.textPrimary
                            font.pixelSize: 17
                            font.bold: true
                        }
                        Text {
                            Layout.fillWidth: true
                            text: "View file info and edit library tags"
                            color: Theme.textSecondary
                            font.pixelSize: 11
                            elide: Text.ElideRight
                        }
                    }

                    IconButton {
                        diameter: 32
                        iconSize: 15
                        iconName: dialog.isFavorite ? "heart-filled" : "heart"
                        iconColorOverride: dialog.isFavorite ? Theme.accent : Theme.textMuted
                        tip: dialog.isFavorite ? "Remove from Liked Songs" : "Add to Liked Songs"
                        onClicked: dialog.toggleFavoriteNow()
                    }

                    IconButton {
                        diameter: 30
                        iconSize: 14
                        iconName: "x"
                        tip: "Close"
                        onClicked: dialog.closeDialog()
                    }
                }

                // ---- Artwork + Editable Fields -----------------------------
                RowLayout {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignTop
                    spacing: 16

                    // Cover art editor column
                    ColumnLayout {
                        Layout.alignment: Qt.AlignTop
                        spacing: 6

                        Rectangle {
                            Layout.preferredWidth: 116
                            Layout.preferredHeight: 116
                            radius: 18
                            color: Theme.bgSurface
                            border.color: artHover.containsMouse ? Theme.accent : Theme.borderStrong
                            border.width: 1
                            clip: true
                            Behavior on border.color { ColorAnimation { duration: 120 } }

                            // Existing library artwork
                            ArtworkImage {
                                anchors.fill: parent
                                radius: 18
                                visible: dialog.pendingArtworkUrl.toString().length === 0 && !dialog.removeArtwork
                                trackId: dialog.trackId
                                hasArtwork: Boolean(dialog.details.hasArtwork)
                                revision: trackModel.artworkRevision
                                sourceSize: 256
                                cacheImage: false
                                fallbackIcon: "music"
                                fallbackColor: Theme.textMuted
                                fallbackBg: Theme.bgSurface
                            }

                            // Pending picked artwork preview
                            Image {
                                anchors.fill: parent
                                visible: dialog.pendingArtworkUrl.toString().length > 0
                                source: dialog.pendingArtworkUrl
                                fillMode: Image.PreserveAspectCrop
                                asynchronous: true
                            }

                            // Placeholder when user marked cover for removal
                            Item {
                                anchors.fill: parent
                                visible: dialog.removeArtwork && dialog.pendingArtworkUrl.toString().length === 0
                                AppIcon {
                                    anchors.centerIn: parent
                                    name: "image"
                                    size: 28
                                    color: Theme.textMuted
                                }
                            }

                            // Hover overlay
                            Rectangle {
                                anchors.fill: parent
                                color: Theme.withAlpha("#000000", artHover.containsMouse ? 0.56 : 0.0)
                                Behavior on color { ColorAnimation { duration: 130 } }

                                Column {
                                    anchors.centerIn: parent
                                    spacing: 4
                                    opacity: artHover.containsMouse ? 1.0 : 0.0
                                    Behavior on opacity { NumberAnimation { duration: 130 } }
                                    AppIcon {
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        name: "image"
                                        size: 20
                                        color: "#FFFFFF"
                                    }
                                    Text {
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        text: dialog.hasDisplayedArtwork ? "Change" : "Add cover"
                                        color: "#FFFFFF"
                                        font.pixelSize: 11
                                        font.bold: true
                                    }
                                }
                            }

                            MouseArea {
                                id: artHover
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: dialog.pickCoverImage()
                            }
                        }

                        RowLayout {
                            Layout.alignment: Qt.AlignHCenter
                            spacing: 6

                            Text {
                                visible: dialog.hasDisplayedArtwork
                                text: "Remove"
                                color: rmMa.containsMouse ? Theme.danger : Theme.textMuted
                                font.pixelSize: 11
                                MouseArea {
                                    id: rmMa
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        dialog.pendingArtworkUrl = ""
                                        dialog.removeArtwork = true
                                    }
                                }
                            }

                            Text {
                                visible: dialog.removeArtwork && Boolean(dialog.details.hasArtwork)
                                text: "Undo"
                                color: undoMa.containsMouse ? Theme.accent : Theme.textSecondary
                                font.pixelSize: 11
                                MouseArea {
                                    id: undoMa
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: dialog.removeArtwork = false
                                }
                            }

                            Text {
                                visible: !dialog.hasDisplayedArtwork && !(dialog.removeArtwork && Boolean(dialog.details.hasArtwork))
                                text: "Click to pick"
                                color: Theme.textMuted
                                font.pixelSize: 10
                            }
                        }
                    }

                    // Text inputs
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        EditField {
                            Layout.fillWidth: true
                            label: "TITLE"
                            placeholder: "Track title"
                            inputRef: titleInput
                            TextInput {
                                id: titleInput
                                anchors.fill: parent
                                anchors.leftMargin: 12
                                anchors.rightMargin: 12
                                color: Theme.textPrimary
                                selectionColor: Theme.accentMedium
                                selectedTextColor: Theme.textPrimary
                                font.pixelSize: 13
                                verticalAlignment: TextInput.AlignVCenter
                                clip: true
                                onAccepted: dialog.saveChanges()
                                KeyNavigation.tab: artistInput
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    visible: titleInput.text.length === 0
                                    text: "Track title"
                                    color: Theme.textMuted
                                    font.pixelSize: 13
                                }
                            }
                        }

                        EditField {
                            Layout.fillWidth: true
                            label: "ARTIST"
                            placeholder: "Unknown Artist"
                            inputRef: artistInput
                            TextInput {
                                id: artistInput
                                anchors.fill: parent
                                anchors.leftMargin: 12
                                anchors.rightMargin: 12
                                color: Theme.textPrimary
                                selectionColor: Theme.accentMedium
                                selectedTextColor: Theme.textPrimary
                                font.pixelSize: 13
                                verticalAlignment: TextInput.AlignVCenter
                                clip: true
                                onAccepted: dialog.saveChanges()
                                KeyNavigation.tab: albumInput
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    visible: artistInput.text.length === 0
                                    text: "Unknown Artist"
                                    color: Theme.textMuted
                                    font.pixelSize: 13
                                }
                            }
                        }

                        EditField {
                            Layout.fillWidth: true
                            label: "ALBUM"
                            placeholder: "Local Library"
                            inputRef: albumInput
                            TextInput {
                                id: albumInput
                                anchors.fill: parent
                                anchors.leftMargin: 12
                                anchors.rightMargin: 12
                                color: Theme.textPrimary
                                selectionColor: Theme.accentMedium
                                selectedTextColor: Theme.textPrimary
                                font.pixelSize: 13
                                verticalAlignment: TextInput.AlignVCenter
                                clip: true
                                onAccepted: dialog.saveChanges()
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    visible: albumInput.text.length === 0
                                    text: "Local Library"
                                    color: Theme.textMuted
                                    font.pixelSize: 13
                                }
                            }
                        }
                    }
                }

                // ---- Read-only file & playback details ---------------------
                Rectangle {
                    Layout.fillWidth: true
                    radius: 14
                    color: Theme.withAlpha(Theme.bgSurface, 0.6)
                    border.color: Theme.borderSubtle
                    border.width: 1
                    implicitHeight: infoCol.implicitHeight + 24

                    ColumnLayout {
                        id: infoCol
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 10

                        GridLayout {
                            Layout.fillWidth: true
                            columns: 4
                            columnSpacing: 12
                            rowSpacing: 4

                            InfoStat {
                                Layout.fillWidth: true
                                label: "DURATION"
                                value: dialog.details.durationText || "--:--"
                                mono: true
                            }
                            InfoStat {
                                Layout.fillWidth: true
                                label: "FORMAT"
                                value: dialog.details.format || "—"
                            }
                            InfoStat {
                                Layout.fillWidth: true
                                label: "FILE SIZE"
                                value: dialog.details.fileSizeText || "—"
                            }
                            InfoStat {
                                Layout.fillWidth: true
                                label: "PLAYS"
                                value: String(dialog.details.playCount !== undefined ? dialog.details.playCount : 0)
                                mono: true
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            height: 1
                            color: Theme.borderSubtle
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Text {
                                    text: "FILE LOCATION"
                                    color: Theme.textMuted
                                    font.pixelSize: 9
                                    font.bold: true
                                    font.letterSpacing: 1.2
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: dialog.details.filePath || ""
                                    color: Theme.textSecondary
                                    font.pixelSize: 11
                                    font.family: "Consolas"
                                    elide: Text.ElideMiddle
                                }
                            }

                            IconButton {
                                diameter: 30
                                iconSize: 14
                                iconName: "folder"
                                tip: "Show in Explorer"
                                onClicked: trackModel.openFileLocation(dialog.details.filePath || "")
                            }
                        }
                    }
                }

                // ---- Footer ------------------------------------------------
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: "Saved to your Sonora library (original audio file is unchanged)."
                        color: Theme.textMuted
                        font.pixelSize: 10
                    }

                    PillButton {
                        text: "Cancel"
                        variant: "ghost"
                        onClicked: dialog.closeDialog()
                    }
                    PillButton {
                        text: "Save Changes"
                        icon: "check"
                        variant: "primary"
                        enabled: titleInput.text.trim().length > 0
                        onClicked: dialog.saveChanges()
                    }
                }
            }
        }
    }

    component EditField: ColumnLayout {
        id: ef
        property string label: ""
        property string placeholder: ""
        property var inputRef: null
        default property alias inputItem: inputContainer.data

        spacing: 4

        Text {
            text: ef.label
            color: Theme.textMuted
            font.pixelSize: 9
            font.bold: true
            font.letterSpacing: 1.3
        }

        Rectangle {
            id: inputContainer
            Layout.fillWidth: true
            Layout.preferredHeight: 36
            radius: 10
            color: Theme.withAlpha(Theme.bgSurface, 0.9)
            border.color: (ef.inputRef && ef.inputRef.activeFocus) ? Theme.accent : Theme.borderSubtle
            border.width: 1
            Behavior on border.color { ColorAnimation { duration: 120 } }
        }
    }

    component InfoStat: ColumnLayout {
        property string label: ""
        property string value: ""
        property bool mono: false
        spacing: 2

        Text {
            text: label
            color: Theme.textMuted
            font.pixelSize: 9
            font.bold: true
            font.letterSpacing: 1.2
        }
        Text {
            Layout.fillWidth: true
            text: value
            color: Theme.textPrimary
            font.pixelSize: 12
            font.bold: true
            font.family: mono ? "Consolas" : ""
            elide: Text.ElideRight
        }
    }
}
