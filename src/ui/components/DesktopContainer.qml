import QtQuick

Rectangle {
    id: root

    property int itemIndex
    property string pluginName
    property real itemX
    property real itemY
    property real itemWidth
    property real itemHeight
    property bool collapsed: false
    property url widgetSource
    property var childItems: []
    // 容器子项的文件夹条目旁路缓存：folderEntries 为嵌套对象数组，放进 ListModel 动态角色会被转换丢失
    property var childFolderEntries: []
    property Item surface

    x: itemX
    y: itemY
    width: itemWidth
    height: itemHeight
    radius: Theme.radiusMd
    color: Theme.bgSurface
    border.width: 1
    border.color: headerDrag.leftPressed ? Theme.borderSelected : Theme.borderStrong
    z: headerDrag.leftPressed ? 2 : 0

    onChildItemsChanged: syncChildren()
    Component.onCompleted: syncChildren()

    // 用 ListModel 原地 set/append 同步子项：数量不变时只更新内容与坐标，不重建 delegate；
    // folderEntries 是嵌套对象数组，单独以并行 JS 数组保存并整体赋值，delegate 按 index 读取
    function syncChildren() {
        const items = root.childItems ? root.childItems : []
        const entriesList = []
        for (let i = 0; i < items.length; ++i) {
            const child = items[i]
            entriesList.push(child.folderEntries ? child.folderEntries : [])
        }
        root.childFolderEntries = entriesList
        if (childrenModel.count === items.length) {
            for (let i = 0; i < items.length; ++i) {
                const child = items[i]
                childrenModel.set(i, {
                    pluginId: child.pluginId,
                    pluginName: child.pluginName,
                    childX: child.x,
                    childY: child.y,
                    childWidth: child.width,
                    childHeight: child.height,
                    resizable: child.resizable,
                    collapsed: child.collapsed,
                    titleBarVisible: child.titleBarVisible,
                    backgroundVisible: child.backgroundVisible === undefined ? true : !!child.backgroundVisible,
                    iconSource: child.iconSource ? String(child.iconSource) : "",
                    folderDisplay: child.folderDisplay ? String(child.folderDisplay) : "grid",
                    widgetSource: child.widgetSource
                })
            }
            return
        }
        childrenModel.clear()
        for (let i = 0; i < items.length; ++i) {
            const child = items[i]
            childrenModel.append({
                pluginId: child.pluginId,
                pluginName: child.pluginName,
                childX: child.x,
                childY: child.y,
                childWidth: child.width,
                childHeight: child.height,
                resizable: child.resizable,
                collapsed: child.collapsed,
                titleBarVisible: child.titleBarVisible,
                backgroundVisible: child.backgroundVisible === undefined ? true : !!child.backgroundVisible,
                iconSource: child.iconSource ? String(child.iconSource) : "",
                folderDisplay: child.folderDisplay ? String(child.folderDisplay) : "grid",
                widgetSource: child.widgetSource
            })
        }
    }

    ListModel {
        id: childrenModel
    }

    Loader {
        id: emptyLoader
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.leftMargin: Theme.containerPadding
        anchors.rightMargin: Theme.containerPadding
        anchors.bottomMargin: Theme.containerPadding
        anchors.topMargin: Theme.pluginHeader + Theme.containerPadding
        visible: childrenModel.count === 0 && !root.collapsed
        source: childrenModel.count === 0 ? root.widgetSource : ""
        onLoaded: {
            item.width = Qt.binding(function() { return emptyLoader.width })
            item.height = Qt.binding(function() { return emptyLoader.height })
            item.pluginName = Qt.binding(function() { return root.pluginName })
            item.titleBarVisible = Qt.binding(function() { return true })
        }
    }

    // 容器主体空白区消费左右键，避免穿透到桌面空白区误触发切页、双击隐藏或桌面右键菜单；标题栏、子项与缩放手柄位于其上层
    MouseArea {
        id: bodyBlocker
        z: 0
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton | Qt.RightButton
    }

    // 标题栏空白区域充当整体拖动条；坐标换算到桌面画布后由 C++ snapPosition 磁吸，松手才写盘
    // 不设置手形光标，悬停保持系统默认箭头；仅左键触发拖动，右键只消费事件避免穿透到桌面空白区
    MouseArea {
        id: headerDrag
        z: 2
        x: 0
        y: 0
        width: parent.width
        height: Theme.pluginHeader
        acceptedButtons: Qt.LeftButton | Qt.RightButton

        property bool leftPressed: false
        property real pressOffsetX: 0
        property real pressOffsetY: 0

        onPressed: function(mouse) {
            if (mouse.button !== Qt.LeftButton) {
                leftPressed = false
                return
            }
            leftPressed = true
            pressOffsetX = mouse.x
            pressOffsetY = mouse.y
            DesktopLayout.beginItemDrag(root.itemIndex)
            if (root.surface)
                root.surface.raiseItem(root)
        }

        onPositionChanged: function(mouse) {
            if (!leftPressed || !root.surface)
                return
            const point = headerDrag.mapToItem(root.surface, mouse.x, mouse.y)
            const rawX = point.x - headerDrag.pressOffsetX
            const rawY = point.y - headerDrag.pressOffsetY
            const snapped = DesktopLayout.snapPosition(root.itemIndex, rawX, rawY,
                                                       root.surface.width, root.surface.height)
            DesktopLayout.moveItem(root.itemIndex, snapped.x, snapped.y, false)
        }

        onReleased: function(mouse) {
            if (mouse.button !== Qt.LeftButton || !leftPressed)
                return
            leftPressed = false
            if (!root.surface)
                return
            root.surface.releaseItem(root)
            DesktopLayout.finishItemDrop(root.itemIndex, root.surface.width, root.surface.height)
        }

        onCanceled: {
            if (!leftPressed)
                return
            leftPressed = false
            if (!root.surface)
                return
            root.surface.releaseItem(root)
            DesktopLayout.commitItemPosition(root.itemIndex)
        }
    }

    // 容器始终显示标题栏；折叠仅隐藏子项，宽度保持展开后的内容宽度
    PluginTitleBar {
        z: 3
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: Theme.pluginHeader
        title: root.pluginName
        collapsed: root.collapsed
        onCollapseClicked: DesktopLayout.setCollapsed(root.itemIndex, !root.collapsed)
        // 容器删除连同其子项整体移除
        onDeleteClicked: DesktopLayout.removeItem(root.itemIndex)
    }

    Repeater {
        id: childrenRepeater
        model: childrenModel

        delegate: DesktopItem {
            // 子项可以是任意插件：titleBarVisible 由各插件按当前尺寸动态决定
            visible: !root.collapsed
            surface: root.surface
            containerRow: root.itemIndex
            childIndex: index
            pluginId: model.pluginId
            pluginName: model.pluginName
            itemX: model.childX
            itemY: model.childY
            itemWidth: model.childWidth
            itemHeight: model.childHeight
            resizable: model.resizable
            collapsed: model.collapsed
            titleBarVisible: model.titleBarVisible
            backgroundVisible: model.backgroundVisible === undefined ? true : !!model.backgroundVisible
            iconSource: model.iconSource ? String(model.iconSource) : ""
            folderDisplay: model.folderDisplay ? String(model.folderDisplay) : "grid"
            widgetSource: model.widgetSource
            folderEntries: root.childFolderEntries && root.childFolderEntries[index]
                           ? root.childFolderEntries[index] : []
            raiseTarget: root
        }
    }
}
