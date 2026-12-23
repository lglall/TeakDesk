import QtQuick
import QtQuick.Controls.Basic

Item {
    id: root

    property var options: []
    property string currentValue: ""
    signal activated(string value)

    readonly property int currentIndex: {
        for (let i = 0; i < options.length; ++i) {
            if (options[i].value === currentValue)
                return i
        }
        return -1
    }
    readonly property string currentText: currentIndex >= 0 ? options[currentIndex].text : ""

    implicitWidth: 160
    implicitHeight: 32
    activeFocusOnTab: true

    function toggle() {
        if (popup.opened)
            popup.close()
        else
            popup.open()
    }

    function selectIndex(index) {
        if (index < 0 || index >= options.length)
            return
        popup.close()
        root.forceActiveFocus()
        const value = options[index].value
        if (value !== currentValue)
            activated(value)
    }

    Keys.onSpacePressed: root.toggle()
    Keys.onReturnPressed: root.toggle()
    Keys.onEnterPressed: root.toggle()

    Rectangle {
        anchors.fill: parent
        radius: Theme.radiusMd
        color: mouseArea.containsMouse || popup.opened ? Theme.bgSurfaceHover : Theme.bgSurfaceActive
        border.width: root.activeFocus ? 2 : 1
        border.color: root.activeFocus ? Theme.focusRing : Theme.borderSubtle

        Text {
            anchors.left: parent.left
            anchors.leftMargin: Theme.space3
            anchors.right: chevron.left
            anchors.rightMargin: Theme.space2
            anchors.verticalCenter: parent.verticalCenter
            text: root.currentText
            elide: Text.ElideRight
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
        }

        Item {
            id: chevron
            anchors.right: parent.right
            anchors.rightMargin: Theme.space3
            anchors.verticalCenter: parent.verticalCenter
            width: 9
            height: 5

            Rectangle {
                x: 0
                anchors.verticalCenter: parent.verticalCenter
                width: 6
                height: 1.5
                color: Theme.textSecondary
                rotation: 45
            }

            Rectangle {
                x: 4
                anchors.verticalCenter: parent.verticalCenter
                width: 6
                height: 1.5
                color: Theme.textSecondary
                rotation: -45
            }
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

    Popup {
        id: popup
        y: root.height + Theme.space1
        width: root.width
        padding: Theme.space1
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        focus: true

        onOpened: {
            list.currentIndex = root.currentIndex
            list.forceActiveFocus()
        }

        background: Rectangle {
            color: Theme.bgSurface
            radius: Theme.radiusMd
            border.color: Theme.borderSubtle
            border.width: 1
        }

        contentItem: ListView {
            id: list
            implicitHeight: Math.min(contentHeight, 220)
            clip: true
            model: root.options
            spacing: 0

            Keys.onUpPressed: currentIndex = Math.max(0, currentIndex - 1)
            Keys.onDownPressed: currentIndex = Math.min(count - 1, currentIndex + 1)
            Keys.onReturnPressed: root.selectIndex(list.currentIndex)
            Keys.onEnterPressed: root.selectIndex(list.currentIndex)

            delegate: Rectangle {
                id: row

                required property var modelData
                required property int index
                readonly property bool selected: modelData.value === root.currentValue

                width: list.width
                height: 32
                radius: Theme.radiusSm
                color: selected ? Theme.bgSurfaceActive
                     : rowMouse.containsMouse ? Theme.bgSurfaceHover
                     : "transparent"

                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: Theme.space3
                    anchors.right: parent.right
                    anchors.rightMargin: Theme.space3
                    anchors.verticalCenter: parent.verticalCenter
                    text: row.modelData.text
                    elide: Text.ElideRight
                    color: row.selected ? Theme.textPrimary : Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                    font.weight: row.selected ? Theme.fontWeightSemiBold : Theme.fontWeightRegular
                }

                MouseArea {
                    id: rowMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.selectIndex(row.index)
                }
            }
        }
    }
}
