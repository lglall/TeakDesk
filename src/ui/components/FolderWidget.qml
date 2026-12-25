import QtQuick
import TeakDesk

Item {
    id: root

    property string pluginName: ""
    property bool titleBarVisible: false
    property url iconSource: ""
    // 由 DesktopItem 注入的过滤后条目：[{ name, iconSource }]，包含文件夹与文件
    property var entries: []

    // 文件夹双态：紧凑图标态（96×96）复用通用占位卡片且无标题栏；
    // 任一方向拉大超过 96px 后宿主显示标题栏，本组件切换为真实条目网格
    readonly property int cardWidth: Theme.space6 + Theme.space5 + Theme.space1
    readonly property int cardHeight: Theme.space6 + Theme.space5 + Theme.space1

    function wheelDelta(wheel) {
        return wheel.pixelDelta && wheel.pixelDelta.y !== 0
                ? wheel.pixelDelta.y : wheel.angleDelta.y
    }

    // 滚轮滚动入口：由宿主 dragArea.onWheel 或列表滚轮热区转发，正数向上、负数向下
    function scrollBy(deltaY) {
        const item = listLoader.item
        if (!item || typeof item.scrollBy !== "function")
            return false
        return item.scrollBy(deltaY)
    }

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

                    // Flow 自动换行排列真实条目，裁剪超出区域避免溢出组件
                    Flow {
                        id: flow
                        width: flick.width
                        spacing: Theme.space2

                        Repeater {
                            model: root.entries

                            // 文件夹列表条目无卡片底色与边框，保持无背景外观
                            Item {
                                width: root.cardWidth
                                height: root.cardHeight

                                Image {
                                    id: fileIcon
                                    anchors.top: parent.top
                                    anchors.topMargin: Theme.space1
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    width: Theme.space6
                                    height: Theme.space6
                                    source: modelData.iconSource ? String(modelData.iconSource) : ""
                                    sourceSize.width: Theme.space6 * 2
                                    sourceSize.height: Theme.space6 * 2
                                    fillMode: Image.PreserveAspectFit
                                    smooth: true
                                }

                                Text {
                                    anchors.top: fileIcon.bottom
                                    anchors.topMargin: Theme.space1
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.leftMargin: Theme.space1
                                    anchors.rightMargin: Theme.space1
                                    horizontalAlignment: Text.AlignHCenter
                                    text: modelData.name ? String(modelData.name) : ""
                                    color: Theme.textPrimary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontCaption
                                    elide: Text.ElideRight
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
                        if (content.scrollBy(root.wheelDelta(wheel)))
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
