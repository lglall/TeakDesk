import QtQuick

Item {
    id: root

    property string pluginName: ""

    Item {
        anchors.centerIn: parent
        width: Math.max(0, root.width - Theme.space3 * 2)
        height: Theme.space6 + Theme.space2 + label.implicitHeight

        Rectangle {
            id: glyph
            anchors.top: parent.top
            anchors.horizontalCenter: parent.horizontalCenter
            width: Theme.space6
            height: Theme.space6
            radius: Theme.radiusSm
            color: Theme.bgSurface
            border.width: 1
            border.color: Theme.borderStrong
        }

        Text {
            id: label
            anchors.top: glyph.bottom
            anchors.topMargin: Theme.space2
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: root.pluginName
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontCaption
            font.weight: Theme.fontWeightMedium
            elide: Text.ElideRight
        }
    }
}
