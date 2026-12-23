import QtQuick

Item {
    id: root

    property string effectiveMaterial: "solid"
    property bool windowActive: true
    property bool windowVisible: true

    readonly property real fillAlpha: 1.0

    Rectangle {
        anchors.fill: parent
        color: Qt.rgba(Theme.bgWindow.r, Theme.bgWindow.g, Theme.bgWindow.b, root.fillAlpha)
    }

    Rectangle {
        anchors.fill: parent
        color: "transparent"
        border.color: Theme.borderStrong
        border.width: 1
    }
}
