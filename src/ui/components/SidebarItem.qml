import QtQuick

Rectangle {
    id: root

    property string text: ""
    property bool selected: false

    signal clicked()

    implicitWidth: Theme.sidebarWidth
    implicitHeight: 36
    radius: Theme.radiusMd
    color: selected ? Theme.bgSurfaceActive
         : mouseArea.containsMouse ? Theme.bgSurfaceHover
         : "transparent"
    activeFocusOnTab: true
    border.width: activeFocus ? 2 : 0
    border.color: Theme.focusRing

    Keys.onSpacePressed: root.clicked()
    Keys.onReturnPressed: root.clicked()

    Rectangle {
        visible: root.selected
        anchors.left: parent.left
        anchors.verticalCenter: parent.verticalCenter
        width: 3
        height: 16
        radius: Theme.radiusSm
        color: Theme.accent
    }

    Text {
        anchors.left: parent.left
        anchors.leftMargin: Theme.space4
        anchors.right: parent.right
        anchors.rightMargin: Theme.space2
        anchors.verticalCenter: parent.verticalCenter
        text: root.text
        elide: Text.ElideRight
        color: root.selected ? Theme.textPrimary : Theme.textSecondary
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontBody
        font.weight: root.selected ? Theme.fontWeightSemiBold : Theme.fontWeightRegular
    }

    MouseArea {
        id: mouseArea
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: {
            root.forceActiveFocus()
            root.clicked()
        }
    }
}
