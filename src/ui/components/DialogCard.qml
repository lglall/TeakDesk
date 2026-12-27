import QtQuick
import QtQuick.Layouts

// 设置对话框共享卡片：统一底色、圆角、描边与内边距；
// 高度由内容列隐式高度推导（anchors.fill 本身不贡献 implicitHeight），避免卡片塌陷
Rectangle {
    id: root

    property alias spacing: contentLayout.spacing
    default property alias content: contentLayout.data

    Layout.fillWidth: true
    implicitHeight: contentLayout.implicitHeight + Theme.space4 * 2
    color: Theme.bgSurface
    radius: Theme.radiusLg
    border.width: 1
    border.color: Theme.borderSubtle

    ColumnLayout {
        id: contentLayout
        anchors.fill: parent
        anchors.margins: Theme.space4
        spacing: Theme.space3
    }
}
