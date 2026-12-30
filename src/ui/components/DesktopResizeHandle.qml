import QtQuick

MouseArea {
    id: root

    property Item ownerItem
    property string handle

    hoverEnabled: true
    preventStealing: true
    visible: ownerItem ? (ownerItem.resizable && !ownerItem.collapsed) : false
    enabled: visible
    acceptedButtons: Qt.LeftButton | Qt.RightButton
    property bool leftPressed: false

    onPressed: function(mouse) {
        if (mouse.button !== Qt.LeftButton) {
            leftPressed = false
            return
        }
        leftPressed = true
        if (!ownerItem || !ownerItem.surface)
            return
        ownerItem.beginResize(handle, mapToItem(ownerItem.surface, mouse.x, mouse.y))
    }

    onPositionChanged: function(mouse) {
        if (!leftPressed || !pressed || !ownerItem || !ownerItem.surface)
            return
        ownerItem.updateResize(mapToItem(ownerItem.surface, mouse.x, mouse.y))
    }

    onReleased: function(mouse) {
        if (mouse.button !== Qt.LeftButton || !leftPressed)
            return
        leftPressed = false
        if (ownerItem)
            ownerItem.endResize()
    }

    onCanceled: {
        if (!leftPressed)
            return
        leftPressed = false
        if (ownerItem)
            ownerItem.endResize()
    }
}
