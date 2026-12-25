import QtQuick

Item {
    id: root

    property string title: ""
    property bool collapsed: false
    property Item menuLayer: null
    readonly property bool menuOpen: menuLayer !== null

    signal settingsClicked()
    signal deleteClicked()
    signal collapseClicked()

    // 通用插件标题栏：标题居中省略，右侧固定“设置（弹出菜单）+ 折叠”两个按钮；
    // 按钮不参与键盘焦点，避免抢占桌面组件的键盘交互
    implicitHeight: Theme.pluginHeader

    function openMenu() {
        const win = Window.window
        if (menuOpen || !win)
            return
        const layer = menuComponent.createObject(win.contentItem, {
            "owner": root,
            "anchorItem": settingsButton
        })
        if (!layer)
            return
        menuLayer = layer
        layer.activate()
    }

    function closeMenu() {
        if (!menuLayer)
            return
        const layer = menuLayer
        menuLayer = null
        layer.visible = false
        layer.destroy()
    }

    function toggleMenu() {
        if (menuOpen)
            closeMenu()
        else
            openMenu()
    }

    function actionLabel(action) {
        return action === "delete" ? qsTr("Delete") : qsTr("Settings")
    }

    onVisibleChanged: {
        if (!visible)
            closeMenu()
    }

    Component.onDestruction: closeMenu()

    Text {
        anchors.centerIn: parent
        width: Math.max(0, root.width - (actions.width + Theme.space1) * 2)
        horizontalAlignment: Text.AlignHCenter
        text: root.title
        color: Theme.textSecondary
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontCaption
        font.weight: Theme.fontWeightMedium
        elide: Text.ElideRight
    }

    Row {
        id: actions
        anchors.right: parent.right
        anchors.rightMargin: Theme.space1
        anchors.verticalCenter: parent.verticalCenter
        spacing: Theme.space1

        // 设置按钮弹出菜单：设置（占位）+ 删除
        IconButton {
            id: settingsButton

            width: Theme.pluginHeader - 8
            height: Theme.pluginHeader - 8
            focusable: false
            onClicked: root.toggleMenu()

            Item {
                anchors.centerIn: parent
                width: 12
                height: 12

                Rectangle {
                    x: 0
                    y: 1.5
                    width: 12
                    height: 1.5
                    color: settingsButton.glyphColor
                }

                Rectangle {
                    x: 0
                    y: 5.25
                    width: 12
                    height: 1.5
                    color: settingsButton.glyphColor
                }

                Rectangle {
                    x: 0
                    y: 9
                    width: 12
                    height: 1.5
                    color: settingsButton.glyphColor
                }

                Rectangle {
                    x: 3.5
                    y: 0
                    width: 3
                    height: 3
                    radius: 1.5
                    color: settingsButton.glyphColor
                }

                Rectangle {
                    x: 7
                    y: 4.5
                    width: 3
                    height: 3
                    radius: 1.5
                    color: settingsButton.glyphColor
                }

                Rectangle {
                    x: 2
                    y: 8.25
                    width: 3
                    height: 3
                    radius: 1.5
                    color: settingsButton.glyphColor
                }
            }
        }

        IconButton {
            id: collapseButton

            width: Theme.pluginHeader - 8
            height: Theme.pluginHeader - 8
            focusable: false
            onClicked: root.collapseClicked()

            Item {
                anchors.centerIn: parent
                width: 10
                height: 10
                rotation: root.collapsed ? 0 : 180

                Rectangle {
                    x: -0.25
                    y: 4.25
                    width: 6.5
                    height: 1.5
                    radius: 0.75
                    color: collapseButton.glyphColor
                    rotation: 45
                }

                Rectangle {
                    x: 3.75
                    y: 4.25
                    width: 6.5
                    height: 1.5
                    radius: 0.75
                    color: collapseButton.glyphColor
                    rotation: -45
                }
            }
        }
    }

    // 不使用 QtQuick.Controls，自绘设置菜单：动态挂到 Window.contentItem 顶层，
    // 在设置按钮下方右对齐并夹取在窗口内；关闭/隐藏/销毁时同步移除浮层
    Component {
        id: menuComponent

        Item {
            id: menuLayer

            property Item owner: null
            property Item anchorItem: null

            width: parent ? parent.width : 0
            height: parent ? parent.height : 0
            z: 1000

            function activate() {
                if (!anchorItem)
                    return
                const point = anchorItem.mapToItem(menuLayer, anchorItem.width,
                                                   anchorItem.height + Theme.space1)
                const panelHeight = Theme.space6 * 2 + Theme.space1 * 2
                panel.x = Math.max(Theme.space2,
                                   Math.min(point.x - panel.width,
                                            width - panel.width - Theme.space2))
                panel.y = Math.max(Theme.space2,
                                   Math.min(point.y, height - panelHeight - Theme.space2))
                menuLayer.forceActiveFocus()
            }

            Keys.onEscapePressed: {
                if (menuLayer.owner)
                    menuLayer.owner.closeMenu()
            }

            // 点击菜单外部关闭
            MouseArea {
                anchors.fill: parent
                acceptedButtons: Qt.AllButtons
                onPressed: {
                    if (menuLayer.owner)
                        menuLayer.owner.closeMenu()
                }
            }

            Rectangle {
                id: panel

                x: 0
                y: 0
                width: Theme.space6 * 4
                height: menuColumn.height + Theme.space1 * 2
                color: Theme.bgSurface
                radius: Theme.radiusMd
                border.color: Theme.borderSubtle
                border.width: 1

                // 面板内吞掉鼠标事件，防止点击菜单项穿透到外部关闭遮罩
                MouseArea {
                    anchors.fill: parent
                    acceptedButtons: Qt.AllButtons
                    onPressed: {}
                    onClicked: {}
                }

                Column {
                    id: menuColumn

                    x: Theme.space1
                    y: Theme.space1
                    width: parent.width - Theme.space1 * 2
                    spacing: 0

                    Repeater {
                        model: [
                            { "action": "settings" },
                            { "action": "delete" }
                        ]

                        delegate: Rectangle {
                            id: menuRow

                            required property var modelData

                            readonly property bool dangerItem: modelData.action === "delete"

                            width: menuColumn.width
                            height: Theme.space6
                            radius: Theme.radiusSm
                            color: dangerItem
                                   ? (rowMouse.containsMouse ? Theme.danger : "transparent")
                                   : (rowMouse.containsMouse ? Theme.bgSurfaceHover : "transparent")

                            Text {
                                anchors.left: parent.left
                                anchors.leftMargin: Theme.space3
                                anchors.right: parent.right
                                anchors.rightMargin: Theme.space3
                                anchors.verticalCenter: parent.verticalCenter
                                text: root.actionLabel(menuRow.modelData.action)
                                elide: Text.ElideRight
                                color: menuRow.dangerItem
                                       ? (rowMouse.containsMouse ? Theme.textOnDanger : Theme.danger)
                                       : Theme.textPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontBody
                            }

                            MouseArea {
                                id: rowMouse

                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    const bar = menuLayer.owner
                                    if (!bar)
                                        return
                                    const action = menuRow.modelData.action
                                    bar.closeMenu()
                                    if (action === "delete")
                                        bar.deleteClicked()
                                    else
                                        bar.settingsClicked()
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
