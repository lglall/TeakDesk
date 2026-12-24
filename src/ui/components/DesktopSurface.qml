import QtQuick

Rectangle {
    id: root

    color: Theme.bgSurface
    radius: Theme.radiusLg
    border.width: 1
    border.color: Theme.borderSubtle
    clip: true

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

                property int rowIndex: index
                property string itemPluginName: model.pluginName
                property real itemPosX: model.posX
                property real itemPosY: model.posY
                property real itemW: model.itemWidth
                property real itemH: model.itemHeight
                property bool itemResizable: model.resizable
                property bool itemCollapsed: model.collapsed
                property url itemWidgetSource: model.widgetSource
                property var itemChildItems: model.children
                property Item surfaceItem: canvas

                z: canvas.raisedItem === itemLoader.item ? 2 : 0
                sourceComponent: model.isContainer ? containerComponent : widgetComponent

                Component {
                    id: widgetComponent

                    DesktopItem {
                        surface: itemLoader.surfaceItem
                        itemIndex: itemLoader.rowIndex
                        pluginName: itemLoader.itemPluginName
                        itemX: itemLoader.itemPosX
                        itemY: itemLoader.itemPosY
                        itemWidth: itemLoader.itemW
                        itemHeight: itemLoader.itemH
                        resizable: itemLoader.itemResizable
                        collapsed: itemLoader.itemCollapsed
                        widgetSource: itemLoader.itemWidgetSource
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
