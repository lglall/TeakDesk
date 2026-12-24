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
    property Item surface

    x: itemX
    y: itemY
    width: itemWidth
    height: itemHeight
    radius: Theme.radiusMd
    color: Theme.bgSurface
    border.width: 1
    border.color: headerDrag.pressed ? Theme.accent : Theme.borderStrong
    z: headerDrag.pressed ? 2 : 0

    onChildItemsChanged: syncChildren()
    Component.onCompleted: syncChildren()

    function syncChildren() {
        const items = root.childItems ? root.childItems : []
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
        }
    }

    MouseArea {
        id: headerDrag
        z: 2
        x: 0
        y: 0
        width: parent.width
        height: Theme.pluginHeader
        hoverEnabled: true
        cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor

        property real pressOffsetX: 0
        property real pressOffsetY: 0

        onPressed: function(mouse) {
            pressOffsetX = mouse.x
            pressOffsetY = mouse.y
            DesktopLayout.beginItemDrag(root.itemIndex)
            if (root.surface)
                root.surface.raiseItem(root)
        }

        onPositionChanged: function(mouse) {
            if (!headerDrag.pressed || !root.surface)
                return
            const point = headerDrag.mapToItem(root.surface, mouse.x, mouse.y)
            const rawX = point.x - headerDrag.pressOffsetX
            const rawY = point.y - headerDrag.pressOffsetY
            const snapped = DesktopLayout.snapPosition(root.itemIndex, rawX, rawY,
                                                       root.surface.width, root.surface.height)
            DesktopLayout.moveItem(root.itemIndex, snapped.x, snapped.y, false)
        }

        onReleased: {
            if (!root.surface)
                return
            root.surface.releaseItem(root)
            DesktopLayout.finishItemDrop(root.itemIndex, root.surface.width, root.surface.height)
        }

        onCanceled: {
            if (!root.surface)
                return
            root.surface.releaseItem(root)
            DesktopLayout.commitItemPosition(root.itemIndex)
        }
    }

    PluginTitleBar {
        z: 3
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: Theme.pluginHeader
        title: root.pluginName
        collapsed: root.collapsed
        onCollapseClicked: DesktopLayout.setCollapsed(root.itemIndex, !root.collapsed)
    }

    Repeater {
        id: childrenRepeater
        model: childrenModel

        delegate: DesktopItem {
            visible: !root.collapsed
            surface: root.surface
            containerRow: root.itemIndex
            childIndex: index
            pluginName: model.pluginName
            itemX: model.childX
            itemY: model.childY
            itemWidth: model.childWidth
            itemHeight: model.childHeight
            resizable: model.resizable
            collapsed: model.collapsed
            widgetSource: model.widgetSource
            raiseTarget: root
        }
    }
}
