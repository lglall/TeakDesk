import QtQuick
import TeakDesk

Item {
    id: root

    property string pluginName: ""
    property bool titleBarVisible: false
    property url iconSource: ""
    // 宿主注入的内容区实际可见性；仅真正可见时订阅共享时间源，避免隐藏/最小化/折叠时持续刷新
    property bool hostVisible: true
    // 宿主注入的全局时钟样式（digital / analog）、所选时区 ID 列表与自定义名称映射
    property string clockStyle: "digital"
    property var clockTimeZones: []
    property var clockTimeZoneNames: ({})

    readonly property var hostWindow: Window.window
    readonly property bool windowVisible: hostWindow === null
        || (hostWindow.visible
            && hostWindow.visibility !== Window.Minimized
            && hostWindow.visibility !== Window.Hidden)
    readonly property bool shouldTick: root.hostVisible && root.windowVisible
    property int timeWatchId: 0

    // 随插件内容区等比缩放：以单时区翻页时钟实际内容基准 170×88 为基准，宽高比例取小避免内容越界
    readonly property real contentScale: {
        if (root.width <= 0 || root.height <= 0)
            return 1
        const ratio = Math.min(root.width / Theme.clockBaseWidth,
                               root.height / Theme.clockBaseHeight)
        return Math.max(Theme.clockMinScale, Math.min(Theme.clockMaxScale, ratio))
    }
    readonly property real scaledSpace1: Theme.space1 * root.contentScale
    readonly property real scaledSpace2: Theme.space2 * root.contentScale
    // 表盘默认上下内边距取 space1 的一半，避免表盘贴边同时尽量少占内容区高度
    readonly property real dialVerticalInset: root.scaledSpace1 / 2
    // 表盘标签基准块宽：按标签缩放上限派生，避免拉高卡片时日期行过宽把多时区挤成单列
    readonly property real labelScale: Math.min(root.contentScale, Theme.clockLabelMaxScale)
    readonly property real analogCellWidth: Theme.clockAnalogCellWidth * root.labelScale
    // 数字翻页时钟最小基准宽度：4 张大卡 + 2 张秒卡 + 组内间距 + 组间/冒号间距（默认 170px）
    readonly property real flipBaseWidth: 4 * Theme.clockFlipBigWidth
                                           + 2 * Theme.clockFlipSecondsWidth
                                           + 3 * (Theme.space1 / 2)
                                           + 3 * Theme.space1
                                           + Theme.space1 * 2

    // 宿主退出阶段 deskSDK 可能先被销毁，所有绑定与退订前先判空，避免 Cannot read property 'sys' of null
    readonly property bool sdkReady: typeof deskSDK !== "undefined" && deskSDK !== null

    // 时间显示唯一数据源：绑定共享时间源，由 C++ 按秒边界通知刷新，插件内不使用 Timer/动画
    readonly property date currentTime: root.sdkReady ? deskSDK.sys.currentDateTime : new Date(0)
    readonly property var weekdayNames: [
        qsTr("Sunday"),
        qsTr("Monday"),
        qsTr("Tuesday"),
        qsTr("Wednesday"),
        qsTr("Thursday"),
        qsTr("Friday"),
        qsTr("Saturday")
    ]
    readonly property var emptyEntry: ({
        ok: false,
        timeZoneId: "",
        offsetSeconds: 0,
        isSystem: false,
        year: 0,
        month: 0,
        day: 0,
        hour: 0,
        minute: 0,
        second: 0,
        weekday: 0
    })

    // 每个所选时区一帧时间快照；依赖 currentTime 保证每秒刷新。
    // QML 的 Date 始终按本地时区展示，因此其它时区必须用 timeZoneNow() 的字段渲染。
    readonly property var zoneEntries: {
        if (!root.sdkReady)
            return []
        const stamp = root.currentTime
        if (!stamp)
            return []
        const zones = (root.clockTimeZones && root.clockTimeZones.length > 0)
                ? root.clockTimeZones : [""]
        const result = []
        for (let i = 0; i < zones.length; ++i) {
            const info = deskSDK.sys.timeZoneNow(zones[i])
            if (info && info.ok)
                result.push(info)
        }
        if (result.length === 0) {
            const fallback = deskSDK.sys.timeZoneNow("")
            if (fallback && fallback.ok)
                result.push(fallback)
        }
        return result
    }

    // 维护共享时间源订阅：可见时订阅、不可见与销毁时退订，多个时钟实例各自独立订阅
    function syncTimeWatch() {
        if (!root.sdkReady)
            return
        if (root.shouldTick && root.timeWatchId === 0) {
            root.timeWatchId = deskSDK.sys.watchTime()
        } else if (!root.shouldTick && root.timeWatchId !== 0) {
            deskSDK.sys.unwatchTime(root.timeWatchId)
            root.timeWatchId = 0
        }
    }

    function pad2(value) {
        return value < 10 ? "0" + value : "" + value
    }

    // 数字翻页卡按 4 个字符位取时分（HHmm）；冒号由独立图元绘制，不混入数字字符串
    function formatHourMinuteDigits(entry) {
        return root.pad2(entry.hour) + root.pad2(entry.minute)
    }

    function formatDate(entry) {
        return entry.year + "-" + root.pad2(entry.month) + "-" + root.pad2(entry.day)
    }

    function weekdayText(entry) {
        return root.weekdayNames[entry.weekday] || ""
    }

    // 数字与表盘样式共用的日期/本地化星期文案
    function formatDateWeekday(entry) {
        return root.formatDate(entry) + " · " + root.weekdayText(entry)
    }

    // 时区显示名称：优先全局自定义名称（trim 后非空），未设置时回退 UTC/UTC 偏移时区 ID
    function zoneDisplayName(entry) {
        if (!entry || !entry.timeZoneId)
            return ""
        const names = root.clockTimeZoneNames
        if (names && typeof names === "object") {
            const raw = names[entry.timeZoneId]
            if (typeof raw === "string") {
                const trimmed = raw.trim()
                if (trimmed.length > 0)
                    return trimmed
            }
        }
        return entry.timeZoneId
    }

    // 滚轮滚动入口：由宿主 dragArea.onWheel 转发，正数向上、负数向下
    function scrollBy(deltaY) {
        const item = styleLoader.item
        if (!item || typeof item.scrollBy !== "function")
            return false
        return item.scrollBy(deltaY)
    }

    onShouldTickChanged: syncTimeWatch()
    Component.onCompleted: syncTimeWatch()
    Component.onDestruction: {
        if (root.timeWatchId !== 0) {
            if (root.sdkReady)
                deskSDK.sys.unwatchTime(root.timeWatchId)
            root.timeWatchId = 0
        }
    }

    // 翻页数字半卡：裁切完整高度的数字文本，供静态底层与翻页薄片复用
    component FlipHalf: Rectangle {
        id: halfCard

        property string value: "0"
        property bool topHalf: true
        property real fullHeight: 0
        property real halfHeight: 0
        property int digitPixelSize: Theme.fontDisplay
        property color digitColor: Theme.clockFlipDigit
        property real cornerRadius: Theme.radiusSm

        topLeftRadius: halfCard.topHalf ? halfCard.cornerRadius : 0
        topRightRadius: halfCard.topHalf ? halfCard.cornerRadius : 0
        bottomLeftRadius: halfCard.topHalf ? 0 : halfCard.cornerRadius
        bottomRightRadius: halfCard.topHalf ? 0 : halfCard.cornerRadius
        color: halfCard.topHalf ? Theme.clockFlipCardTop : Theme.clockFlipCardBottom
        clip: true

        Text {
            width: parent.width
            height: halfCard.fullHeight
            y: halfCard.topHalf ? 0 : -halfCard.halfHeight
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            text: halfCard.value
            color: halfCard.digitColor
            font.family: Theme.fontFamily
            font.pixelSize: halfCard.digitPixelSize
            font.weight: Theme.fontWeightSemiBold
        }
    }

    // 静态翻页数字卡：上下半卡裁切完整数字，仅数字值变化时播放单次短时翻页动画（无 Timer/循环/Canvas）
    component FlipDigit: Item {
        id: flipDigit

        property string value: "0"
        property int digitPixelSize: Theme.fontDisplay
        property color digitColor: Theme.clockFlipDigit
        property real cornerRadius: Theme.radiusSm

        // 翻页状态：fromValue 为上一稳定数字，toValue 为目标数字；
        // 静态底层显示新上半与旧下半，翻页薄片分别显示旧上半与新下半
        property string fromValue: value
        property string toValue: value
        property bool ready: false
        property real topFlapAngle: 0
        property real bottomFlapAngle: 90
        readonly property real halfHeight: Math.ceil(flipDigit.height / 2)

        // 初始绑定与样式/尺寸切换不播放动画，仅在就绪后数字值真正变化时触发一次
        onValueChanged: {
            if (!flipDigit.ready) {
                flipDigit.fromValue = flipDigit.value
                flipDigit.toValue = flipDigit.value
                return
            }
            if (flipDigit.value === flipDigit.toValue)
                return
            flipDigit.fromValue = flipDigit.toValue
            flipDigit.toValue = flipDigit.value
            flipDigit.topFlapAngle = 0
            flipDigit.bottomFlapAngle = 90
            flipAnimation.restart()
        }

        Component.onCompleted: {
            flipDigit.fromValue = flipDigit.value
            flipDigit.toValue = flipDigit.value
            flipDigit.ready = true
        }

        FlipHalf {
            id: topBase
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: flipDigit.halfHeight
            value: flipDigit.toValue
            topHalf: true
            fullHeight: flipDigit.height
            halfHeight: flipDigit.halfHeight
            digitPixelSize: flipDigit.digitPixelSize
            digitColor: flipDigit.digitColor
            cornerRadius: flipDigit.cornerRadius
        }

        FlipHalf {
            id: bottomBase
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: topBase.bottom
            anchors.bottom: parent.bottom
            value: flipDigit.fromValue
            topHalf: false
            fullHeight: flipDigit.height
            halfHeight: flipDigit.halfHeight
            digitPixelSize: flipDigit.digitPixelSize
            digitColor: flipDigit.digitColor
            cornerRadius: flipDigit.cornerRadius
        }

        // 上半翻页薄片：显示旧数字上半，绕中缝向后翻折 0° → -90° 露出新数字上半
        Item {
            id: topFlap
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: flipDigit.halfHeight
            visible: false
            z: 2
            transform: Rotation {
                origin.x: topFlap.width / 2
                origin.y: topFlap.height
                axis.x: 1
                axis.y: 0
                axis.z: 0
                angle: flipDigit.topFlapAngle
            }

            FlipHalf {
                anchors.fill: parent
                value: flipDigit.fromValue
                topHalf: true
                fullHeight: flipDigit.height
                halfHeight: flipDigit.halfHeight
                digitPixelSize: flipDigit.digitPixelSize
                digitColor: flipDigit.digitColor
                cornerRadius: flipDigit.cornerRadius
            }
        }

        // 下半翻页薄片：显示新数字下半，绕中缝翻下 90° → 0° 覆盖旧数字下半
        Item {
            id: bottomFlap
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: topBase.bottom
            anchors.bottom: parent.bottom
            visible: false
            z: 2
            transform: Rotation {
                origin.x: bottomFlap.width / 2
                origin.y: 0
                axis.x: 1
                axis.y: 0
                axis.z: 0
                angle: flipDigit.bottomFlapAngle
            }

            FlipHalf {
                anchors.fill: parent
                value: flipDigit.toValue
                topHalf: false
                fullHeight: flipDigit.height
                halfHeight: flipDigit.halfHeight
                digitPixelSize: flipDigit.digitPixelSize
                digitColor: flipDigit.digitColor
                cornerRadius: flipDigit.cornerRadius
            }
        }

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            y: topBase.height
            height: 1
            color: Theme.clockFlipCardSeam
            z: 3
        }

        Rectangle {
            anchors.fill: parent
            radius: flipDigit.cornerRadius
            color: "transparent"
            border.width: 1
            border.color: Theme.clockFlipCardBorder
            z: 4
        }

        // 单次两阶段翻页：先旧上半翻折，再新下半翻下；结束同步底层并隐藏薄片
        SequentialAnimation {
            id: flipAnimation
            running: false

            onStarted: {
                topFlap.visible = true
                bottomFlap.visible = false
            }

            NumberAnimation {
                target: flipDigit
                property: "topFlapAngle"
                from: 0
                to: -90
                duration: Theme.clockFlipHalfDuration
                easing.type: Easing.InQuad
            }

            ScriptAction {
                script: {
                    topFlap.visible = false
                    bottomFlap.visible = true
                }
            }

            NumberAnimation {
                target: flipDigit
                property: "bottomFlapAngle"
                from: 90
                to: 0
                duration: Theme.clockFlipHalfDuration
                easing.type: Easing.OutQuad
            }

            ScriptAction {
                script: {
                    flipDigit.fromValue = flipDigit.toValue
                    topFlap.visible = false
                    bottomFlap.visible = false
                }
            }
        }
    }

    // 名称与日期/星期标签列：数字与表盘样式复用，保持顺序、字号、颜色与行间距一致
    component ZoneCaption: Column {
        id: caption

        property string nameText: ""
        property string dateText: ""
        property real captionScale: 1
        property real textWidth: 0

        readonly property int nameFont: Math.max(1, Math.round(Theme.fontBody * caption.captionScale))
        readonly property int dateFont: Math.max(1, Math.round(Theme.fontCaption * caption.captionScale))
        readonly property real lineSpacing: Math.max(1, Math.round(Theme.space1 * caption.captionScale / 2))

        width: caption.textWidth
        spacing: caption.lineSpacing

        Text {
            width: caption.textWidth
            horizontalAlignment: Text.AlignHCenter
            text: caption.nameText
            elide: Text.ElideRight
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: caption.nameFont
            font.weight: Theme.fontWeightMedium
        }

        Text {
            width: caption.textWidth
            horizontalAlignment: Text.AlignHCenter
            text: caption.dateText
            elide: Text.ElideRight
            color: Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: caption.dateFont
        }
    }

    // 单时区翻页时钟：HH:mm 大翻页卡 + accent 冒号 + 秒数小翻页卡，下方依次为名称与日期/星期
    component FlipClock: Item {
        id: flipClock

        property string hourMinuteDigits: "0000"
        property string secondText: "00"
        property string nameText: ""
        property string dateText: ""
        property real clockScale: 1
        property real textWidth: 0

        readonly property real bigWidth: Theme.clockFlipBigWidth * flipClock.clockScale
        readonly property real bigHeight: Theme.clockFlipBigHeight * flipClock.clockScale
        readonly property real smallWidth: Theme.clockFlipSecondsWidth * flipClock.clockScale
        readonly property real smallHeight: Theme.clockFlipSecondsHeight * flipClock.clockScale
        readonly property real digitGap: Math.max(1, Math.round(Theme.space1 * flipClock.clockScale / 2))
        readonly property real groupGap: Math.max(1, Math.round(Theme.space1 * flipClock.clockScale))
        readonly property real colonWidth: Math.max(2, Math.round(Theme.space1 * 2 * flipClock.clockScale))
        readonly property real dotSize: Math.max(2, Math.round(Theme.space1 * flipClock.clockScale))
        readonly property real cardRadius: Math.max(2, Math.round(Theme.radiusSm * flipClock.clockScale))
        readonly property int bigFont: Math.max(1, Math.round(Theme.fontDisplay * flipClock.clockScale))
        readonly property int smallFont: Math.max(1, Math.round(Theme.fontCaption * flipClock.clockScale))
        readonly property real lineSpacing: Math.max(1, Math.round(Theme.space1 * flipClock.clockScale / 2))

        implicitWidth: timeRow.width
        implicitHeight: clockColumn.implicitHeight

        Column {
            id: clockColumn
            anchors.horizontalCenter: parent.horizontalCenter
            // 标签列宽度撑满单元格，显式取文本宽度作为列宽，保证下方时间行相对同一中线居中
            width: flipClock.textWidth > 0 ? flipClock.textWidth : flipClock.implicitWidth
            spacing: flipClock.lineSpacing

            Item {
                width: clockColumn.width
                height: timeRow.height

                Row {
                    id: timeRow
                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: flipClock.groupGap

                Row {
                    spacing: flipClock.digitGap

                    FlipDigit {
                        width: flipClock.bigWidth
                        height: flipClock.bigHeight
                        digitPixelSize: flipClock.bigFont
                        cornerRadius: flipClock.cardRadius
                        value: flipClock.hourMinuteDigits.charAt(0)
                    }

                    FlipDigit {
                        width: flipClock.bigWidth
                        height: flipClock.bigHeight
                        digitPixelSize: flipClock.bigFont
                        cornerRadius: flipClock.cardRadius
                        value: flipClock.hourMinuteDigits.charAt(1)
                    }
                }

                Item {
                    width: flipClock.colonWidth
                    height: flipClock.bigHeight

                    Column {
                        anchors.centerIn: parent
                        spacing: flipClock.groupGap

                        Rectangle {
                            anchors.horizontalCenter: parent.horizontalCenter
                            width: flipClock.dotSize
                            height: flipClock.dotSize
                            radius: Theme.radiusFull
                            color: Theme.clockFlipAccent
                        }

                        Rectangle {
                            anchors.horizontalCenter: parent.horizontalCenter
                            width: flipClock.dotSize
                            height: flipClock.dotSize
                            radius: Theme.radiusFull
                            color: Theme.clockFlipAccent
                        }
                    }
                }

                Row {
                    spacing: flipClock.digitGap

                    FlipDigit {
                        width: flipClock.bigWidth
                        height: flipClock.bigHeight
                        digitPixelSize: flipClock.bigFont
                        cornerRadius: flipClock.cardRadius
                        value: flipClock.hourMinuteDigits.charAt(2)
                    }

                    FlipDigit {
                        width: flipClock.bigWidth
                        height: flipClock.bigHeight
                        digitPixelSize: flipClock.bigFont
                        cornerRadius: flipClock.cardRadius
                        value: flipClock.hourMinuteDigits.charAt(3)
                    }
                }

                Item {
                    width: secondsRow.width
                    height: flipClock.bigHeight

                    Row {
                        id: secondsRow
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        spacing: flipClock.digitGap

                        FlipDigit {
                            width: flipClock.smallWidth
                            height: flipClock.smallHeight
                            digitPixelSize: flipClock.smallFont
                            digitColor: Theme.clockFlipAccent
                            cornerRadius: flipClock.cardRadius
                            value: flipClock.secondText.charAt(0)
                        }

                        FlipDigit {
                            width: flipClock.smallWidth
                            height: flipClock.smallHeight
                            digitPixelSize: flipClock.smallFont
                            digitColor: Theme.clockFlipAccent
                            cornerRadius: flipClock.cardRadius
                            value: flipClock.secondText.charAt(1)
                        }
                    }
                }
                }
            }

            ZoneCaption {
                textWidth: flipClock.textWidth
                captionScale: Math.min(flipClock.clockScale, Theme.clockLabelMaxScale)
                nameText: flipClock.nameText
                dateText: flipClock.dateText
            }
        }
    }

    Loader {
        id: styleLoader
        anchors.fill: parent
        sourceComponent: root.clockStyle === "analog" ? analogComponent : digitalComponent
    }

    // 数字样式：每个时区一个静态翻页时钟，单时区居中，多时区自动换行网格 + 滚轮滚动
    Component {
        id: digitalComponent

        Flickable {
            id: digitalFlick
            width: styleLoader.width
            height: styleLoader.height
            clip: true
            interactive: false
            boundsBehavior: Flickable.StopAtBounds
            contentWidth: width
            contentHeight: Math.max(height, digitalContent.height)

            // 保留左右外间距，单时区/单列居中显示且不贴边
            readonly property real gridWidth: Math.max(0, width - root.scaledSpace2 * 2)
            readonly property real gridGap: root.scaledSpace2
            // 按内容区缩放后的理想单元格宽换行，避免大卡片上多时区被压成很小的翻页钟
            readonly property int gridColumns: {
                if (gridWidth <= 0)
                    return 1
                const idealCellWidth = root.flipBaseWidth * root.contentScale
                return Math.max(1, Math.min(root.zoneEntries.length,
                    Math.floor((gridWidth + gridGap) / (idealCellWidth + gridGap))))
            }
            readonly property real cellWidth: gridColumns > 1
                ? Math.max(0, (gridWidth - (gridColumns - 1) * gridGap) / gridColumns)
                : gridWidth
            readonly property real cellScale: gridWidth <= 0
                ? root.contentScale
                : Math.max(Theme.clockMinScale,
                           Math.min(root.contentScale, cellWidth / root.flipBaseWidth))

            function scrollBy(deltaY) {
                const maxY = Math.max(0, contentHeight - height)
                if (maxY <= 0)
                    return false
                contentY = Math.max(0, Math.min(maxY, contentY - deltaY))
                return true
            }

            onContentHeightChanged: contentY = Math.max(0, Math.min(contentY, Math.max(0, contentHeight - height)))
            onHeightChanged: contentY = Math.max(0, Math.min(contentY, Math.max(0, contentHeight - height)))

            Item {
                id: digitalContent
                width: digitalFlick.width
                height: digitalGrid.height
                y: Math.max(0, (digitalFlick.height - height) / 2)

                Grid {
                    id: digitalGrid
                    anchors.horizontalCenter: parent.horizontalCenter
                    columns: digitalFlick.gridColumns
                    spacing: digitalFlick.gridGap

                    // 固定数量 delegate（model 为数量，避免每秒重建），按 index 绑定当前时区
                    Repeater {
                        model: root.zoneEntries.length

                        delegate: Item {
                            id: zoneCell
                            required property int index
                            readonly property var entry: root.zoneEntries[index] || root.emptyEntry

                            width: digitalFlick.cellWidth
                            height: zoneClock.implicitHeight

                            FlipClock {
                                id: zoneClock
                                anchors.horizontalCenter: parent.horizontalCenter
                                width: parent.width
                                clockScale: digitalFlick.cellScale
                                textWidth: parent.width
                                hourMinuteDigits: root.formatHourMinuteDigits(zoneCell.entry)
                                secondText: root.pad2(zoneCell.entry.second)
                                nameText: root.zoneDisplayName(zoneCell.entry)
                                dateText: root.formatDateWeekday(zoneCell.entry)
                            }
                        }
                    }
                }
            }
        }
    }

    // 表盘样式：静态圆形表盘网格（无 Canvas/动画），每时区一个表盘，下方依次为自定义名称与日期/星期
    Component {
        id: analogComponent

        Flickable {
            id: analogFlick
            width: styleLoader.width
            height: styleLoader.height
            clip: true
            interactive: false
            boundsBehavior: Flickable.StopAtBounds
            contentWidth: width
            contentHeight: Math.max(height, analogContent.height)

            // 与数字样式一致保留左右外间距，表盘与标签不贴边
            readonly property real gridWidth: Math.max(0, width - root.scaledSpace2 * 2)

            function scrollBy(deltaY) {
                const maxY = Math.max(0, contentHeight - height)
                if (maxY <= 0)
                    return false
                contentY = Math.max(0, Math.min(maxY, contentY - deltaY))
                return true
            }

            onContentHeightChanged: contentY = Math.max(0, Math.min(contentY, Math.max(0, contentHeight - height)))
            onHeightChanged: contentY = Math.max(0, Math.min(contentY, Math.max(0, contentHeight - height)))

            Item {
                id: analogContent
                width: analogFlick.width
                height: dialGrid.height
                y: Math.max(0, (analogFlick.height - height) / 2)

                Grid {
                    id: dialGrid
                    anchors.horizontalCenter: parent.horizontalCenter
                    columns: Math.max(1, Math.min(root.zoneEntries.length,
                        Math.floor((analogFlick.gridWidth + root.scaledSpace2)
                                   / (root.analogCellWidth + root.scaledSpace2))))
                    spacing: root.scaledSpace2

                    Repeater {
                        model: root.zoneEntries.length

                        delegate: Item {
                            id: dialRoot
                            required property int index
                            readonly property var entry: root.zoneEntries[index] || root.emptyEntry
                            // 单时区按网格宽铺满；多时区在标签基准宽与表盘边长之间取大，表盘随卡片高度放大时块仍紧凑、间距不拉大
                            readonly property real maxCellWidth: Math.max(0,
                                (analogFlick.gridWidth - (dialGrid.columns - 1) * root.scaledSpace2)
                                        / dialGrid.columns)
                            // 表盘边长按可用宽高动态放大；始终为下方名称与日期/星期标签预留高度，不因宽卡片改为左右并排
                            readonly property real availableDialHeight: Math.max(0, analogFlick.height
                                - root.dialVerticalInset * 2
                                - root.scaledSpace1
                                - dialLabels.implicitHeight)
                            readonly property real dialSize: Math.max(0, Math.min(
                                maxCellWidth, availableDialHeight,
                                Theme.clockDial * Theme.clockMaxScale))
                            readonly property real cellWidth: root.zoneEntries.length === 1
                                ? Math.max(root.analogCellWidth, analogFlick.gridWidth)
                                : Math.max(root.analogCellWidth, dialSize)

                            width: cellWidth
                            height: dialRoot.dialSize + root.scaledSpace1 + dialLabels.implicitHeight

                            Rectangle {
                                id: dialFace
                                x: (dialRoot.width - dialRoot.dialSize) / 2
                                y: 0
                                width: dialRoot.dialSize
                                height: dialRoot.dialSize
                                radius: Theme.radiusFull
                                color: Theme.bgSurface
                                border.width: 1
                                border.color: Theme.borderStrong

                                // 12 个整点刻度：旋转父项定位，整点加粗加长
                                Repeater {
                                    model: 12

                                    delegate: Item {
                                        required property int index
                                        anchors.fill: parent
                                        rotation: index * 30

                                        Rectangle {
                                            readonly property bool major: index % 3 === 0
                                            anchors.horizontalCenter: parent.horizontalCenter
                                            y: root.scaledSpace1
                                            width: major ? root.scaledSpace1 : root.scaledSpace1 / 2
                                            height: major ? root.scaledSpace1 : root.scaledSpace1 / 2
                                            radius: root.scaledSpace1 / 2
                                            color: major ? Theme.textSecondary : Theme.textDisabled
                                        }
                                    }
                                }

                                // 时针：整尺寸旋转容器 + 从中心向 12 点方向的指针矩形
                                Item {
                                    anchors.fill: parent
                                    rotation: (dialRoot.entry.hour % 12) * 30
                                              + dialRoot.entry.minute * 0.5
                                              + dialRoot.entry.second / 120

                                    Rectangle {
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        anchors.bottom: parent.verticalCenter
                                        width: root.scaledSpace1
                                        height: dialRoot.dialSize * 0.22
                                        radius: root.scaledSpace1 / 2
                                        color: Theme.textPrimary
                                    }
                                }

                                // 分针
                                Item {
                                    anchors.fill: parent
                                    rotation: dialRoot.entry.minute * 6 + dialRoot.entry.second * 0.1

                                    Rectangle {
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        anchors.bottom: parent.verticalCenter
                                        width: root.scaledSpace1
                                        height: dialRoot.dialSize * 0.30
                                        radius: root.scaledSpace1 / 2
                                        color: Theme.textPrimary
                                    }
                                }

                                // 秒针
                                Item {
                                    anchors.fill: parent
                                    rotation: dialRoot.entry.second * 6

                                    Rectangle {
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        anchors.bottom: parent.verticalCenter
                                        width: Math.max(1, root.scaledSpace1 / 4)
                                        height: dialRoot.dialSize * 0.36
                                        color: Theme.accent
                                    }
                                }

                                Rectangle {
                                    anchors.centerIn: parent
                                    width: root.scaledSpace2
                                    height: root.scaledSpace2
                                    radius: Theme.radiusFull
                                    color: Theme.accent
                                }
                            }

                            ZoneCaption {
                                id: dialLabels
                                y: dialFace.y + dialFace.height + root.scaledSpace1
                                textWidth: dialRoot.width
                                captionScale: root.labelScale
                                nameText: root.zoneDisplayName(dialRoot.entry)
                                dateText: root.formatDateWeekday(dialRoot.entry)
                            }
                        }
                    }
                }
            }
        }
    }
}
