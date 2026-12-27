import QtQuick

// Sonora logo mark (bundled high-resolution transparent PNG asset).
Item {
    id: root
    property int size: 28

    width: size
    height: size

    Image {
        anchors.fill: parent
        source: "qrc:/assets/sonora-logo.png"
        fillMode: Image.PreserveAspectFit
        smooth: true
        mipmap: true
    }
}
