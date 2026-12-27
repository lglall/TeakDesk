import QtQuick
import QtQuick.Layouts

ColumnLayout {
    id: root

    spacing: Theme.space4

    Text {
        text: qsTr("General")
        color: Theme.textPrimary
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontTitle
        font.weight: Theme.fontWeightSemiBold
    }

    Rectangle {
        Layout.fillWidth: true
        implicitHeight: rows.implicitHeight + Theme.space4 * 2
        color: Theme.bgSurface
        radius: Theme.radiusLg
        border.color: Theme.borderSubtle
        border.width: 1

        ColumnLayout {
            id: rows
            anchors.fill: parent
            anchors.margins: Theme.space4
            spacing: Theme.space3

            SettingRow {
                Layout.fillWidth: true
                Layout.minimumHeight: 44
                title: qsTr("Interface language")

                Dropdown {
                    options: [
                        { text: qsTr("System"), value: "system" },
                        // 语言名称使用各语言母语写法，不参与翻译
                        { text: "中文", value: "zh_CN" },
                        { text: "English", value: "en" }
                    ]
                    currentValue: AppSettings.language
                    onActivated: function(value) { AppSettings.language = value }
                }
            }

            SettingRow {
                Layout.fillWidth: true
                Layout.minimumHeight: 44
                title: qsTr("Launch at startup")

                ToggleSwitch {
                    checked: AppSettings.autoStart
                    onToggled: function(value) { AppSettings.autoStart = value }
                }
            }

            SettingRow {
                Layout.fillWidth: true
                Layout.minimumHeight: 44
                title: qsTr("Data directory")
                description: qsTr("Stores files dragged out of folders in its desktop subfolder.")

                RowLayout {
                    spacing: Theme.space2

                    // 路径可能较长，固定最大宽度并中部省略，避免撑开设置窗口布局
                    Text {
                        Layout.maximumWidth: Theme.space6 * 3
                        Layout.alignment: Qt.AlignVCenter
                        text: AppSettings.dataDirectory
                        elide: Text.ElideMiddle
                        color: Theme.textSecondary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontCaption
                    }

                    TextButton {
                        text: qsTr("Choose…")
                        primary: true
                        onClicked: WindowManager.chooseDataDirectory()
                    }

                    TextButton {
                        text: qsTr("Reset")
                        visible: AppSettings.dataDirectory !== AppSettings.defaultDataDirectory
                        onClicked: AppSettings.dataDirectory = AppSettings.defaultDataDirectory
                    }
                }
            }
        }
    }

    Item {
        Layout.fillHeight: true
    }

    Text {
        text: qsTr("More options are on the way.")
        color: Theme.textDisabled
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontCaption
    }
}
