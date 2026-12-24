import QtQuick
import QtQuick.Layouts

BaseWindow {
    id: window

    width: 960
    height: 640
    minimumWidth: 720
    minimumHeight: 480
    title: "TeakDesk"
    iconSource: "qrc:/assets/icons/app_32.png"
    showMinimizeButton: true
    backgroundImage: AppSettings.backgroundImageUrl

    onMinimizeRequested: WindowManager.minimizeMain()
    onTitleBarCloseRequested: WindowManager.hideMain()
    onWindowClosing: function(close) {
        close.accepted = false
        WindowManager.hideMain()
    }

    // 内容区：品牌区 + 桌面布局区
    ColumnLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.leftMargin: Theme.space5
        anchors.rightMargin: Theme.space5
        anchors.topMargin: window.titleBarHeight + Theme.space4
        anchors.bottomMargin: Theme.space5
        spacing: Theme.space4

        ColumnLayout {
            Layout.fillWidth: true
            spacing: Theme.space1

            Text {
                text: "TeakDesk"
                color: Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontHeading
                font.weight: Theme.fontWeightSemiBold
            }

            Text {
                text: qsTr("Your productivity workspace.")
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBody
            }
        }

        DesktopSurface {
            Layout.fillWidth: true
            Layout.fillHeight: true
        }
    }
}
