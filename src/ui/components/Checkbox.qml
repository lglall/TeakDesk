import QtQuick

Item {
    id: root

    property bool checked: false
    property string text: ""
    readonly property bool hovered: mouseArea.containsMouse

    signal toggled(bool checked)

    implicitWidth: row.implicitWidth
    implicitHeight: row.implicitHeight
    activeFocusOnTab: true

    function toggle() {
        root.toggled(!root.checked)
    }

    Keys.onSpacePressed: root.toggle()
    Keys.onReturnPressed: root.toggle()
    Keys.onEnterPressed: root.toggle()

    Row {
        id: row
        anchors.left: parent.left
        anchors.verticalCenter: parent.verticalCenter
        spacing: Theme.space2

        // 自绘方框与对勾图元，不依赖 QtQuick.Controls 与图标资源；焦点描边用 2px focusRing
        Rectangle {
            id: box
            anchors.verticalCenter: parent.verticalCenter
            width: Theme.space4 + Theme.space1
            height: Theme.space4 + Theme.space1
            radius: Theme.radiusSm
            color: root.checked ? Theme.accent : Theme.bgSurfaceActive
            border.width: root.activeFocus ? 2 : 1
            border.color: root.activeFocus ? Theme.focusRing
                        : root.checked ? Theme.accent
                        : root.hovered ? Theme.borderStrong
                        : Theme.borderSubtle

            Rectangle {
                visible: root.checked
                x: 4.5
                y: 11
                width: 5
                height: 2
                radius: 1
                color: Theme.textOnAccent
                rotation: 45
                transformOrigin: Item.Center
            }

            Rectangle {
                visible: root.checked
                x: 6.5
                y: 8.5
                width: 10
                height: 2
                radius: 1
                color: Theme.textOnAccent
                rotation: -45
                transformOrigin: Item.Center
            }
        }

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: root.text
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
        }
    }

    MouseArea {
        id: mouseArea
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: {
            root.forceActiveFocus()
            root.toggle()
        }
    }
}
