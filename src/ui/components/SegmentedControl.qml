import QtQuick

Rectangle {
    id: root

    property var options: []
    property string currentValue: ""
    signal activated(string value)

    readonly property int currentIndex: {
        for (let i = 0; i < options.length; ++i) {
            if (options[i].value === currentValue)
                return i
        }
        return -1
    }

    implicitHeight: 32
    implicitWidth: track.childrenRect.width + 4
    radius: Theme.radiusMd
    color: Theme.bgSurfaceActive
    activeFocusOnTab: true
    border.width: activeFocus ? 2 : 0
    border.color: Theme.focusRing

    function selectIndex(index) {
        if (index < 0 || index >= options.length)
            return
        const value = options[index].value
        if (value !== currentValue)
            activated(value)
    }

    Keys.onLeftPressed: root.selectIndex(root.currentIndex - 1)
    Keys.onRightPressed: root.selectIndex(root.currentIndex + 1)

    Row {
        id: track
        anchors.centerIn: parent

        Repeater {
            model: root.options

            delegate: Rectangle {
                id: segment

                required property var modelData
                required property int index
                readonly property bool selected: modelData.value === root.currentValue
                readonly property bool hovered: segmentMouse.containsMouse

                width: label.implicitWidth + Theme.space3 * 2
                height: 28
                radius: Theme.radiusSm
                color: selected ? (segmentMouse.pressed ? Theme.accentPressed
                                 : hovered ? Theme.accentHover : Theme.accent)
                     : hovered ? Theme.bgSurfaceHover
                     : "transparent"

                Text {
                    id: label
                    anchors.centerIn: parent
                    text: segment.modelData.text
                    color: segment.selected ? Theme.textOnAccent : Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                    font.weight: segment.selected ? Theme.fontWeightSemiBold : Theme.fontWeightRegular
                }

                MouseArea {
                    id: segmentMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        root.forceActiveFocus()
                        root.selectIndex(segment.index)
                    }
                }
            }
        }
    }
}
