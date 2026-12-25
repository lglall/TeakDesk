import QtQuick

Item {
    id: root

    property string title: ""
    property string iconSource: ""
    property bool showMinimizeButton: false
    property var windowRef: null

    signal minimizeClicked()
    signal closeClicked()

    implicitHeight: 40

    // 窗口标题栏：拖动经宿主 BaseWindow.startWindowMove 包裹 startSystemMove，保留原生吸附/DPI 行为
    MouseArea {
        id: dragArea
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton
        onPressed: function(mouse) {
            if (root.windowRef)
                root.windowRef.startWindowMove()
        }
    }

    Row {
        anchors.left: parent.left
        anchors.leftMargin: Theme.space4
        anchors.verticalCenter: parent.verticalCenter
        spacing: Theme.space2

        Image {
            anchors.verticalCenter: parent.verticalCenter
            source: root.iconSource
            sourceSize.width: 32
            sourceSize.height: 32
            width: 16
            height: 16
            smooth: true
            visible: root.iconSource !== ""
        }

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: root.title
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            font.weight: Theme.fontWeightMedium
        }
    }

    Row {
        anchors.right: parent.right
        anchors.rightMargin: Theme.space1
        anchors.verticalCenter: parent.verticalCenter
        spacing: Theme.space1

        IconButton {
            id: minimizeButton
            visible: root.showMinimizeButton
            onClicked: root.minimizeClicked()

            Rectangle {
                anchors.centerIn: parent
                width: 10
                height: 1.5
                color: minimizeButton.glyphColor
            }
        }

        IconButton {
            id: closeButton
            danger: true
            onClicked: root.closeClicked()

            Item {
                anchors.centerIn: parent
                width: 12
                height: 12

                Rectangle {
                    anchors.centerIn: parent
                    width: 12
                    height: 1.5
                    color: closeButton.glyphColor
                    rotation: 45
                }

                Rectangle {
                    anchors.centerIn: parent
                    width: 12
                    height: 1.5
                    color: closeButton.glyphColor
                    rotation: -45
                }
            }
        }
    }
}
