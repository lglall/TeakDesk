import QtQuick

Rectangle {
    id: root

    property bool danger: false
    readonly property bool hovered: mouseArea.containsMouse
    readonly property color glyphColor: danger && hovered ? Theme.textOnDanger
                                      : hovered ? Theme.textPrimary
                                      : Theme.textSecondary

    default property alias glyph: glyphArea.data
    signal clicked()

    implicitWidth: 28
    implicitHeight: 28
    radius: Theme.radiusSm
    activeFocusOnTab: true
    border.width: activeFocus ? 2 : 0
    border.color: Theme.focusRing
    color: danger && hovered ? Theme.danger
         : hovered ? Theme.bgSurfaceHover
         : "transparent"

    Keys.onSpacePressed: root.clicked()
    Keys.onReturnPressed: root.clicked()

    Item {
        id: glyphArea
        anchors.centerIn: parent
        width: 16
        height: 16
    }

    MouseArea {
        id: mouseArea
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: {
            root.forceActiveFocus()
            root.clicked()
        }
    }
}
