import QtQuick
import QtQuick.Layouts

Window {
    id: window

    width: 960
    height: 640
    minimumWidth: 720
    minimumHeight: 480
    visible: true
    title: "TeakDesk"
    flags: Qt.Window | Qt.FramelessWindowHint
    color: "transparent"

    onClosing: function(close) {
        close.accepted = false
        WindowManager.hideMain()
    }

    GlassSurface {
        anchors.fill: parent
        backgroundImage: AppSettings.backgroundImageUrl
    }

    // 内容区（占位壳）
    ColumnLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: titleBar.bottom
        anchors.bottom: parent.bottom
        anchors.leftMargin: Theme.space5
        anchors.rightMargin: Theme.space5
        anchors.topMargin: Theme.space4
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

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: Theme.bgSurface
            radius: Theme.radiusLg
            border.color: Theme.borderSubtle
            border.width: 1

            Text {
                anchors.centerIn: parent
                text: qsTr("Feature modules will appear here.")
                color: Theme.textDisabled
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBody
            }
        }
    }

    // 可选装饰特效层：位于内容之上、标题栏与缩放热区之下
    EffectLayer {
        anchors.fill: parent
        effect: AppSettings.effect
        z: 4
    }

    AppTitleBar {
        id: titleBar
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: 40
        title: "TeakDesk"
        iconSource: "qrc:/assets/icons/app_32.png"
        showMinimizeButton: true
        windowRef: window
        z: 5
        onMinimizeClicked: WindowManager.minimizeMain()
        onCloseClicked: WindowManager.hideMain()
    }

    // 缩放热区：四边 6px，四角 12x12
    Item {
        anchors.fill: parent
        z: 10

        MouseArea {
            x: 0
            y: 0
            width: parent.width - 12
            height: 6
            cursorShape: Qt.SizeVerCursor
            onPressed: window.startSystemResize(Qt.TopEdge)
        }

        MouseArea {
            x: 0
            y: parent.height - 6
            width: parent.width - 12
            height: 6
            cursorShape: Qt.SizeVerCursor
            onPressed: window.startSystemResize(Qt.BottomEdge)
        }

        MouseArea {
            x: 0
            y: 0
            width: 6
            height: parent.height - 12
            cursorShape: Qt.SizeHorCursor
            onPressed: window.startSystemResize(Qt.LeftEdge)
        }

        MouseArea {
            x: parent.width - 6
            y: 0
            width: 6
            height: parent.height - 12
            cursorShape: Qt.SizeHorCursor
            onPressed: window.startSystemResize(Qt.RightEdge)
        }

        MouseArea {
            x: 0
            y: 0
            width: 12
            height: 12
            cursorShape: Qt.SizeFDiagCursor
            onPressed: window.startSystemResize(Qt.TopEdge | Qt.LeftEdge)
        }

        MouseArea {
            x: parent.width - 12
            y: 0
            width: 12
            height: 12
            cursorShape: Qt.SizeBDiagCursor
            onPressed: window.startSystemResize(Qt.TopEdge | Qt.RightEdge)
        }

        MouseArea {
            x: 0
            y: parent.height - 12
            width: 12
            height: 12
            cursorShape: Qt.SizeBDiagCursor
            onPressed: window.startSystemResize(Qt.BottomEdge | Qt.LeftEdge)
        }

        MouseArea {
            x: parent.width - 12
            y: parent.height - 12
            width: 12
            height: 12
            cursorShape: Qt.SizeFDiagCursor
            onPressed: window.startSystemResize(Qt.BottomEdge | Qt.RightEdge)
        }
    }
}
