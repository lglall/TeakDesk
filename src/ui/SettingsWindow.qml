import QtQuick
import QtQuick.Layouts

Window {
    id: window

    width: 640
    height: 460
    minimumWidth: 640
    minimumHeight: 460
    maximumWidth: 640
    maximumHeight: 460
    visible: true
    title: qsTr("Settings")
    flags: Qt.Window | Qt.FramelessWindowHint
    color: "transparent"

    property string currentSection: "general"

    onClosing: function(close) {
        close.accepted = true
        WindowManager.settingsClosed(window)
    }

    GlassSurface {
        anchors.fill: parent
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

    RowLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: titleBar.bottom
        anchors.bottom: parent.bottom
        spacing: 0

        // 左侧导航
        Rectangle {
            Layout.preferredWidth: Theme.sidebarWidth
            Layout.fillHeight: true
            color: "transparent"

            Rectangle {
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: 1
                color: Theme.borderSubtle
            }

            ColumnLayout {
                anchors.fill: parent
                anchors.leftMargin: Theme.space2
                anchors.rightMargin: Theme.space2
                anchors.topMargin: Theme.space3
                anchors.bottomMargin: Theme.space3
                spacing: Theme.space1

                SidebarItem {
                    Layout.fillWidth: true
                    text: qsTr("General")
                    selected: window.currentSection === "general"
                    onClicked: window.currentSection = "general"
                }

                SidebarItem {
                    Layout.fillWidth: true
                    text: qsTr("Appearance")
                    selected: window.currentSection === "appearance"
                    onClicked: window.currentSection = "appearance"
                }

                Item {
                    Layout.fillHeight: true
                }
            }
        }

        // 右侧内容
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: Theme.space5
            Layout.rightMargin: Theme.space5
            Layout.topMargin: Theme.space4
            Layout.bottomMargin: Theme.space4
            currentIndex: window.currentSection === "general" ? 0 : 1

            GeneralSettingsPage {
            }

            AppearanceSettingsPage {
            }
        }
    }

    EffectLayer {
        anchors.fill: parent
        effect: AppSettings.effect
        z: 4
    }

    Shortcut {
        sequences: [StandardKey.Cancel]
        onActivated: window.close()
    }
}
