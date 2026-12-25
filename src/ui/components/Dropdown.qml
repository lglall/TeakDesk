import QtQuick

Item {
    id: root

    property var options: []
    property string currentValue: ""
    property bool opened: false
    property Item popupItem: null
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

    // 不使用 QtQuick.Controls，自绘下拉框：弹层动态挂到 Window.contentItem 顶层，
    // 关闭/隐藏/销毁时同步移除弹层，避免浮层残留在窗口上层
    function openPopup() {
        const win = Window.window
        if (opened || !win)
            return
        opened = true
        const layer = popupComponent.createObject(win.contentItem, { "dropdown": root })
        if (!layer) {
            opened = false
            return
        }
        popupItem = layer
        layer.activate()
    }

    function closePopup(restoreFocus) {
        if (!opened && !popupItem)
            return
        opened = false
        if (popupItem) {
            popupItem.visible = false
            popupItem.destroy()
            popupItem = null
        }
        if (restoreFocus)
            root.forceActiveFocus()
    }

    function toggle() {
        if (opened)
            closePopup(true)
        else
            openPopup()
    }

    function selectIndex(index) {
        if (index < 0 || index >= options.length)
            return
        const value = options[index].value
        closePopup(true)
        if (value !== currentValue)
            activated(value)
    }

    onVisibleChanged: {
        if (!visible)
            closePopup(false)
    }

    Component.onDestruction: {
        if (popupItem)
            closePopup(false)
    }

    Keys.onSpacePressed: root.toggle()
    Keys.onReturnPressed: root.toggle()
    Keys.onEnterPressed: root.toggle()

    Rectangle {
        anchors.fill: parent
        radius: Theme.radiusMd
        color: mouseArea.containsMouse || root.opened ? Theme.bgSurfaceHover : Theme.bgSurfaceActive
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

    Component {
        id: popupComponent

        Item {
            id: popupLayer

            property Item dropdown: null

            width: parent ? parent.width : 0
            height: parent ? parent.height : 0
            z: 1000

            function activate() {
                // 弹层坐标系与窗口内容区一致，按控件底部定位面板并把键盘焦点交给列表
                if (!dropdown)
                    return
                const point = dropdown.mapToItem(popupLayer, 0, dropdown.height + Theme.space1)
                panel.x = point.x
                panel.y = point.y
                list.currentIndex = dropdown.currentIndex
                list.forceActiveFocus()
            }

            MouseArea {
                anchors.fill: parent
                acceptedButtons: Qt.AllButtons
                onPressed: popupLayer.dropdown.closePopup(false)
            }

            Rectangle {
                id: panel

                x: 0
                y: 0
                width: popupLayer.dropdown ? popupLayer.dropdown.width : 0
                height: list.height + Theme.space1 * 2
                color: Theme.bgSurface
                radius: Theme.radiusMd
                border.color: Theme.borderSubtle
                border.width: 1

                // 面板内吞掉鼠标事件，防止点击选项时穿透到外层关闭遮罩
                MouseArea {
                    anchors.fill: parent
                    acceptedButtons: Qt.AllButtons
                    onClicked: {}
                    onPressed: {}
                }

                ListView {
                    id: list

                    x: Theme.space1
                    y: Theme.space1
                    width: parent.width - Theme.space1 * 2
                    height: Math.min(contentHeight, 220)
                    clip: true
                    model: popupLayer.dropdown ? popupLayer.dropdown.options : []
                    spacing: 0

                    Keys.onUpPressed: currentIndex = Math.max(0, currentIndex - 1)
                    Keys.onDownPressed: currentIndex = Math.min(count - 1, currentIndex + 1)
                    Keys.onReturnPressed: popupLayer.dropdown.selectIndex(list.currentIndex)
                    Keys.onEnterPressed: popupLayer.dropdown.selectIndex(list.currentIndex)
                    Keys.onEscapePressed: popupLayer.dropdown.closePopup(true)

                    delegate: Rectangle {
                        id: row

                        required property var modelData
                        required property int index
                        readonly property bool selected:
                            modelData.value === popupLayer.dropdown.currentValue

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
                            onClicked: popupLayer.dropdown.selectIndex(row.index)
                        }
                    }
                }
            }
        }
    }
}
