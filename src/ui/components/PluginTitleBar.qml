import QtQuick

Item {
    id: root

    property string title: ""
    property bool collapsed: false

    signal settingsClicked()
    signal collapseClicked()

    implicitHeight: Theme.pluginHeader

    Text {
        anchors.centerIn: parent
        width: Math.max(0, root.width - (actions.width + Theme.space1) * 2)
        horizontalAlignment: Text.AlignHCenter
        text: root.title
        color: Theme.textSecondary
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontCaption
        font.weight: Theme.fontWeightMedium
        elide: Text.ElideRight
    }

    Row {
        id: actions
        anchors.right: parent.right
        anchors.rightMargin: Theme.space1
        anchors.verticalCenter: parent.verticalCenter
        spacing: Theme.space1

        IconButton {
            id: settingsButton

            width: Theme.pluginHeader - 8
            height: Theme.pluginHeader - 8
            focusable: false
            onClicked: root.settingsClicked()

            Item {
                anchors.centerIn: parent
                width: 12
                height: 12

                Rectangle {
                    x: 0
                    y: 1.5
                    width: 12
                    height: 1.5
                    color: settingsButton.glyphColor
                }

                Rectangle {
                    x: 0
                    y: 5.25
                    width: 12
                    height: 1.5
                    color: settingsButton.glyphColor
                }

                Rectangle {
                    x: 0
                    y: 9
                    width: 12
                    height: 1.5
                    color: settingsButton.glyphColor
                }

                Rectangle {
                    x: 3.5
                    y: 0
                    width: 3
                    height: 3
                    radius: 1.5
                    color: settingsButton.glyphColor
                }

                Rectangle {
                    x: 7
                    y: 4.5
                    width: 3
                    height: 3
                    radius: 1.5
                    color: settingsButton.glyphColor
                }

                Rectangle {
                    x: 2
                    y: 8.25
                    width: 3
                    height: 3
                    radius: 1.5
                    color: settingsButton.glyphColor
                }
            }
        }

        IconButton {
            id: collapseButton

            width: Theme.pluginHeader - 8
            height: Theme.pluginHeader - 8
            focusable: false
            onClicked: root.collapseClicked()

            Item {
                anchors.centerIn: parent
                width: 10
                height: 10
                rotation: root.collapsed ? 0 : 180

                Rectangle {
                    x: -0.25
                    y: 4.25
                    width: 6.5
                    height: 1.5
                    radius: 0.75
                    color: collapseButton.glyphColor
                    rotation: 45
                }

                Rectangle {
                    x: 3.75
                    y: 4.25
                    width: 6.5
                    height: 1.5
                    radius: 0.75
                    color: collapseButton.glyphColor
                    rotation: -45
                }
            }
        }
    }
}
