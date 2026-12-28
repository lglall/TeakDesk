import QtQuick

Rectangle {
    id: root

    property int itemIndex
    property int containerRow: -1
    property int childIndex: -1
    // 同时用作顶层组件与容器子项：containerRow >= 0 表示子项，坐标相对容器内容区；
    // 顶层项坐标相对桌面画布，拖拽/缩放过程中只在本地预览，松手后由 C++ 计算最终布局并写盘
    readonly property bool isChild: containerRow >= 0
    property string pluginId: ""
    property string pluginName
    property real itemX
    property real itemY
    property real itemWidth
    property real itemHeight
    property bool resizable
    property bool collapsed: false
    property bool titleBarVisible: true
    property bool backgroundVisible: true
    property url iconSource: ""
    property url widgetSource
    property var folderEntries: []
    // 文件夹列表显示方式（"grid" 网格 / "list" 列表），由模型角色注入并绑定到内置 FolderWidget.displayMode
    property string folderDisplay: "grid"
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

    // 提升当前交互项所在层级：顶层项提升自身，容器子项提升整个容器；右键菜单不改变层级
    readonly property bool active: dragArea.activeDrag || resizing
    readonly property Item raisedItem: root.raiseTarget ? root.raiseTarget : root

    x: root.childDragging ? root.liveX : root.itemX
    y: root.childDragging ? root.liveY : root.itemY
    width: itemWidth
    height: itemHeight
    radius: Theme.radiusMd
    // 有背景卡片用 bgSurfaceActive + borderSubtle；文件插件保持透明无底色，文件夹插件使用半透明底色 bgFolderSurface；
    // 文件夹列表态（显示标题栏）使用与容器一致的 borderStrong 外边框；交互中统一显示 borderSelected 中性描边
    readonly property bool folderSurface: root.pluginId === "folder"
    readonly property bool framed: root.backgroundVisible || root.titleBarVisible
    color: root.backgroundVisible ? Theme.bgSurfaceActive
         : root.folderSurface ? Theme.bgFolderSurface
         : "transparent"
    border.width: (root.framed || root.active) ? 1 : 0
    border.color: root.active ? Theme.borderSelected
                 : root.backgroundVisible ? Theme.borderSubtle
                 : Theme.borderStrong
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
        if (!root.titleBarVisible)
            return
        if (root.isChild)
            DesktopLayout.setChildCollapsed(root.containerRow, root.childIndex, !root.collapsed)
        else
            DesktopLayout.setCollapsed(root.itemIndex, !root.collapsed)
    }

    // 标题栏菜单“设置”：文件夹打开文件夹设置对话框，时钟打开时钟设置对话框，其它插件占位
    function openPluginSettings() {
        if (root.pluginId === "clock") {
            WindowManager.openClockSettings()
            return
        }
        if (root.pluginId !== "folder")
            return
        if (root.isChild)
            WindowManager.openFolderSettings(root.containerRow, root.childIndex)
        else
            WindowManager.openFolderSettings(root.itemIndex, -1)
    }

    // 标题栏菜单“删除”：顶层项直接移除；容器子项移除后由 C++ 归一化容器
    function deletePlugin() {
        if (root.isChild)
            DesktopLayout.removeChild(root.containerRow, root.childIndex)
        else
            DesktopLayout.removeItem(root.itemIndex)
    }

    function releaseRaised() {
        if (root.surface)
            root.surface.releaseItem(root.raisedItem)
    }

    // 文件夹列表文件条目拖出：FolderWidget 只发出本地坐标信号，宿主负责映射画布坐标、
    // 维护静态拖拽预览，并在松手时调用 C++ 移动文件与创建桌面插件
    function beginFolderEntryDrag(name, iconSource, localX, localY) {
        if (!root.surface || !widgetLoader.item)
            return
        const point = widgetLoader.item.mapToItem(root.surface, localX, localY)
        root.surface.showEntryGhost(iconSource, name, point.x, point.y)
    }

    function updateFolderEntryDrag(localX, localY) {
        if (!root.surface || !widgetLoader.item)
            return
        const point = widgetLoader.item.mapToItem(root.surface, localX, localY)
        root.surface.moveEntryGhost(point.x, point.y)
    }

    function endFolderEntryDrag(path, localX, localY, canceled) {
        if (!root.surface)
            return
        const point = widgetLoader.item
                      ? widgetLoader.item.mapToItem(root.surface, localX, localY)
                      : Qt.point(0, 0)
        root.surface.hideEntryGhost()
        if (canceled)
            return
        const row = root.isChild ? root.containerRow : root.itemIndex
        const childIndex = root.isChild ? root.childIndex : -1
        DesktopLayout.dropFolderEntry(row, childIndex, path, point.x, point.y,
                                      root.surface.width, root.surface.height)
    }

    // 文件夹列表条目悬停：FolderWidget 只发本地指针坐标信号，宿主映射到画布并交给 DesktopSurface 延迟提示
    function beginFolderEntryHover(name, modifiedMs, sizeBytes, isDir, localX, localY) {
        if (!root.surface || !widgetLoader.item)
            return
        const point = widgetLoader.item.mapToItem(root.surface, localX, localY)
        root.surface.showEntryHover(name, modifiedMs, sizeBytes, isDir, point.x, point.y)
    }

    // 条目内指针移动：同步更新悬停提示位置（不重置停留计时）
    function updateFolderEntryHover(localX, localY) {
        if (!root.surface || !widgetLoader.item)
            return
        const point = widgetLoader.item.mapToItem(root.surface, localX, localY)
        root.surface.moveEntryHover(point.x, point.y)
    }

    function endFolderEntryHover() {
        if (root.surface)
            root.surface.hideEntryHover()
    }

    // 文件夹列表条目双击：由 C++ 重新校验目标与条目后决定是否调起系统默认程序
    function openFolderEntry(path) {
        const row = root.isChild ? root.containerRow : root.itemIndex
        const childIndex = root.isChild ? root.childIndex : -1
        DesktopLayout.openFolderEntry(row, childIndex, path)
    }

    // 插件卡片右键：由 C++ 校验绑定路径存在且类型匹配后调用平台系统菜单（仅文件/文件夹插件生效）
    function requestPluginContextMenu() {
        const row = root.isChild ? root.containerRow : root.itemIndex
        const childIndex = root.isChild ? root.childIndex : -1
        DesktopLayout.showPluginContextMenu(row, childIndex)
    }

    // 文件夹列表条目右键：路径集合由 FolderWidget 本地选择得出，C++ 再次校验后调用平台系统菜单
    function requestFolderEntryContextMenu(paths) {
        const row = root.isChild ? root.containerRow : root.itemIndex
        const childIndex = root.isChild ? root.childIndex : -1
        if (!paths || paths.length === 0)
            return
        DesktopLayout.showFolderEntriesContextMenu(row, childIndex, paths)
    }

    onActiveChanged: updateRaised()
    Component.onDestruction: {
        releaseRaised()
        if (root.surface) {
            root.surface.hideEntryGhost()
            root.surface.hideEntryHover()
        }
    }

    function beginResize(handle, point) {
        // 仅显示标题栏且已折叠时禁止缩放；不显示标题栏的插件（文件/紧凑文件夹）可直接缩放
        if (!root.resizable || !root.surface
            || (root.titleBarVisible && root.collapsed))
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

    // 插件内容区实际可见性：覆盖窗口隐藏/最小化、顶层折叠与容器折叠；供时钟等持续更新插件判断是否订阅时间源
    readonly property bool hostContentVisible: root.visible && widgetLoader.visible
        && Window.window !== null && Window.window.visible
        && Window.window.visibility !== Window.Minimized
        && Window.window.visibility !== Window.Hidden

    // 插件本体：由插件动态库提供，宿主只注入尺寸、名称、标题栏可见性与系统图标绑定；
    // 置于拖动层之上，使插件内部交互热区（如文件夹滚动条）可接收指针，空白处仍穿透到拖动层
    Loader {
        id: widgetLoader
        z: 1
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: root.titleBarVisible ? Theme.pluginHeader : 0
        anchors.bottom: parent.bottom
        visible: !root.titleBarVisible || !root.collapsed
        source: root.widgetSource
        onLoaded: {
            item.width = Qt.binding(function() { return widgetLoader.width })
            item.height = Qt.binding(function() { return widgetLoader.height })
            item.pluginName = Qt.binding(function() { return root.pluginName })
            item.titleBarVisible = Qt.binding(function() { return root.titleBarVisible })
            item.iconSource = Qt.binding(function() { return root.iconSource })
            // 仅声明 entries/displayMode 的插件（文件夹列表）注入过滤后的真实条目与显示方式
            if (item.entries !== undefined)
                item.entries = Qt.binding(function() { return root.folderEntries })
            if (item.displayMode !== undefined)
                item.displayMode = Qt.binding(function() { return root.folderDisplay })
            // 持续更新类插件（时钟）通过 hostVisible 感知内容区是否实际可见，以决定订阅/退订共享时间源
            if (item.hostVisible !== undefined)
                item.hostVisible = Qt.binding(function() { return root.hostContentVisible })
            // 时钟插件全局样式与所选时区，由宿主注入以保持插件不直接访问宿主单例
            if (item.clockStyle !== undefined)
                item.clockStyle = Qt.binding(function() { return AppSettings.clockStyle })
            if (item.clockTimeZones !== undefined)
                item.clockTimeZones = Qt.binding(function() { return AppSettings.clockTimeZones })
            if (item.clockTimeZoneNames !== undefined)
                item.clockTimeZoneNames = Qt.binding(function() { return AppSettings.clockTimeZoneNames })
            // 内置文件夹条目拖出信号：仅 FolderWidget 声明，其它插件无该信号时跳过
            if (item.entryDragStarted !== undefined) {
                item.entryDragStarted.connect(function(path, name, iconSource, localX, localY) {
                    root.beginFolderEntryDrag(name, iconSource, localX, localY)
                })
                item.entryDragMoved.connect(function(localX, localY) {
                    root.updateFolderEntryDrag(localX, localY)
                })
                item.entryDragEnded.connect(function(path, localX, localY, canceled) {
                    root.endFolderEntryDrag(path, localX, localY, canceled)
                })
            }
            // 内置文件夹条目双击打开信号：仅 FolderWidget 声明，其它插件无该信号时跳过
            if (item.entryOpenRequested !== undefined) {
                item.entryOpenRequested.connect(function(path) {
                    root.openFolderEntry(path)
                })
            }
            // 内置文件夹条目右键与列表空白右键信号：仅 FolderWidget 声明
            if (item.entryContextMenuRequested !== undefined) {
                item.entryContextMenuRequested.connect(function(paths) {
                    root.requestFolderEntryContextMenu(paths)
                })
            }
            if (item.backgroundContextMenuRequested !== undefined) {
                item.backgroundContextMenuRequested.connect(function() {
                    root.requestPluginContextMenu()
                })
            }
            // 内置文件夹条目悬停提示信号：仅 FolderWidget 声明
            if (item.entryHoverStarted !== undefined) {
                item.entryHoverStarted.connect(function(name, modifiedMs, sizeBytes, isDir,
                                                        localX, localY) {
                    root.beginFolderEntryHover(name, modifiedMs, sizeBytes, isDir, localX, localY)
                })
                if (item.entryHoverMoved !== undefined) {
                    item.entryHoverMoved.connect(function(localX, localY) {
                        root.updateFolderEntryHover(localX, localY)
                    })
                }
                item.entryHoverEnded.connect(function() {
                    root.endFolderEntryHover()
                })
            }
        }
    }

    // 有标题栏插件仅标题栏可拖动，主体空白区消费左右键避免穿透到桌面空白区触发切页，
    // 右键打开插件绑定路径的系统菜单；无标题栏插件由 dragArea 覆盖整卡，无需拦截层
    MouseArea {
        id: bodyBlocker
        z: 0
        anchors.fill: parent
        enabled: root.titleBarVisible
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onClicked: function(mouse) {
            if (mouse.button === Qt.RightButton)
                root.requestPluginContextMenu()
        }
    }

    // 通用拖动热区：有标题栏的插件仅标题栏空白区可拖动，无标题栏的文件/紧凑文件夹保持整卡拖动；
    // 子项拖动时暂用父容器坐标实时预览，顶层拖动每帧向 C++ 请求磁吸位置；
    // 右键仅触发插件系统菜单，不进入拖动状态（activeDrag 仅左键按下后为真）
    // 不设置手形光标：插件可点击但不一定用于拖拽，悬停保持系统默认箭头
    MouseArea {
        id: dragArea
        x: 0
        y: 0
        width: parent.width
        height: root.titleBarVisible ? Theme.pluginHeader : parent.height
        acceptedButtons: Qt.LeftButton | Qt.RightButton

        property bool activeDrag: false
        property real pressOffsetX: 0
        property real pressOffsetY: 0

        onPressed: function(mouse) {
            if (mouse.button !== Qt.LeftButton) {
                dragArea.activeDrag = false
                return
            }
            if (!root.surface) {
                dragArea.activeDrag = false
                return
            }
            dragArea.activeDrag = true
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
            if (!dragArea.activeDrag || !root.surface)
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

        onReleased: function(mouse) {
            if (mouse.button !== Qt.LeftButton || !dragArea.activeDrag)
                return
            dragArea.activeDrag = false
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
            if (!dragArea.activeDrag)
                return
            dragArea.activeDrag = false
            root.releaseRaised()
            if (root.isChild) {
                root.childDragging = false
                return
            }
            DesktopLayout.commitItemPosition(root.itemIndex)
        }

        // 右键仅在按下与释放均位于本热区时触发插件系统菜单，不写盘、不触发拖动
        onClicked: function(mouse) {
            if (mouse.button === Qt.RightButton)
                root.requestPluginContextMenu()
        }

        // 滚轮转发给插件（文件夹列表滚动）：插件自行消费时不会到达此层，两条路径均只滚动一次
        onWheel: function(wheel) {
            const item = widgetLoader.item
            if (!item || typeof item.scrollBy !== "function")
                return
            const delta = wheel.pixelDelta && wheel.pixelDelta.y !== 0
                          ? wheel.pixelDelta.y : wheel.angleDelta.y
            if (item.scrollBy(delta))
                wheel.accepted = true
        }
    }

    // 缩放手柄按需创建：不可缩放或显示标题栏的折叠态下不实例化，减少常驻图元
    Loader {
        z: 2
        anchors.fill: parent
        active: root.resizable && (!root.titleBarVisible || !root.collapsed)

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

    // 标题栏按插件能力延迟加载：文件与紧凑态文件夹不创建任何标题栏图元
    Loader {
        id: titleBarLoader
        z: 3
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: Theme.pluginHeader
        active: root.titleBarVisible
        sourceComponent: Component {
            PluginTitleBar {
                width: root.width
                height: Theme.pluginHeader
                title: root.pluginName
                collapsed: root.collapsed
                onSettingsClicked: root.openPluginSettings()
                onCollapseClicked: root.toggleCollapsed()
                onDeleteClicked: root.deletePlugin()
            }
        }
    }
}
