import QtQuick

// Unified artwork view: track artwork, playlist covers, graceful fallback icon, fade-in.
Rectangle {
    id: art
    property int trackId: -1
    property int playlistId: -1
    property int revision: 0
    property bool hasArtwork: true
    property int sourceSize: 256
    property string fallbackIcon: "music"
    property color fallbackColor: Theme.accent
    property color fallbackBg: Theme.bgSurface
    property bool showFallbackIcon: true
    property real imageOpacity: 1.0
    property bool asynchronous: true
    property bool cacheImage: false
    property bool circular: false
    property int fillMode: Image.PreserveAspectCrop

    readonly property bool hasSource: (trackId > 0 && hasArtwork) || playlistId > 0
    readonly property string url: (trackId > 0 && hasArtwork)
        ? ("image://artwork/" + trackId + "?v=" + revision + (circular ? "&circle=1" : ""))
        : (playlistId > 0 ? ("image://artwork/playlist_" + playlistId + "?v=" + revision + (circular ? "&circle=1" : "")) : "")

    color: fallbackBg
    clip: true

    Image {
        id: img
        anchors.fill: parent
        source: art.url
        sourceSize.width: art.sourceSize
        sourceSize.height: art.sourceSize
        fillMode: art.fillMode
        asynchronous: art.asynchronous
        cache: art.cacheImage
        smooth: true
        opacity: status === Image.Ready ? art.imageOpacity : 0
        Behavior on opacity { NumberAnimation { duration: 280; easing.type: Easing.OutCubic } }
    }

    AppIcon {
        anchors.centerIn: parent
        visible: art.showFallbackIcon && (!art.hasSource || img.status !== Image.Ready)
        name: art.fallbackIcon
        size: Math.max(12, Math.round(Math.min(art.width, art.height) * 0.36))
        color: art.fallbackColor
    }
}
