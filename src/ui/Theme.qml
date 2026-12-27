pragma Singleton
import QtQuick

QtObject {
    readonly property string effectiveTheme: ThemeManager.effectiveTheme

    // 全局设计令牌：所有 QML 的颜色、间距、圆角、字号必须来自本单例，禁止硬编码
    readonly property bool isDark: effectiveTheme === "dark"

    readonly property color bgWindow: isDark ? "#1B1D21" : "#F5F6F8"
    readonly property color bgSurface: isDark ? "#23262B" : "#FFFFFF"
    readonly property color bgSurfaceHover: isDark ? "#2C3036" : "#F0F1F3"
    readonly property color bgSurfaceActive: isDark ? "#353A41" : "#E6E8EB"
    // 文件夹插件半透明底色：浅色约 55% 白 / 深色约 60% 深灰，保留背景透出并承托图标、文字与边框
    readonly property color bgFolderSurface: isDark ? "#992C3036" : "#8CFFFFFF"
    readonly property color borderSubtle: isDark ? "#2E3238" : "#E1E4E8"
    readonly property color borderStrong: isDark ? "#3D424A" : "#C9CED4"
    // 桌面插件选中/拖动/缩放描边：低饱和中性石板灰，与暖色强调色分层，避免暖黄整框描边突兀
    readonly property color borderSelected: isDark ? "#97A2AE" : "#6F7A86"
    readonly property color textPrimary: isDark ? "#ECEEF1" : "#1B1D21"
    readonly property color textSecondary: isDark ? "#A3A9B3" : "#5A6069"
    readonly property color textDisabled: isDark ? "#6B717A" : "#9AA0A8"
    readonly property color accent: isDark ? "#E19A5C" : "#A55A24"
    readonly property color accentHover: isDark ? "#EBAE77" : "#8F4E1F"
    readonly property color accentPressed: isDark ? "#F2C08F" : "#7A421A"
    readonly property color textOnAccent: isDark ? "#1A1208" : "#FFFFFF"
    readonly property color danger: isDark ? "#F07267" : "#C53A2F"
    readonly property color textOnDanger: "#FFFFFF"
    readonly property color focusRing: isDark ? "#E19A5C" : "#A55A24"

    // 时钟翻页卡令牌：深浅色均使用深色卡面，保证与宿主背景的对比度
    readonly property color clockFlipCardTop: isDark ? "#1F2228" : "#343941"
    readonly property color clockFlipCardBottom: isDark ? "#16181C" : "#292D34"
    readonly property color clockFlipCardSeam: isDark ? "#0B0C0E" : "#15171B"
    readonly property color clockFlipCardBorder: isDark ? "#454C56" : "#3A3F47"
    readonly property color clockFlipDigit: isDark ? "#F2F4F7" : "#FFFFFF"
    readonly property color clockFlipAccent: isDark ? "#EBAE77" : "#F0B27A"

    readonly property real alphaFrosted: isDark ? 0.60 : 0.65
    readonly property real alphaFrostedDegraded: 0.88
    readonly property real alphaImageTint: 0.35

    readonly property int space1: 4
    readonly property int space2: 8
    readonly property int space3: 12
    readonly property int space4: 16
    readonly property int space5: 24
    readonly property int space6: 32

    readonly property int radiusSm: 6
    readonly property int radiusMd: 10
    readonly property int radiusLg: 14
    readonly property int radiusFull: 999

    readonly property int resizeEdge: 6
    readonly property int resizeCorner: 12
    // 主窗口空白区拖动切页阈值：水平拖动松手后完成切页的最小位移（超过 8px 锁定后才会跟手平移）
    readonly property int pageSwipeThreshold: 48
    // 切页/回弹平移单段时长：切页滑出/滑入各一段，未超过阈值回弹一段；拖动跟手阶段不运行动画
    readonly property int pageSlideHalfDuration: 160

    readonly property int pluginHeader: 24
    readonly property int containerHeader: pluginHeader
    readonly property int containerPadding: 8
    readonly property int containerGap: 8
    readonly property int fileIconSize: 64
    // 文件夹条目悬停淡入淡出时长、延迟提示停留时间与提示最大内容宽
    readonly property int folderEntryHoverDuration: 120
    readonly property int folderTooltipDelay: 500
    readonly property int folderTooltipMaxWidth: 256
    readonly property int clockDial: 64
    // 表盘样式名称/日期标签基准块宽：单时区铺满可用网格宽，多时区按该宽紧凑排列避免间距过大
    readonly property int clockAnalogCellWidth: 124
    // 时钟标签缩放上限：文字与表盘标签基准宽达到上限后不再随卡片高度继续放大，避免日期行挤占表盘空间
    readonly property real clockLabelMaxScale: 1.35
    // 数字样式翻页卡基准尺寸：HH:mm 大翻页卡与秒数小翻页卡
    readonly property int clockFlipBigWidth: 28
    readonly property int clockFlipBigHeight: 44
    readonly property int clockFlipSecondsWidth: 16
    readonly property int clockFlipSecondsHeight: 28
    // 数字翻页动画单程时长（半程）：仅数字变化时触发一次，无 Timer/循环
    readonly property int clockFlipHalfDuration: 100
    // 时钟内容缩放基准：单时区翻页时钟实际内容基准宽高（宽 170 与 flipBaseWidth 一致，高 88 覆盖大卡与两行文字），
    // 使默认 188×120 卡片（内容区 188×96）下单时区内容铺满并仅留少量内边距；插件按内容区宽高比例取小并夹取缩放系数
    readonly property int clockBaseWidth: 170
    readonly property int clockBaseHeight: 88
    readonly property real clockMinScale: 0.6
    readonly property real clockMaxScale: 4.0

    readonly property int fontCaption: 12
    readonly property int fontBody: 13
    readonly property int fontSubtitle: 15
    readonly property int fontTitle: 18
    readonly property int fontHeading: 22
    readonly property int fontDisplay: 32
    readonly property int fontWeightRegular: Font.Normal
    readonly property int fontWeightMedium: Font.Medium
    readonly property int fontWeightSemiBold: Font.DemiBold
    readonly property string fontFamily: Qt.platform.os === "osx" ? "PingFang SC"
                                      : Qt.platform.os === "linux" ? "Noto Sans CJK SC"
                                      : "Microsoft YaHei UI"

    readonly property int sidebarWidth: 156

    // 特效令牌（仅 EffectLayer.qml 使用）
    readonly property color effectAuroraA: isDark ? "#E19A5C" : "#D9844A"
    readonly property color effectAuroraB: isDark ? "#4FC3B8" : "#3FA7A0"
    readonly property color effectAuroraC: isDark ? "#8E7CF0" : "#7C6FE0"
    readonly property real effectAuroraOpacity: isDark ? 0.24 : 0.30
    readonly property color effectStar: isDark ? "#FFE7C4" : "#8F4E1F"
    readonly property real effectStarOpacityMin: isDark ? 0.08 : 0.15
    readonly property real effectStarOpacityMax: isDark ? 0.85 : 0.80
    readonly property color effectMeteor: isDark ? "#FFF6E3" : "#A55A24"
    readonly property real effectMeteorOpacity: isDark ? 0.9 : 0.85
    readonly property int effectAuroraSlow: 18000
    readonly property int effectAuroraMid: 14000
    readonly property int effectStarTwinkleMin: 1600
    readonly property int effectStarTwinkleMax: 3800
}
