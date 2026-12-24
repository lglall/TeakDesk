import QtQuick

MouseArea {
    id: root

    property Item ownerItem
    property string handle

    hoverEnabled: true
    preventStealing: true
    visible: ownerItem ? (ownerItem.resizable && !ownerItem.collapsed) : false
    enabled: visible

    onPressed: function(mouse) {
        if (!ownerItem || !ownerItem.surface)
            return
        ownerItem.beginResize(handle, mapToItem(ownerItem.surface, mouse.x, mouse.y))
    }

    onPositionChanged: function(mouse) {
        if (!pressed || !ownerItem || !ownerItem.surface)
            return
        ownerItem.updateResize(mapToItem(ownerItem.surface, mouse.x, mouse.y))
    }

    onReleased: if (ownerItem) ownerItem.endResize()
    onCanceled: if (ownerItem) ownerItem.endResize()
}
