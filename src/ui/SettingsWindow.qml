import QtQuick
import QtQuick.Layouts

Window {
    id: window

    width: 520
    height: 440
    minimumWidth: 520
    minimumHeight: 440
    maximumWidth: 520
    maximumHeight: 440
    visible: true
    title: qsTr("Settings")
    flags: Qt.Window | Qt.FramelessWindowHint
    color: "transparent"

    onClosing: function(close) {
        close.accepted = true
        WindowManager.settingsClosed(window)
    }

    GlassSurface {
        anchors.fill: parent
        windowActive: window.active
        windowVisible: window.visible
    }

    AppTitleBar {
        id: titleBar
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: 40
        title: qsTr("Settings")
        showMinimizeButton: false
        windowRef: window
        z: 5
        onCloseClicked: window.close()
    }

    ColumnLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: titleBar.bottom
        anchors.bottom: parent.bottom
        anchors.leftMargin: Theme.space4
        anchors.rightMargin: Theme.space4
        anchors.topMargin: Theme.space2
        anchors.bottomMargin: Theme.space4
        spacing: Theme.space5

        // 分组：外观
        ColumnLayout {
            Layout.fillWidth: true
            spacing: Theme.space2

            Text {
                text: qsTr("Appearance")
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontCaption
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: appearanceRows.implicitHeight + Theme.space4 * 2
                color: Theme.bgSurface
                radius: Theme.radiusLg
                border.color: Theme.borderSubtle
                border.width: 1

                ColumnLayout {
                    id: appearanceRows
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.leftMargin: Theme.space4
                    anchors.rightMargin: Theme.space4
                    spacing: Theme.space3

                    SettingRow {
                        Layout.fillWidth: true
                        Layout.minimumHeight: 44
                        title: qsTr("Theme mode")

                        SegmentedControl {
                            options: [
                                { text: qsTr("System"), value: "system" },
                                { text: qsTr("Light"), value: "light" },
                                { text: qsTr("Dark"), value: "dark" }
                            ]
                            currentValue: AppSettings.themeMode
                            onActivated: function(value) { AppSettings.themeMode = value }
                        }
                    }

                    SettingRow {
                        Layout.fillWidth: true
                        Layout.minimumHeight: 44
                        title: qsTr("Material")
                        description: MaterialBackend.degraded
                            ? qsTr("Background blur is unavailable on this system; a fallback appearance is used.")
                            : ""

                        SegmentedControl {
                            options: [
                                { text: qsTr("Solid"), value: "solid" },
                                { text: qsTr("Transparent"), value: "transparent" },
                                { text: qsTr("Frosted"), value: "frosted" },
                                { text: qsTr("Liquid glass"), value: "liquidGlass" }
                            ]
                            currentValue: AppSettings.material
                            onActivated: function(value) { AppSettings.material = value }
                        }
                    }
                }
            }
        }

        // 分组：语言
        ColumnLayout {
            Layout.fillWidth: true
            spacing: Theme.space2

            Text {
                text: qsTr("Language")
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontCaption
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: languageRow.implicitHeight + Theme.space4 * 2
                color: Theme.bgSurface
                radius: Theme.radiusLg
                border.color: Theme.borderSubtle
                border.width: 1

                SettingRow {
                    id: languageRow
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.leftMargin: Theme.space4
                    anchors.rightMargin: Theme.space4
                    title: qsTr("Language")

                    SegmentedControl {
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
            }
        }

        Item {
            Layout.fillHeight: true
        }
    }

    Shortcut {
        sequences: [StandardKey.Cancel]
        onActivated: window.close()
    }
}
