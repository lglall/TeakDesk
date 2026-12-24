import QtQuick

Rectangle {
    id: root

    property bool danger: false
    property bool focusable: true
    readonly property bool hovered: mouseArea.containsMouse
    readonly property color glyphColor: danger && hovered ? Theme.textOnDanger
                                      : hovered ? Theme.textPrimary
                                      : Theme.textSecondary

    default property alias glyph: glyphArea.data
    signal clicked()

    implicitWidth: 28
    implicitHeight: 28
    radius: Theme.radiusSm
    activeFocusOnTab: focusable
    border.width: focusable && activeFocus ? 2 : 0
    border.color: Theme.focusRing
    color: danger && hovered ? Theme.danger
         : hovered ? Theme.bgSurfaceHover
         : "transparent"

    Keys.onSpacePressed: {
        if (root.focusable)
            root.clicked()
    }
    Keys.onReturnPressed: {
        if (root.focusable)
            root.clicked()
    }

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
            if (root.focusable)
                root.forceActiveFocus()
            root.clicked()
        }
    }
}
