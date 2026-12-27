import QtQuick
import QtQuick.Layouts

// 设置对话框共享列表框：统一外框底色/圆角/描边并内置右侧滚动条；
// 内容区右边界让出滚动条宽度，内部放置 Flickable 或 ListView，高度由使用方指定
Rectangle {
    id: root

    property alias flickable: scrollBar.flickable
    default property alias content: contentArea.data

    Layout.fillWidth: true
    color: Theme.bgSurface
    radius: Theme.radiusMd
    border.width: 1
    border.color: Theme.borderSubtle
    clip: true

    Item {
        id: contentArea
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.right: scrollBar.left
    }

    ScrollBar {
        id: scrollBar
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: Theme.space2
    }
}
