import QtQuick
import QtQuick.Controls.Basic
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
