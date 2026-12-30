import QtQuick

Rectangle {
    id: root

    // 透明全窗面板：不绘制卡片底色/圆角/描边，让宿主 GlassSurface 背景与特效透出
    color: "transparent"
    radius: 0
    border.width: 0
    clip: true

    // 切页/回弹平移状态：pageOffset 仅通过 Transform 平移画布视觉位置，不改变布局几何；
    // pageMotionPhase：0 空闲 / 1 滑出 / 2 滑入 / 3 回弹
    property bool pageAnimating: false
    property int pageSlideStep: 1
    property int pageMotionPhase: 0
    property real pageOffset: 0
    // 主窗口实际可见性：窗口隐藏/最小化或自身不可见时为 false，用于立即收起文件夹条目悬停提示
    readonly property bool hostVisible: visible && Window.window !== null && Window.window.visible
                                        && Window.window.visibility !== Window.Minimized
                                        && Window.window.visibility !== Window.Hidden

    onHostVisibleChanged: {
        if (!hostVisible && canvas)
            canvas.hideEntryHover()
    }

    // 外部拖入：把窗口层落点换算到画布坐标系后交给 C++ 判定文件/文件夹并创建对应插件
    function handleExternalDrop(urls, sourceItem, dropX, dropY) {
        const point = canvas.mapFromItem(sourceItem, dropX, dropY)
        DesktopLayout.dropUrls(urls, point.x, point.y, canvas.width, canvas.height)
    }

    // 启动单次平移动画：from 显式取当前偏移，滑出/滑入/回弹共用同一个 NumberAnimation
    function startPageMotion(targetOffset) {
        pageMotionAnimation.from = root.pageOffset
        pageMotionAnimation.to = targetOffset
        pageMotionAnimation.start()
    }

    // 松手且超过阈值：当前页从当前位置继续滑出，中点切页后新页从反方向滑入；
    // 若已拖到目标屏外则跳过滑出阶段，直接切页滑入
    function completeSwipe(step) {
        if (root.pageAnimating || DesktopLayout.pageCount <= 1)
            return
        canvas.hideEntryHover()
        canvas.raisedItem = null
        if (root.width <= 0) {
            DesktopLayout.setCurrentPage(DesktopLayout.currentPage + step)
            root.pageOffset = 0
            return
        }
        root.pageSlideStep = step > 0 ? 1 : -1
        root.pageAnimating = true
        const offscreen = -root.pageSlideStep * root.width
        if (Math.abs(root.pageOffset - offscreen) < 0.5) {
            enterSwipedPage()
            return
        }
        root.pageMotionPhase = 1
        startPageMotion(offscreen)
    }

    // 松手未超过阈值或拖动被取消：从当前偏移回弹到当前页原位
    function reboundPage() {
        if (root.pageAnimating)
            return
        if (root.width <= 0 || Math.abs(root.pageOffset) < 0.5) {
            root.pageOffset = 0
            return
        }
        root.pageAnimating = true
        root.pageMotionPhase = 3
        startPageMotion(0)
    }

    // 滑出结束或已拖出整屏：切到目标页，并把新页放到反方向屏外后滑入
    function enterSwipedPage() {
        DesktopLayout.setCurrentPage(DesktopLayout.currentPage + root.pageSlideStep)
        root.pageOffset = root.pageSlideStep * root.width
        root.pageMotionPhase = 2
        startPageMotion(0)
    }

    // 动画阶段流转：滑出结束进入切页滑入，滑入/回弹结束复位视觉与交互状态
    function handlePageMotionFinished() {
        if (root.pageMotionPhase === 1) {
            enterSwipedPage()
            return
        }
        root.pageOffset = 0
        root.pageAnimating = false
        root.pageMotionPhase = 0
    }

    // 单个平移动画按阶段复用：仅由空白区拖动松手触发，无 Timer/循环、初始加载不播放
    NumberAnimation {
        id: pageMotionAnimation
        target: root
        property: "pageOffset"
        duration: Theme.pageSlideHalfDuration
        easing.type: Easing.OutCubic
        onFinished: root.handlePageMotionFinished()
    }

    // 空白区交互：左键双击空白区将主窗口隐藏到托盘；多页且文件夹设置对话框未打开时，
    // 按住左键水平拖动切页；右键空白区打开宿主 C++ 菜单（刷新/新建/设置）；
    // 放在画布之下，插件/容器受限的自带 MouseArea 优先消费事件（点击插件不隐藏/不切页/不弹桌面菜单）；
    // 拖动跟手平移、松手按阈值切页或回弹
    MouseArea {
        id: pageSwipeArea
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        enabled: !root.pageAnimating
        readonly property bool swipeEnabled: DesktopLayout.pageCount > 1
                                             && WindowManager.folderSettingsRow < 0

        property real pressX: 0
        property real pressY: 0
        property bool horizontalDrag: false
        property bool leftPressed: false

        onPressed: function(mouse) {
            if (mouse.button !== Qt.LeftButton)
                return
            leftPressed = true
            pressX = mouse.x
            pressY = mouse.y
            horizontalDrag = false
            canvas.raisedItem = null
            canvas.hideEntryHover()
        }

        onPositionChanged: function(mouse) {
            if (!leftPressed || !pressed || root.pageAnimating || !pageSwipeArea.swipeEnabled)
                return
            const dx = mouse.x - pressX
            const dy = mouse.y - pressY
            if (!horizontalDrag) {
                // 超过 8px 且水平位移占优才锁定，避免垂直拖动或轻微抖动带动页面
                if (Math.abs(dx) <= Theme.space2 || Math.abs(dx) <= Math.abs(dy))
                    return
                horizontalDrag = true
            }
            // 拖动跟手平移：限制在单窗口宽度内，拖出整屏后多余位移不再累积
            root.pageOffset = Math.max(-root.width, Math.min(root.width, dx))
        }

        onReleased: function(mouse) {
            if (mouse.button !== Qt.LeftButton || !leftPressed)
                return
            leftPressed = false
            if (!pageSwipeArea.swipeEnabled) {
                horizontalDrag = false
                return
            }
            const dx = mouse.x - pressX
            const dy = mouse.y - pressY
            const isHorizontal = horizontalDrag
                    || (Math.abs(dx) > Theme.space2 && Math.abs(dx) > Math.abs(dy))
            horizontalDrag = false
            if (isHorizontal && Math.abs(dx) > Theme.pageSwipeThreshold
                    && Math.abs(dx) > Math.abs(dy)) {
                // 步进方向交给 C++ 按页数取模：末页再向左滑回到首页，首页再向右滑回到末页
                root.completeSwipe(dx < 0 ? 1 : -1)
            } else {
                root.reboundPage()
            }
        }

        onCanceled: {
            leftPressed = false
            horizontalDrag = false
            if (pageSwipeArea.swipeEnabled)
                root.reboundPage()
        }

        // 双击主窗口空白区域隐藏到托盘（露出原桌面）；插件/容器/列表自身消费事件，不会到达此层
        onDoubleClicked: function(mouse) {
            if (mouse.button === Qt.LeftButton)
                WindowManager.hideMain()
        }

        // 右键主窗口空白区：把画布坐标与视口尺寸交给宿主 C++ 弹出菜单
        onClicked: function(mouse) {
            if (mouse.button !== Qt.RightButton)
                return
            const point = canvas.mapFromItem(pageSwipeArea, mouse.x, mouse.y)
            DesktopLayout.showDesktopContextMenu(point.x, point.y, canvas.width, canvas.height)
        }
    }

    Item {
        id: canvas
        anchors.fill: parent
        anchors.margins: Theme.space2
        enabled: !root.pageAnimating
        transform: Translate { x: root.pageOffset }

        // 画布坐标系与 C++ DesktopLayout 的组件坐标一致；raisedItem 记录当前拖动/缩放项用于置顶
        property Item raisedItem: null
        // 文件夹条目拖出预览：静态图元跟随光标，无动画；坐标与画布一致
        property bool entryDragActive: false
        property url entryDragIcon: ""
        property string entryDragName: ""
        property real entryDragX: 0
        property real entryDragY: 0
        // 文件夹条目悬停提示：延迟后显示，静态非交互；指针位置均为画布坐标，提示显示在鼠标下方
        property bool entryTooltipVisible: false
        property string entryTooltipName: ""
        property real entryTooltipModifiedMs: -1
        property real entryTooltipSizeBytes: -1
        property bool entryTooltipIsDir: false
        property real entryTooltipPointerX: 0
        property real entryTooltipPointerY: 0
        property string entryTooltipPendingName: ""
        property real entryTooltipPendingModifiedMs: -1
        property real entryTooltipPendingSizeBytes: -1
        property bool entryTooltipPendingIsDir: false
        property real entryTooltipPendingPointerX: 0
        property real entryTooltipPendingPointerY: 0

        function raiseItem(item) {
            if (item)
                raisedItem = item
        }

        function releaseItem(item) {
            if (item && raisedItem === item)
                raisedItem = null
        }

        function showEntryGhost(iconSource, name, x, y) {
            hideEntryHover()
            entryDragIcon = iconSource || ""
            entryDragName = name || ""
            entryDragX = x
            entryDragY = y
            entryDragActive = true
        }

        function moveEntryGhost(x, y) {
            if (!entryDragActive)
                return
            entryDragX = x
            entryDragY = y
        }

        function hideEntryGhost() {
            entryDragActive = false
            entryDragIcon = ""
            entryDragName = ""
        }

        // 开始悬停等待：先取消旧提示/计时，只保存待显示数据并重启单个单次 Timer
        function showEntryHover(name, modifiedMs, sizeBytes, isDir, x, y) {
            entryTooltipTimer.stop()
            entryTooltipVisible = false
            entryTooltipName = ""
            entryTooltipPendingName = name ? String(name) : ""
            entryTooltipPendingModifiedMs = Number(modifiedMs)
            entryTooltipPendingSizeBytes = Number(sizeBytes)
            entryTooltipPendingIsDir = isDir === true
            entryTooltipPendingPointerX = x
            entryTooltipPendingPointerY = y
            if (entryTooltipPendingName !== "")
                entryTooltipTimer.restart()
        }

        // 指针在条目内移动：仅更新提示位置（不重置停留计时），提示已显示时跟随指针
        function moveEntryHover(x, y) {
            const pointerX = Number(x)
            const pointerY = Number(y)
            if (!isFinite(pointerX) || !isFinite(pointerY))
                return
            if (entryTooltipPendingName === "" && !entryTooltipVisible)
                return
            entryTooltipPendingPointerX = pointerX
            entryTooltipPendingPointerY = pointerY
            if (entryTooltipVisible) {
                entryTooltipPointerX = pointerX
                entryTooltipPointerY = pointerY
            }
        }

        // 延迟到时显示提示；窗口不可见/最小化时直接清理，避免后台残留计时
        function showPendingEntryTooltip() {
            if (entryTooltipPendingName === "")
                return
            if (!root.hostVisible) {
                hideEntryHover()
                return
            }
            entryTooltipName = entryTooltipPendingName
            entryTooltipModifiedMs = entryTooltipPendingModifiedMs
            entryTooltipSizeBytes = entryTooltipPendingSizeBytes
            entryTooltipIsDir = entryTooltipPendingIsDir
            entryTooltipPointerX = entryTooltipPendingPointerX
            entryTooltipPointerY = entryTooltipPendingPointerY
            entryTooltipVisible = true
        }

        // 结束悬停提示并停止单次计时器（离开/拖拽/滚动/折叠/切页/隐藏/销毁共用）
        function hideEntryHover() {
            entryTooltipTimer.stop()
            entryTooltipVisible = false
            entryTooltipName = ""
            entryTooltipModifiedMs = -1
            entryTooltipSizeBytes = -1
            entryTooltipIsDir = false
            entryTooltipPointerX = 0
            entryTooltipPointerY = 0
            entryTooltipPendingName = ""
            entryTooltipPendingModifiedMs = -1
            entryTooltipPendingSizeBytes = -1
            entryTooltipPendingIsDir = false
            entryTooltipPendingPointerX = 0
            entryTooltipPendingPointerY = 0
        }

        function formatEntryModified(ms) {
            const value = Number(ms)
            if (!isFinite(value) || value < 0)
                return "—"
            return Qt.formatDateTime(new Date(value), "yyyy-MM-dd HH:mm")
        }

        function formatEntrySize(bytes, isDir) {
            const value = Number(bytes)
            if (isDir || !isFinite(value) || value < 0)
                return "—"
            if (value < 1024)
                return Math.round(value) + " B"
            const units = ["KB", "MB", "GB", "TB"]
            let scaled = value
            let unitIndex = -1
            while (scaled >= 1024 && unitIndex < units.length - 1) {
                scaled /= 1024
                ++unitIndex
            }
            return (scaled >= 100 ? scaled.toFixed(0) : scaled.toFixed(1)) + " " + units[unitIndex]
        }

        // 单个单次悬停延时 Timer：仅在等待提示期间运行，离开/隐藏立即 stop，不是轮询
        Timer {
            id: entryTooltipTimer
            interval: Theme.folderTooltipDelay
            repeat: false
            onTriggered: canvas.showPendingEntryTooltip()
        }

        // 空页引导文案属于当前页内容，随画布一起滑出/滑入
        Text {
            anchors.centerIn: parent
            width: parent.width - Theme.space5 * 2
            visible: itemRepeater.count === 0
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: qsTr("Open Plugin Market from the tray to add icons and widgets.")
            color: Theme.textDisabled
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
        }

        Repeater {
            id: itemRepeater
            model: DesktopLayout

            delegate: Loader {
                id: itemLoader

                // 独立 delegate 使用普通属性缓存模型角色，避免 required property 阻断 model/index 上下文
                property int rowIndex: index
                property string itemPluginId: model.pluginId
                property string itemPluginName: model.pluginName
                property real itemPosX: model.posX
                property real itemPosY: model.posY
                property real itemW: model.itemWidth
                property real itemH: model.itemHeight
                property bool itemResizable: model.resizable
                property bool itemCollapsed: model.collapsed
                property bool itemTitleBarVisible: model.titleBarVisible
                property bool itemBackgroundVisible: model.backgroundVisible
                property url itemIconSource: model.iconSource
                property url itemWidgetSource: model.widgetSource
                property var itemChildItems: model.children
                property var itemFolderEntries: model.folderEntries
                property string itemFolderDisplay: model.folderDisplay
                property Item surfaceItem: canvas

                z: canvas.raisedItem === itemLoader.item ? 2 : 0
                sourceComponent: model.isContainer ? containerComponent : widgetComponent

                Component {
                    id: widgetComponent

                    DesktopItem {
                        surface: itemLoader.surfaceItem
                        itemIndex: itemLoader.rowIndex
                        pluginId: itemLoader.itemPluginId
                        pluginName: itemLoader.itemPluginName
                        itemX: itemLoader.itemPosX
                        itemY: itemLoader.itemPosY
                        itemWidth: itemLoader.itemW
                        itemHeight: itemLoader.itemH
                        resizable: itemLoader.itemResizable
                        collapsed: itemLoader.itemCollapsed
                        titleBarVisible: itemLoader.itemTitleBarVisible
                        backgroundVisible: itemLoader.itemBackgroundVisible
                        iconSource: itemLoader.itemIconSource
                        widgetSource: itemLoader.itemWidgetSource
                        folderEntries: itemLoader.itemFolderEntries
                        folderDisplay: itemLoader.itemFolderDisplay
                    }
                }

                Component {
                    id: containerComponent

                    DesktopContainer {
                        surface: itemLoader.surfaceItem
                        itemIndex: itemLoader.rowIndex
                        pluginName: itemLoader.itemPluginName
                        itemX: itemLoader.itemPosX
                        itemY: itemLoader.itemPosY
                        itemWidth: itemLoader.itemW
                        itemHeight: itemLoader.itemH
                        collapsed: itemLoader.itemCollapsed
                        widgetSource: itemLoader.itemWidgetSource
                        childItems: itemLoader.itemChildItems
                    }
                }
            }
        }

        // 文件夹列表文件条目拖出时的静态预览（图标 + 名称），仅视觉反馈、不响应指针、无动画
        Rectangle {
            id: entryGhost
            visible: canvas.entryDragActive
            enabled: false
            z: 20
            x: Math.round(canvas.entryDragX + Theme.space2)
            y: Math.round(canvas.entryDragY + Theme.space2)
            width: ghostRow.implicitWidth + Theme.space3 * 2
            height: Theme.space6 + Theme.space2 * 2
            radius: Theme.radiusMd
            color: Theme.bgSurface
            border.width: 1
            border.color: Theme.borderSelected

            Row {
                id: ghostRow
                anchors.centerIn: parent
                spacing: Theme.space1

                Image {
                    width: Theme.space6
                    height: Theme.space6
                    source: canvas.entryDragIcon
                    sourceSize.width: Theme.space6 * 2
                    sourceSize.height: Theme.space6 * 2
                    fillMode: Image.PreserveAspectFit
                    smooth: true
                }

                Text {
                    width: Math.min(implicitWidth, Theme.space6 * 6)
                    text: canvas.entryDragName
                    elide: Text.ElideRight
                    color: Theme.textPrimary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontCaption
                    anchors.verticalCenter: parent.verticalCenter
                }
            }
        }

        // 文件夹列表条目悬停提示：静态非交互浮层，显示在鼠标指针下方（偏移 space2，随指针移动）；
        // 右侧超出画布时夹取，底部空间不足时翻到指针上方
        Rectangle {
            id: entryTooltip
            visible: canvas.entryTooltipVisible
            enabled: false
            z: 30
            readonly property real maxTextWidth: Math.max(0, Math.min(Theme.folderTooltipMaxWidth,
                                                                  canvas.width - Theme.space2 * 2 - Theme.space3 * 2))
            width: Math.min(tooltipColumn.implicitWidth + Theme.space3 * 2,
                            Math.max(0, canvas.width - Theme.space2 * 2))
            height: tooltipColumn.implicitHeight + Theme.space2 * 2
            radius: Theme.radiusMd
            color: Theme.bgSurface
            border.width: 1
            border.color: Theme.borderStrong
            x: {
                const margin = Theme.space2
                const offset = Theme.space2
                const maxX = Math.max(margin, canvas.width - width - margin)
                return Math.max(margin, Math.min(canvas.entryTooltipPointerX + offset, maxX))
            }
            y: {
                const margin = Theme.space2
                const offset = Theme.space2
                const maxY = Math.max(margin, canvas.height - height - margin)
                const below = canvas.entryTooltipPointerY + offset
                if (below <= maxY)
                    return Math.max(margin, below)
                return Math.max(margin, Math.min(canvas.entryTooltipPointerY - height - offset, maxY))
            }

            Column {
                id: tooltipColumn
                x: Theme.space3
                y: Theme.space2
                spacing: Theme.space1

                Text {
                    width: Math.min(implicitWidth, entryTooltip.maxTextWidth)
                    text: canvas.entryTooltipName
                    color: Theme.textPrimary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                    font.weight: Theme.fontWeightMedium
                    elide: Text.ElideRight
                    maximumLineCount: 1
                }

                Text {
                    width: Math.min(implicitWidth, entryTooltip.maxTextWidth)
                    text: qsTr("Modified: %1").arg(canvas.formatEntryModified(canvas.entryTooltipModifiedMs))
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontCaption
                    elide: Text.ElideRight
                    maximumLineCount: 1
                }

                Text {
                    width: Math.min(implicitWidth, entryTooltip.maxTextWidth)
                    text: qsTr("Size: %1").arg(canvas.formatEntrySize(canvas.entryTooltipSizeBytes,
                                                                      canvas.entryTooltipIsDir))
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontCaption
                    elide: Text.ElideRight
                    maximumLineCount: 1
                }
            }
        }
    }

    // 分页圆点：始终显示与页数相同的圆点并高亮当前页；仅作指示，不响应点击、无动画/Timer
    Row {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Theme.space3
        spacing: Theme.space1
        z: 3

        Repeater {
            model: DesktopLayout.pageCount

            Rectangle {
                width: Theme.space2
                height: Theme.space2
                radius: Theme.radiusFull
                color: index === DesktopLayout.currentPage ? Theme.accent : Theme.textDisabled
            }
        }
    }
}
