import QtQuick

Item {
    id: root

    clip: true

    property url backgroundImage: ""

    readonly property string materialKey: MaterialBackend.effectiveMaterial
    readonly property bool hasImage: backgroundImage.toString() !== ""

    readonly property real fillAlpha: materialKey === "acrylic" ? Theme.alphaAcrylic
                                    : materialKey === "acrylicDegraded" ? Theme.alphaAcrylicDegraded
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

    // 材质着色层（纯色 / 亚克力叠在原生模糊之上 / 降级）
    Rectangle {
        anchors.fill: parent
        color: Qt.rgba(Theme.bgWindow.r, Theme.bgWindow.g, Theme.bgWindow.b, root.tintAlpha)
    }

    // 窗口外框
    Rectangle {
        anchors.fill: parent
        color: "transparent"
        border.color: Theme.borderStrong
        border.width: 1
    }
}
