import QtQuick
import TeakDesk

Item {
    id: root

    property string pluginName: ""
    property bool titleBarVisible: false
    property url iconSource: ""
    // 由 DesktopItem 注入的过滤后真实文件条目：[{ name, iconSource }]
    property var entries: []

    // 文件夹双态：紧凑图标态（96×96）复用通用占位卡片且无标题栏；
    // 任一方向拉大超过 96px 后宿主显示标题栏，本组件切换为真实文件条目网格
    readonly property int cardWidth: Theme.space6 + Theme.space5 + Theme.space1
    readonly property int cardHeight: Theme.space6 + Theme.space5 + Theme.space1

    PluginPlaceholder {
        anchors.fill: parent
        visible: !root.titleBarVisible
        pluginName: root.pluginName
        titleBarVisible: root.titleBarVisible
        iconSource: root.iconSource
    }

    // 列表态按需创建：紧凑态不实例化条目图元，避免大量条目常驻内存
    Loader {
        anchors.fill: parent
        anchors.margins: Theme.space2
        visible: root.titleBarVisible
        active: root.titleBarVisible

        sourceComponent: Component {
            Item {
                clip: true

                // Flow 自动换行排列真实文件条目，裁剪超出区域避免溢出组件
                Flow {
                    anchors.fill: parent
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

                Text {
                    anchors.centerIn: parent
                    width: Math.max(0, parent.width - Theme.space2 * 2)
                    visible: !root.entries || root.entries.length === 0
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: qsTr("No matching files")
                    color: Theme.textDisabled
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontCaption
                }
            }
        }
    }
}
