import QtQuick

Rectangle {
    id: root

    property string text: ""
    property bool primary: false
    readonly property bool hovered: mouseArea.containsMouse

    signal clicked()

    implicitWidth: label.implicitWidth + Theme.space3 * 2
    implicitHeight: 30
    radius: Theme.radiusMd
    color: !enabled ? Theme.bgSurfaceActive
         : primary ? (mouseArea.pressed ? Theme.accentPressed : hovered ? Theme.accentHover : Theme.accent)
         : (mouseArea.pressed ? Theme.borderStrong : hovered ? Theme.bgSurfaceHover : Theme.bgSurfaceActive)
    border.width: activeFocus ? 2 : primary ? 0 : 1
    border.color: activeFocus ? Theme.focusRing : Theme.borderSubtle
    activeFocusOnTab: true

    Keys.onSpacePressed: if (root.enabled) root.clicked()
    Keys.onReturnPressed: if (root.enabled) root.clicked()

    Text {
        id: label
        anchors.centerIn: parent
        text: root.text
        color: !root.enabled ? Theme.textDisabled : root.primary ? Theme.textOnAccent : Theme.textPrimary
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontBody
        font.weight: Theme.fontWeightMedium
    }

    MouseArea {
        id: mouseArea
        anchors.fill: parent
        hoverEnabled: true
        enabled: root.enabled
        cursorShape: Qt.PointingHandCursor
        onClicked: {
            root.forceActiveFocus()
            root.clicked()
        }
    }
}
