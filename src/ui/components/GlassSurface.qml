import QtQuick

Item {
    id: root

    clip: true

    property url backgroundImage: ""
    // 窗口外框开关：主窗口关闭以让背景图片/材质铺满到窗口四边
    property bool showBorder: true

    readonly property string materialKey: MaterialBackend.effectiveMaterial
    readonly property bool hasImage: backgroundImage.toString() !== ""

    // 材质着色层始终保持半透明；原生模糊由 MaterialBackend 持续开启（拖动期间也不关闭），
    // 保证窗口拖动/缩放时仍有真实毛玻璃且不会变成实心纯色
    readonly property real fillAlpha: materialKey === "frosted" ? Theme.alphaFrosted
                                    : materialKey === "frostedDegraded" ? Theme.alphaFrostedDegraded
                                    : 1.0
    readonly property real tintAlpha: hasImage ? fillAlpha * Theme.alphaImageTint : fillAlpha

    // 背景图片：sourceSize 限制为窗口尺寸，避免大图原尺寸解码常驻内存
    Image {
        anchors.fill: parent
        source: root.backgroundImage
        visible: root.hasImage
        fillMode: Image.PreserveAspectCrop
        sourceSize.width: Math.max(1, Math.round(root.width))
        sourceSize.height: Math.max(1, Math.round(root.height))
        asynchronous: true
        cache: false
    }

    // 材质着色层（纯色 / 毛玻璃叠在原生模糊之上 / 降级）
    Rectangle {
        anchors.fill: parent
        color: Qt.rgba(Theme.bgWindow.r, Theme.bgWindow.g, Theme.bgWindow.b, root.tintAlpha)
    }

    // 窗口外框（仅普通窗口显示；主窗口 showBorder=false 不绘制）
    Rectangle {
        anchors.fill: parent
        visible: root.showBorder
        color: "transparent"
        border.color: Theme.borderStrong
        border.width: 1
    }
}
