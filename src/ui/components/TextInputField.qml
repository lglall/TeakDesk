import QtQuick

// 单行文本输入：纯 QtQuick 自绘输入框（不引入 QtQuick.Controls），统一令牌样式与焦点环
Rectangle {
    id: root

    property alias text: input.text
    property string placeholder: ""

    signal accepted()

    implicitWidth: 180
    implicitHeight: Theme.space6
    color: Theme.bgSurfaceActive
    radius: Theme.radiusMd
    border.width: activeFocus ? 2 : 1
    border.color: activeFocus ? Theme.focusRing : Theme.borderSubtle
    clip: true

    Text {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: Theme.space3
        anchors.rightMargin: Theme.space3
        anchors.verticalCenter: parent.verticalCenter
        visible: input.text.length === 0
        text: root.placeholder
        color: Theme.textDisabled
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontBody
        elide: Text.ElideRight
    }

    TextInput {
        id: input
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: Theme.space3
        anchors.rightMargin: Theme.space3
        anchors.verticalCenter: parent.verticalCenter
        color: Theme.textPrimary
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontBody
        selectionColor: Theme.accent
        selectedTextColor: Theme.textOnAccent
        selectByMouse: true
        activeFocusOnTab: true
        clip: true
        onAccepted: root.accepted()
    }
}
