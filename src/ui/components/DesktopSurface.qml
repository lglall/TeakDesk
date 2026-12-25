import QtQuick

Rectangle {
    id: root

    color: Theme.bgSurface
    radius: Theme.radiusLg
    border.width: 1
    border.color: Theme.borderSubtle
    clip: true

    // 外部拖入：把窗口层落点换算到画布坐标系后交给 C++ 判定文件/文件夹并创建对应插件
    function handleExternalDrop(urls, sourceItem, dropX, dropY) {
        const point = canvas.mapFromItem(sourceItem, dropX, dropY)
        DesktopLayout.dropUrls(urls, point.x, point.y, canvas.width, canvas.height)
    }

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

    Item {
        id: canvas
        anchors.fill: parent
        anchors.margins: Theme.space2

        // 画布坐标系与 C++ DesktopLayout 的组件坐标一致；raisedItem 记录当前拖动/缩放项用于置顶
        property Item raisedItem: null

        function raiseItem(item) {
            if (item)
                raisedItem = item
        }

        function releaseItem(item) {
            if (item && raisedItem === item)
                raisedItem = null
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
    }
}
