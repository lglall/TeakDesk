import QtQuick
import QtQuick.Layouts

BaseWindow {
    id: window

    width: 480
    height: 560
    minimumWidth: 480
    minimumHeight: 560
    maximumWidth: 480
    maximumHeight: 560
    title: qsTr("Plugin Market")
    iconSource: "qrc:/assets/icons/app_32.png"
    resizable: false

    onTitleBarCloseRequested: window.close()
    onWindowClosing: function(close) {
        close.accepted = true
        WindowManager.pluginMarketClosed(window)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.space5
        anchors.rightMargin: Theme.space5
        anchors.topMargin: window.titleBarHeight + Theme.space4
        anchors.bottomMargin: Theme.space5
        spacing: Theme.space4

        Text {
            Layout.fillWidth: true
            text: qsTr("Choose a plugin to add to your main window.")
            color: Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            wrapMode: Text.WordWrap
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: Theme.bgSurface
            radius: Theme.radiusLg
            border.width: 1
            border.color: Theme.borderSubtle

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: Theme.space4
                spacing: Theme.space3

                Repeater {
                    model: DesktopLayout.availablePlugins

                    delegate: Rectangle {
                        id: entry

                        property var plugin: modelData

                        Layout.fillWidth: true
                        implicitHeight: entryRow.implicitHeight + Theme.space3 * 2
                        color: Theme.bgSurfaceActive
                        radius: Theme.radiusMd
                        border.width: 1
                        border.color: Theme.borderSubtle

                        RowLayout {
                            id: entryRow
                            anchors.fill: parent
                            anchors.margins: Theme.space3
                            spacing: Theme.space3

                            Rectangle {
                                Layout.preferredWidth: Theme.space6
                                Layout.preferredHeight: Theme.space6
                                Layout.alignment: Qt.AlignVCenter
                                radius: Theme.radiusSm
                                color: Theme.bgSurface
                                border.width: 1
                                border.color: Theme.borderStrong
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: Theme.space1

                                Text {
                                    Layout.fillWidth: true
                                    text: entry.plugin.name
                                    color: Theme.textPrimary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontSubtitle
                                    font.weight: Theme.fontWeightMedium
                                    elide: Text.ElideRight
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: entry.plugin.description
                                    color: Theme.textSecondary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontCaption
                                    wrapMode: Text.WordWrap
                                }
                            }

                            TextButton {
                                Layout.alignment: Qt.AlignVCenter
                                text: qsTr("Add")
                                primary: true
                                onClicked: {
                                    // 市场仅展示时钟/天气：直接添加并关闭市场
                                    DesktopLayout.addPlugin(entry.plugin.pluginId)
                                    WindowManager.showMain()
                                    window.close()
                                }
                            }
                        }
                    }
                }

                Item {
                    Layout.fillHeight: true
                }
            }
        }
    }

    Shortcut {
        sequences: [StandardKey.Cancel]
        onActivated: window.close()
    }
}
