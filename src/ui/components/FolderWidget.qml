import QtQuick
import TeakDesk

Item {
    id: root

    property string pluginName: ""
    property bool titleBarVisible: false
    property url iconSource: ""
    // 由 DesktopItem 注入的过滤后条目：[{ name, iconSource, path, isDir, modifiedMs, sizeBytes }]，包含文件夹与文件
    property var entries: []
    // 由 DesktopItem 注入的显示方式："grid" 网格卡片（默认）/ "list" 整行列表
    property string displayMode: "grid"
    readonly property bool listMode: displayMode === "list"
    // 本地临时选择状态（不写盘）：选中条目路径与 Shift 范围锚点
    property var selectedPaths: []
    property string selectionAnchorPath: ""
    // 当前悬停条目路径（仅用于保证同一时间只保留一个悬停提示）
    property string hoveredEntryPath: ""

    // 文件条目拖出信号：坐标均为 FolderWidget 本地坐标，由宿主映射到桌面画布并调用 C++
    signal entryDragStarted(string path, string name, string iconSource, real localX, real localY)
    signal entryDragMoved(real localX, real localY)
    signal entryDragEnded(string path, real localX, real localY, bool canceled)
    // 条目双击打开请求：由宿主转交 C++ 校验后再调起系统默认程序
    signal entryOpenRequested(string path)
    // 列表条目右键菜单请求：路径集合为右键时的本地选中集合（由宿主转交 C++ 校验后调用平台菜单）
    signal entryContextMenuRequested(var paths)
    // 列表空白右键：请求打开插件自身绑定路径的系统菜单（由宿主转交 C++）
    signal backgroundContextMenuRequested()
    // 条目悬停信号：坐标均为 FolderWidget 本地坐标（鼠标指针位置），由宿主映射画布后交给 DesktopSurface；
    // 指针在条目内移动时通过 entryHoverMoved 更新位置，使提示持续显示在鼠标下方
    signal entryHoverStarted(string name, real modifiedMs, real sizeBytes, bool isDir,
                             real localX, real localY)
    signal entryHoverMoved(real localX, real localY)
    signal entryHoverEnded()

    // 文件夹双态：紧凑图标态（96×96）复用通用占位卡片且无标题栏；
    // 任一方向拉大超过 96px 后宿主显示标题栏，本组件按 displayMode 切换真实条目网格/列表
    // 网格模式：纵向固定卡片 72×84（非正方形，宽 space6*2+space2、高 space6*2+space3+space2），
    // 36px 系统图标 + 最多两行名称，比原 60×60 卡片显示更多名称信息
    readonly property int cardWidth: Theme.space6 * 2 + Theme.space2
    readonly property int cardHeight: Theme.space6 * 2 + Theme.space3 + Theme.space2
    readonly property int cardIconSize: Theme.space6 + Theme.space1
    // 列表模式：整行条目高 36px、左侧 24px 系统图标 + 单行名称
    readonly property int listRowHeight: Theme.space6 + Theme.space1
    readonly property int listIconSize: Theme.space5

    function wheelDelta(wheel) {
        return wheel.pixelDelta && wheel.pixelDelta.y !== 0
                ? wheel.pixelDelta.y : wheel.angleDelta.y
    }

    // 滚轮滚动入口：由宿主 dragArea.onWheel 或列表滚轮热区转发，正数向上、负数向下；
    // 滚动时取消悬停提示，避免提示锚点与所展示条目错位
    function scrollBy(deltaY) {
        const item = listLoader.item
        if (!item || typeof item.scrollBy !== "function")
            return false
        const result = item.scrollBy(deltaY)
        if (result)
            endEntryHover()
        return result
    }

    // 当前列表中有效条目路径顺序：用于选择范围计算与失效路径剔除
    function entryPaths() {
        const paths = []
        if (!entries)
            return paths
        for (let i = 0; i < entries.length; ++i) {
            const entry = entries[i]
            const path = entry && entry.path ? String(entry.path) : ""
            if (path !== "" && paths.indexOf(path) < 0)
                paths.push(path)
        }
        return paths
    }

    function isSelected(path) {
        if (!path || !selectedPaths)
            return false
        return selectedPaths.indexOf(path) >= 0
    }

    function clearSelection() {
        if (selectedPaths && selectedPaths.length > 0)
            selectedPaths = []
        if (selectionAnchorPath !== "")
            selectionAnchorPath = ""
    }

    // 结束当前条目悬停提示等待/显示；无活动悬停时不重复发信号
    function endEntryHover() {
        if (hoveredEntryPath === "")
            return
        hoveredEntryPath = ""
        entryHoverEnded()
    }

    // 条目刷新只需剔除已不在列表中的路径；缩回紧凑态时清空临时选择
    function pruneSelection() {
        const order = entryPaths()
        const current = selectedPaths ? selectedPaths : []
        const next = []
        for (let i = 0; i < current.length; ++i) {
            const path = String(current[i])
            if (order.indexOf(path) >= 0 && next.indexOf(path) < 0)
                next.push(path)
        }
        if (next.length !== current.length)
            selectedPaths = next
        if (selectionAnchorPath !== "" && order.indexOf(selectionAnchorPath) < 0)
            selectionAnchorPath = ""
    }

    // 左键按下更新选择：单击单选并设锚点；Ctrl 切换并更新锚点；
    // Shift 从锚点到当前项连续选择（替换现有选择，Ctrl+Shift 叠加），Shift 保持锚点不变
    function selectEntry(path, modifiers) {
        if (!path)
            return
        const order = entryPaths()
        const index = order.indexOf(path)
        if (index < 0)
            return
        const ctrl = (modifiers & Qt.ControlModifier) !== 0
        const shift = (modifiers & Qt.ShiftModifier) !== 0
        if (shift) {
            let anchorIndex = selectionAnchorPath !== ""
                    ? order.indexOf(selectionAnchorPath) : -1
            if (anchorIndex < 0) {
                anchorIndex = index
                selectionAnchorPath = path
            }
            const start = Math.min(anchorIndex, index)
            const end = Math.max(anchorIndex, index)
            const range = order.slice(start, end + 1)
            if (ctrl) {
                const next = selectedPaths ? selectedPaths.slice() : []
                for (let i = 0; i < range.length; ++i) {
                    if (next.indexOf(range[i]) < 0)
                        next.push(range[i])
                }
                selectedPaths = next
            } else {
                selectedPaths = range
            }
            return
        }
        if (ctrl) {
            const next = selectedPaths ? selectedPaths.slice() : []
            const position = next.indexOf(path)
            if (position >= 0)
                next.splice(position, 1)
            else
                next.push(path)
            selectedPaths = next
            selectionAnchorPath = path
            return
        }
        selectedPaths = [path]
        selectionAnchorPath = path
    }

    onEntriesChanged: {
        pruneSelection()
        endEntryHover()
    }
    onDisplayModeChanged: endEntryHover()
    onTitleBarVisibleChanged: {
        if (!titleBarVisible) {
            clearSelection()
            endEntryHover()
        }
    }
    Component.onCompleted: pruneSelection()
    Component.onDestruction: endEntryHover()

    PluginPlaceholder {
        anchors.fill: parent
        visible: !root.titleBarVisible
        pluginName: root.pluginName
        titleBarVisible: root.titleBarVisible
        iconSource: root.iconSource
    }

    // 列表态按需创建：紧凑态不实例化条目与滚动图元，避免大量条目常驻内存
    Loader {
        id: listLoader
        anchors.fill: parent
        anchors.margins: Theme.space2
        visible: root.titleBarVisible
        active: root.titleBarVisible

        sourceComponent: Component {
            Item {
                id: content
                clip: true

                function scrollBy(deltaY) {
                    const maxY = Math.max(0, flick.contentHeight - flick.height)
                    if (maxY <= 0)
                        return false
                    const next = Math.max(0, Math.min(maxY, flick.contentY - deltaY))
                    flick.contentY = next
                    return true
                }

                // 列表空白区点击清除选择：位于条目层下方，不拦截条目点击、拖出与滚轮；
                // 左键清除选择，右键请求插件自身绑定路径的系统菜单
                MouseArea {
                    anchors.fill: flick
                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                    onPressed: function(mouse) {
                        root.endEntryHover()
                        if (mouse.button === Qt.LeftButton)
                            root.clearSelection()
                    }
                    onClicked: function(mouse) {
                        if (mouse.button === Qt.RightButton)
                            root.backgroundContextMenuRequested()
                    }
                }

                // interactive 关闭避免截获宿主拖动；点击穿透到 DesktopItem 拖动层，仅滚动条热区响应指针
                Flickable {
                    id: flick
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    anchors.right: scrollBar.left
                    clip: true
                    interactive: false
                    boundsBehavior: Flickable.StopAtBounds
                    contentWidth: width
                    contentHeight: flow.height

                    // 内容增减或组件缩放后夹取 contentY，避免停留在空白区域
                    onContentHeightChanged: contentY = Math.max(0, Math.min(contentY, Math.max(0, contentHeight - height)))
                    onHeightChanged: contentY = Math.max(0, Math.min(contentY, Math.max(0, contentHeight - height)))

                    // Flow 承担两种显示方式：网格模式自动换行图标卡片；列表模式条目占满行宽自然单列排列。
                    // 复用同一条目 delegate，保证选择、多选、双击、悬停提示、右键与文件拖出逻辑完全一致
                    Flow {
                        id: flow
                        width: flick.width
                        spacing: root.listMode ? Theme.space1 : Theme.space2

                        Repeater {
                            model: root.entries

                            // 文件夹列表条目静止无底色/边框；选中显示静态高亮；
                            // 未选中悬停覆盖层以单次约 120 ms opacity 淡入淡出（白名单例外，不动尺寸/布局）
                            Item {
                                id: entryItem
                                width: root.listMode ? flow.width : root.cardWidth
                                height: root.listMode ? root.listRowHeight : root.cardHeight

                                readonly property bool entryIsDir: modelData.isDir === true
                                readonly property string entryPath: modelData.path ? String(modelData.path) : ""
                                readonly property string entryName: modelData.name ? String(modelData.name) : ""
                                readonly property string entryIcon: modelData.iconSource ? String(modelData.iconSource) : ""
                                readonly property real entryModifiedMs: modelData.modifiedMs !== undefined
                                                                        ? Number(modelData.modifiedMs) : -1
                                readonly property real entrySizeBytes: modelData.sizeBytes !== undefined
                                                                      ? Number(modelData.sizeBytes) : -1
                                readonly property bool entrySelected: entryPath !== ""
                                        && root.selectedPaths
                                        && root.selectedPaths.indexOf(entryPath) >= 0
                                readonly property bool entryHovered: root.hoveredEntryPath === entryItem.entryPath
                                        && entryMouse.containsMouse && !entryMouse.dragging

                                Rectangle {
                                    anchors.fill: parent
                                    radius: Theme.radiusSm
                                    color: entryItem.entrySelected ? Theme.bgSurfaceActive : "transparent"
                                    border.width: entryItem.entrySelected ? 1 : 0
                                    border.color: Theme.borderSelected
                                }

                                Rectangle {
                                    anchors.fill: parent
                                    radius: Theme.radiusSm
                                    visible: !entryItem.entrySelected
                                    color: Theme.bgSurfaceHover
                                    border.width: 1
                                    border.color: Theme.borderSubtle
                                    opacity: entryItem.entryHovered ? 1 : 0
                                    Behavior on opacity {
                                        NumberAnimation {
                                            duration: Theme.folderEntryHoverDuration
                                            easing.type: Easing.OutCubic
                                        }
                                    }
                                }

                                // 网格模式：顶部居中 36px 系统图标 + 下方最多两行名称
                                Image {
                                    id: fileIcon
                                    visible: !root.listMode
                                    anchors.top: parent.top
                                    anchors.topMargin: Theme.space1
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    width: root.cardIconSize
                                    height: root.cardIconSize
                                    source: entryItem.entryIcon
                                    sourceSize.width: root.cardIconSize * 2
                                    sourceSize.height: root.cardIconSize * 2
                                    fillMode: Image.PreserveAspectFit
                                    smooth: true
                                }

                                Text {
                                    id: gridLabel
                                    visible: !root.listMode
                                    anchors.top: fileIcon.bottom
                                    anchors.topMargin: Theme.space1
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.leftMargin: Theme.space1
                                    anchors.rightMargin: Theme.space1
                                    horizontalAlignment: Text.AlignHCenter
                                    text: entryItem.entryName
                                    color: Theme.textPrimary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontCaption
                                    wrapMode: Text.Wrap
                                    maximumLineCount: 2
                                    elide: Text.ElideRight
                                }

                                // 列表模式：左侧 24px 图标 + 右侧单行名称，整行铺满可用宽度
                                Image {
                                    id: listIcon
                                    visible: root.listMode
                                    anchors.left: parent.left
                                    anchors.leftMargin: Theme.space2
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: root.listIconSize
                                    height: root.listIconSize
                                    source: entryItem.entryIcon
                                    sourceSize.width: root.listIconSize * 2
                                    sourceSize.height: root.listIconSize * 2
                                    fillMode: Image.PreserveAspectFit
                                    smooth: true
                                }

                                Text {
                                    visible: root.listMode
                                    anchors.left: listIcon.right
                                    anchors.leftMargin: Theme.space2
                                    anchors.right: parent.right
                                    anchors.rightMargin: Theme.space2
                                    anchors.verticalCenter: parent.verticalCenter
                                    horizontalAlignment: Text.AlignLeft
                                    text: entryItem.entryName
                                    color: Theme.textPrimary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontBody
                                    elide: Text.ElideRight
                                }

                                // 文件与子文件夹条目均可选中、悬停、双击打开与右键菜单；仅文件条目支持拖出：
                                // 左键移动超过 Theme.space2 启动拖拽，松手在文件夹外发 entryDragEnded（canceled=false）；
                                // 右键未选中条目先改为单选并更新锚点、已选中保持选中集合，右键释放发条目菜单请求
                                MouseArea {
                                    id: entryMouse
                                    anchors.fill: parent
                                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                                    hoverEnabled: true

                                    property bool dragging: false
                                    property bool leftPressed: false
                                    property real pressX: 0
                                    property real pressY: 0

                                    onEntered: {
                                        if (entryItem.entryPath === "" || dragging)
                                            return
                                        root.hoveredEntryPath = entryItem.entryPath
                                        // 传入进入时的鼠标指针坐标，宿主将提示显示在鼠标下方并随指针移动更新
                                        const pointer = entryMouse.mapToItem(root, entryMouse.mouseX,
                                                                             entryMouse.mouseY)
                                        root.entryHoverStarted(entryItem.entryName,
                                                               entryItem.entryModifiedMs,
                                                               entryItem.entrySizeBytes,
                                                               entryItem.entryIsDir,
                                                               pointer.x, pointer.y)
                                    }

                                    onExited: {
                                        if (root.hoveredEntryPath === entryItem.entryPath)
                                            root.endEntryHover()
                                    }

                                    onPressed: function(mouse) {
                                        root.endEntryHover()
                                        if (mouse.button === Qt.RightButton) {
                                            leftPressed = false
                                            dragging = false
                                            if (entryItem.entryPath !== ""
                                                    && !root.isSelected(entryItem.entryPath))
                                                root.selectEntry(entryItem.entryPath, 0)
                                            return
                                        }
                                        if (mouse.button !== Qt.LeftButton)
                                            return
                                        leftPressed = true
                                        pressX = mouse.x
                                        pressY = mouse.y
                                        dragging = false
                                        if (entryItem.entryPath !== "")
                                            root.selectEntry(entryItem.entryPath, mouse.modifiers)
                                    }

                                    onDoubleClicked: function(mouse) {
                                        if (mouse.button === Qt.LeftButton && !dragging
                                                && entryItem.entryPath !== "")
                                            root.entryOpenRequested(entryItem.entryPath)
                                    }

                                    onPositionChanged: function(mouse) {
                                        // 悬停移动时仅更新提示位置，不重置 500 ms 停留计时
                                        if (!dragging && !pressed
                                                && root.hoveredEntryPath === entryItem.entryPath) {
                                            const hoverPoint = mapToItem(root, mouse.x, mouse.y)
                                            root.entryHoverMoved(hoverPoint.x, hoverPoint.y)
                                        }
                                        if (!leftPressed || entryItem.entryIsDir
                                                || entryItem.entryPath === "")
                                            return
                                        if (!dragging) {
                                            const dx = mouse.x - pressX
                                            const dy = mouse.y - pressY
                                            if (dx * dx + dy * dy <= Theme.space2 * Theme.space2)
                                                return
                                            dragging = true
                                            root.endEntryHover()
                                            const start = mapToItem(root, pressX, pressY)
                                            root.entryDragStarted(entryItem.entryPath, entryItem.entryName,
                                                                  entryItem.entryIcon, start.x, start.y)
                                        }
                                        const point = mapToItem(root, mouse.x, mouse.y)
                                        root.entryDragMoved(point.x, point.y)
                                    }

                                    onReleased: function(mouse) {
                                        if (mouse.button === Qt.RightButton) {
                                            if (entryItem.entryPath !== ""
                                                    && entryMouse.containsMouse
                                                    && root.isSelected(entryItem.entryPath)) {
                                                const paths = root.selectedPaths
                                                        ? root.selectedPaths.slice() : []
                                                if (paths.length > 0)
                                                    root.entryContextMenuRequested(paths)
                                            }
                                            return
                                        }
                                        if (mouse.button !== Qt.LeftButton)
                                            return
                                        leftPressed = false
                                        if (!dragging)
                                            return
                                        dragging = false
                                        const point = mapToItem(root, mouse.x, mouse.y)
                                        const inside = point.x >= 0 && point.y >= 0
                                                && point.x <= root.width && point.y <= root.height
                                        root.entryDragEnded(entryItem.entryPath, point.x, point.y,
                                                            inside)
                                    }

                                    onCanceled: {
                                        leftPressed = false
                                        if (!dragging)
                                            return
                                        dragging = false
                                        root.entryDragEnded(entryItem.entryPath, 0, 0, true)
                                    }

                                    onWheel: function(wheel) {
                                        if (root.scrollBy(root.wheelDelta(wheel)))
                                            wheel.accepted = true
                                    }
                                }
                            }
                        }
                    }
                }

                Text {
                    anchors.centerIn: parent
                    width: Math.max(0, parent.width - Theme.space2 * 2)
                    visible: !root.entries || root.entries.length === 0
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: qsTr("No matching items")
                    color: Theme.textDisabled
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontCaption
                }

                // 滚轮热区：仅接收滚轮（NoButton 不抢按下/拖动），覆盖列表让滚轮在条目上方也可滚动
                MouseArea {
                    anchors.fill: parent
                    acceptedButtons: Qt.NoButton
                    onWheel: function(wheel) {
                        if (root.scrollBy(root.wheelDelta(wheel)))
                            wheel.accepted = true
                    }
                }

                ScrollBar {
                    id: scrollBar
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: Theme.space2
                    flickable: flick
                }
            }
        }
    }
}
