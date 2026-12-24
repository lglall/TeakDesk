import QtQuick

Rectangle {
    id: root

    property int itemIndex
    property int containerRow: -1
    property int childIndex: -1
    readonly property bool isChild: containerRow >= 0
    property string pluginName
    property real itemX
    property real itemY
    property real itemWidth
    property real itemHeight
    property bool resizable
    property bool collapsed: false
    property url widgetSource
    property Item surface
    property Item raiseTarget

    property bool resizing: false
    property string resizeHandle: ""
    property real resizeStartX: 0
    property real resizeStartY: 0
    property real resizeStartWidth: 0
    property real resizeStartHeight: 0
    property real resizePressX: 0
    property real resizePressY: 0

    property bool childDragging: false
    property real liveX: 0
    property real liveY: 0
    property real dragAbsX: 0
    property real dragAbsY: 0
    property real dragPressOffsetX: 0
    property real dragPressOffsetY: 0

    readonly property bool active: dragArea.pressed || resizing
    readonly property Item raisedItem: root.raiseTarget ? root.raiseTarget : root

    x: root.childDragging ? root.liveX : root.itemX
    y: root.childDragging ? root.liveY : root.itemY
    width: itemWidth
    height: itemHeight
    radius: Theme.radiusMd
    color: Theme.bgSurfaceActive
    border.width: 1
    border.color: active ? Theme.accent : Theme.borderSubtle
    z: active ? 2 : 0

    function updateRaised() {
        if (!root.surface)
            return
        if (root.active)
            root.surface.raiseItem(root.raisedItem)
        else
            root.surface.releaseItem(root.raisedItem)
    }

    function toggleCollapsed() {
        if (root.isChild)
            DesktopLayout.setChildCollapsed(root.containerRow, root.childIndex, !root.collapsed)
        else
            DesktopLayout.setCollapsed(root.itemIndex, !root.collapsed)
    }

    function releaseRaised() {
        if (root.surface)
            root.surface.releaseItem(root.raisedItem)
    }

    onActiveChanged: updateRaised()
    Component.onDestruction: releaseRaised()

    function beginResize(handle, point) {
        if (!root.resizable || !root.surface)
            return
        root.resizing = true
        root.resizeHandle = handle
        root.resizeStartX = root.itemX
        root.resizeStartY = root.itemY
        root.resizeStartWidth = root.itemWidth
        root.resizeStartHeight = root.itemHeight
        root.resizePressX = point.x
        root.resizePressY = point.y
    }

    function updateResize(point) {
        if (!root.resizing || !root.surface)
            return
        if (root.isChild) {
            DesktopLayout.resizeChild(root.containerRow, root.childIndex,
                                      root.resizeStartWidth, root.resizeStartHeight,
                                      point.x - root.resizePressX, point.y - root.resizePressY,
                                      root.resizeHandle, root.surface.width,
                                      root.surface.height, false)
            return
        }
        DesktopLayout.resizeItem(root.itemIndex, root.resizeStartX, root.resizeStartY,
                                 root.resizeStartWidth, root.resizeStartHeight,
                                 point.x - root.resizePressX, point.y - root.resizePressY,
                                 root.resizeHandle, root.surface.width, root.surface.height, false)
    }

    function endResize() {
        if (!root.resizing)
            return
        root.resizing = false
        root.resizeHandle = ""
        if (root.isChild)
            DesktopLayout.commitItemPosition(root.containerRow)
        else
            DesktopLayout.commitItemPosition(root.itemIndex)
    }

    Loader {
        id: widgetLoader
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: Theme.pluginHeader
        anchors.bottom: parent.bottom
        visible: !root.collapsed
        source: root.widgetSource
        onLoaded: {
            item.width = Qt.binding(function() { return widgetLoader.width })
            item.height = Qt.binding(function() { return widgetLoader.height })
            item.pluginName = Qt.binding(function() { return root.pluginName })
        }
    }

    MouseArea {
        id: dragArea
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor

        property real pressOffsetX: 0
        property real pressOffsetY: 0

        onPressed: function(mouse) {
            if (!root.surface)
                return
            if (root.isChild) {
                const point = dragArea.mapToItem(root.surface, mouse.x, mouse.y)
                const origin = root.mapToItem(root.surface, 0, 0)
                root.dragPressOffsetX = point.x - origin.x
                root.dragPressOffsetY = point.y - origin.y
                root.dragAbsX = origin.x
                root.dragAbsY = origin.y
                root.liveX = root.itemX
                root.liveY = root.itemY
                root.childDragging = true
                return
            }
            pressOffsetX = mouse.x
            pressOffsetY = mouse.y
            DesktopLayout.beginItemDrag(root.itemIndex)
        }

        onPositionChanged: function(mouse) {
            if (!dragArea.pressed || !root.surface)
                return
            if (root.isChild) {
                const point = dragArea.mapToItem(root.surface, mouse.x, mouse.y)
                const absX = point.x - root.dragPressOffsetX
                const absY = point.y - root.dragPressOffsetY
                root.dragAbsX = absX
                root.dragAbsY = absY
                const local = root.parent.mapFromItem(root.surface, absX, absY)
                root.liveX = local.x
                root.liveY = local.y
                return
            }
            const point = dragArea.mapToItem(root.surface, mouse.x, mouse.y)
            const rawX = point.x - dragArea.pressOffsetX
            const rawY = point.y - dragArea.pressOffsetY
            const snapped = DesktopLayout.snapPosition(root.itemIndex, rawX, rawY,
                                                       root.surface.width, root.surface.height)
            DesktopLayout.moveItem(root.itemIndex, snapped.x, snapped.y, false)
        }

        onReleased: {
            if (!root.surface)
                return
            root.releaseRaised()
            if (root.isChild) {
                const absX = root.dragAbsX
                const absY = root.dragAbsY
                const vw = root.surface.width
                const vh = root.surface.height
                root.childDragging = false
                DesktopLayout.finishChildDrag(root.containerRow, root.childIndex, absX, absY, vw,
                                              vh)
                return
            }
            DesktopLayout.finishItemDrop(root.itemIndex, root.surface.width, root.surface.height)
        }

        onCanceled: {
            root.releaseRaised()
            if (root.isChild) {
                root.childDragging = false
                return
            }
            DesktopLayout.commitItemPosition(root.itemIndex)
        }
    }

    Loader {
        anchors.fill: parent
        active: root.resizable

        sourceComponent: Component {
            Item {
                anchors.fill: parent

                DesktopResizeHandle {
                    ownerItem: root
                    handle: "left"
                    cursorShape: Qt.SizeHorCursor
                    x: 0
                    y: Theme.resizeCorner
                    width: Theme.resizeEdge
                    height: parent.height - Theme.resizeCorner * 2
                }

                DesktopResizeHandle {
                    ownerItem: root
                    handle: "right"
                    cursorShape: Qt.SizeHorCursor
                    x: parent.width - Theme.resizeEdge
                    y: Theme.resizeCorner
                    width: Theme.resizeEdge
                    height: parent.height - Theme.resizeCorner * 2
                }

                DesktopResizeHandle {
                    ownerItem: root
                    handle: "top"
                    cursorShape: Qt.SizeVerCursor
                    x: Theme.resizeCorner
                    y: 0
                    width: parent.width - Theme.resizeCorner * 2
                    height: Theme.resizeEdge
                }

                DesktopResizeHandle {
                    ownerItem: root
                    handle: "bottom"
                    cursorShape: Qt.SizeVerCursor
                    x: Theme.resizeCorner
                    y: parent.height - Theme.resizeEdge
                    width: parent.width - Theme.resizeCorner * 2
                    height: Theme.resizeEdge
                }

                DesktopResizeHandle {
                    ownerItem: root
                    handle: "topLeft"
                    cursorShape: Qt.SizeFDiagCursor
                    x: 0
                    y: 0
                    width: Theme.resizeCorner
                    height: Theme.resizeCorner
                }

                DesktopResizeHandle {
                    ownerItem: root
                    handle: "topRight"
                    cursorShape: Qt.SizeBDiagCursor
                    x: parent.width - Theme.resizeCorner
                    y: 0
                    width: Theme.resizeCorner
                    height: Theme.resizeCorner
                }

                DesktopResizeHandle {
                    ownerItem: root
                    handle: "bottomLeft"
                    cursorShape: Qt.SizeBDiagCursor
                    x: 0
                    y: parent.height - Theme.resizeCorner
                    width: Theme.resizeCorner
                    height: Theme.resizeCorner
                }

                DesktopResizeHandle {
                    ownerItem: root
                    handle: "bottomRight"
                    cursorShape: Qt.SizeFDiagCursor
                    x: parent.width - Theme.resizeCorner
                    y: parent.height - Theme.resizeCorner
                    width: Theme.resizeCorner
                    height: Theme.resizeCorner
                }
            }
        }
    }

    PluginTitleBar {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: Theme.pluginHeader
        title: root.pluginName
        collapsed: root.collapsed
        onCollapseClicked: root.toggleCollapsed()
    }
}
