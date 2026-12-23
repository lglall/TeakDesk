import QtQuick

Item {
    id: root

    property bool checked: false

    signal toggled(bool checked)

    implicitWidth: 40
    implicitHeight: 22
    activeFocusOnTab: true

    Keys.onSpacePressed: root.toggled(!root.checked)
    Keys.onReturnPressed: root.toggled(!root.checked)

    Rectangle {
        anchors.fill: parent
        radius: Theme.radiusFull
        color: root.checked ? Theme.accent : Theme.bgSurfaceActive
        border.width: root.activeFocus ? 2 : 1
        border.color: root.activeFocus ? Theme.focusRing : Theme.borderSubtle

        Rectangle {
            width: 16
            height: 16
            radius: Theme.radiusFull
            y: (parent.height - height) / 2
            x: root.checked ? parent.width - width - (parent.border.width + 2) : parent.border.width + 2
            color: root.checked ? Theme.textOnAccent : Theme.textSecondary
        }
    }

    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: {
            root.forceActiveFocus()
            root.toggled(!root.checked)
        }
    }
}
