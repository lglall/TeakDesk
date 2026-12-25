import QtQuick

Item {
    id: root

    // 插件通用占位内容：有系统图标（iconSource）时显示图标 + 真实名称，否则显示占位图元 + 插件名；
    // titleBarVisible 供文件夹等自绘组件判断当前态
    property string pluginName: ""
    property bool titleBarVisible: true
    property url iconSource: ""
    readonly property bool hasIcon: root.iconSource.toString() !== ""
    readonly property int iconSize: root.hasIcon ? Theme.fileIconSize : Theme.space6
    // 64px 系统图标与两行名称需要更紧凑的间距才能放进 96px 紧凑卡片
    readonly property int iconLabelGap: root.hasIcon ? Theme.space1 : Theme.space2

    // 内容整体垂直居中；模型有效高度已包含名称换行额外行高（DesktopLayout::cardLabelExtraHeight），
    // 名称换行时插件向下增高、图标顶部位置保持不变，不会被文字向上顶
    Item {
        anchors.centerIn: parent
        width: Math.max(0, root.width - Theme.space3 * 2)
        height: root.iconSize + root.iconLabelGap + label.implicitHeight

        Item {
            id: iconBox
            anchors.top: parent.top
            anchors.horizontalCenter: parent.horizontalCenter
            width: root.iconSize
            height: root.iconSize

            // 无系统图标时（天气/时钟等占位插件）显示方形占位图元
            Rectangle {
                id: glyph
                anchors.fill: parent
                visible: !root.hasIcon
                radius: Theme.radiusSm
                color: Theme.bgSurface
                border.width: 1
                border.color: Theme.borderStrong
            }

            // 系统图标按 2 倍尺寸请求，保证高分屏清晰；尺寸由 FileIconProvider 限制在 16–128px
            Image {
                anchors.fill: parent
                visible: root.hasIcon
                source: root.hasIcon ? root.iconSource : ""
                sourceSize.width: Theme.fileIconSize * 2
                sourceSize.height: Theme.fileIconSize * 2
                fillMode: Image.PreserveAspectFit
                smooth: true
            }
        }

        Text {
            id: label
            anchors.top: iconBox.bottom
            anchors.topMargin: root.iconLabelGap
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: root.pluginName
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontCaption
            font.weight: Theme.fontWeightMedium
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
        }
    }
}
