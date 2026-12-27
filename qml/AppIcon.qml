import QtQuick

Image {
    id: icon
    property string name: ""
    property color color: Theme.textPrimary
    property int size: Theme.iconMd

    width: size
    height: size
    sourceSize.width: Math.max(24, size * 2)
    sourceSize.height: Math.max(24, size * 2)
    smooth: true
    mipmap: true
    cache: false
    fillMode: Image.PreserveAspectFit
    source: name.length > 0
            ? ("image://icons/" + name + "/" + color.toString().replace("#", ""))
            : ""
}
