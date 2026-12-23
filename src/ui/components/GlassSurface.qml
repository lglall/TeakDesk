import QtQuick

Item {
    id: root

    clip: true

    property bool windowActive: true
    property bool windowVisible: true

    readonly property string materialKey: MaterialBackend.effectiveMaterial
    readonly property bool isLiquidGlass: materialKey === "liquidGlass" || materialKey === "liquidGlassDegraded"
    readonly property bool shimmerRunning: isLiquidGlass && windowVisible && windowActive

    readonly property real fillAlpha: materialKey === "transparent" ? Theme.alphaTransparent
                                    : materialKey === "frosted" ? Theme.alphaFrosted
                                    : materialKey === "liquidGlass" ? Theme.alphaLiquidGlass
                                    : materialKey === "frostedDegraded" ? Theme.alphaFrostedDegraded
                                    : materialKey === "liquidGlassDegraded" ? Theme.alphaLiquidGlassDegraded
                                    : 1.0

    // 液态玻璃质感层参数（材质层允许直接使用白色字面量，见 CODING_STANDARDS 3.3）
    readonly property real highlightStrong: Theme.isDark ? 0.18 : 0.35
    readonly property real highlightSoft: Theme.isDark ? 0.03 : 0.05
    readonly property real sheenAlpha: Theme.isDark ? 0.04 : 0.06
    readonly property real shimmerAlpha: Theme.isDark ? 0.05 : 0.08

    // 材质填充：纯色 / 透明 / 毛玻璃(叠在原生模糊上) / 降级
    Rectangle {
        anchors.fill: parent
        color: Qt.rgba(Theme.bgWindow.r, Theme.bgWindow.g, Theme.bgWindow.b, root.fillAlpha)
    }

    // 液态玻璃质感层：上/左内高光、下/右弱高光、斜向镜面高光带、流动光斑
    Item {
        anchors.fill: parent
        visible: root.isLiquidGlass

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: 1
            color: Qt.rgba(1, 1, 1, root.highlightStrong)
        }

        Rectangle {
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            width: 1
            color: Qt.rgba(1, 1, 1, root.highlightStrong)
        }

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 1
            color: Qt.rgba(1, 1, 1, root.highlightSoft)
        }

        Rectangle {
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            width: 1
            color: Qt.rgba(1, 1, 1, root.highlightSoft)
        }

        Rectangle {
            anchors.centerIn: parent
            width: parent.width * 0.55
            height: parent.height * 1.6
            rotation: -18
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: Qt.rgba(1, 1, 1, 0) }
                GradientStop { position: 0.5; color: Qt.rgba(1, 1, 1, root.sheenAlpha) }
                GradientStop { position: 1.0; color: Qt.rgba(1, 1, 1, 0) }
            }
        }

        Rectangle {
            id: shimmer
            x: root.width * 1.05
            width: parent.width * 0.32
            height: parent.height * 1.7
            y: (parent.height - height) / 2
            rotation: -18
            visible: root.shimmerRunning
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: Qt.rgba(1, 1, 1, 0) }
                GradientStop { position: 0.5; color: Qt.rgba(1, 1, 1, root.shimmerAlpha) }
                GradientStop { position: 1.0; color: Qt.rgba(1, 1, 1, 0) }
            }
        }
    }

    // 高光扫过：仅窗口激活时单次播放，结束后保持静态（避免持续动画占用 CPU）
    NumberAnimation {
        id: sweep
        target: shimmer
        property: "x"
        from: -root.width * 0.75
        to: root.width * 1.05
        duration: Theme.durationSweep
        easing.type: Easing.InOutSine
    }

    onShimmerRunningChanged: {
        if (shimmerRunning)
            sweep.restart()
        else
            sweep.stop()
    }

    Component.onCompleted: {
        if (shimmerRunning)
            sweep.restart()
    }

    // 窗口外框
    Rectangle {
        anchors.fill: parent
        color: "transparent"
        border.color: Theme.borderStrong
        border.width: 1
    }
}
