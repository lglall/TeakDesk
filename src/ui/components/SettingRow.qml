import QtQuick
import QtQuick.Layouts

RowLayout {
    id: root

    property string title: ""
    property string description: ""
    default property alias control: controlArea.data

    spacing: Theme.space4

    ColumnLayout {
        Layout.fillWidth: true
        Layout.alignment: Qt.AlignVCenter
        spacing: Theme.space1

        Text {
            Layout.fillWidth: true
            text: root.title
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            font.weight: Theme.fontWeightMedium
            wrapMode: Text.WordWrap
        }

        Text {
            Layout.fillWidth: true
            visible: root.description !== ""
            text: root.description
            color: Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontCaption
            wrapMode: Text.WordWrap
        }
    }

    RowLayout {
        id: controlArea
        Layout.alignment: Qt.AlignVCenter
        spacing: 0
    }
}
