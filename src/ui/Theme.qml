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
    readonly property color borderSubtle: isDark ? "#2E3238" : "#E1E4E8"
    readonly property color borderStrong: isDark ? "#3D424A" : "#C9CED4"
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

    readonly property int pluginHeader: 24
    readonly property int containerHeader: pluginHeader
    readonly property int containerPadding: 8
    readonly property int containerGap: 8
    readonly property int fileIconSize: 64

    readonly property int fontCaption: 12
    readonly property int fontBody: 13
    readonly property int fontSubtitle: 15
    readonly property int fontTitle: 18
    readonly property int fontHeading: 22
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
