import QtQuick

Item {
    id: root

    property Flickable flickable: null

    readonly property real maxContentY: root.flickable
                                        ? Math.max(0, root.flickable.contentHeight - root.flickable.height)
                                        : 0
    readonly property bool hasOverflow: root.flickable !== null
                                        && root.flickable.height > 0
                                        && root.flickable.contentHeight > root.flickable.height
    readonly property real handleHeight: {
        if (!root.flickable || root.flickable.contentHeight <= 0)
            return Theme.space4
        const ratio = root.flickable.height / root.flickable.contentHeight
        return Math.min(root.height, Math.max(Theme.space4, root.height * ratio))
    }
    readonly property real handleY: {
        const range = Math.max(0, root.height - root.handleHeight)
        if (root.maxContentY <= 0)
            return 0
        const ratio = Math.max(0, Math.min(1, root.flickable.contentY / root.maxContentY))
        return ratio * range
    }
    readonly property bool hovered: mouseArea.containsMouse
    readonly property bool pressed: mouseArea.pressed

    implicitWidth: Theme.space2
    visible: root.hasOverflow

    // 轨道宽 space1 居中于 space2 交互区；滑块按 contentY / maxContentY 映射位置，无动画
    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        y: 0
        width: Theme.space1
        height: root.height
        radius: Theme.radiusFull
        color: Theme.borderSubtle
    }

    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        y: root.handleY
        width: Theme.space1
        height: root.handleHeight
        radius: Theme.radiusFull
        color: root.pressed || root.hovered ? Theme.textSecondary : Theme.borderStrong
    }

    MouseArea {
        id: mouseArea
        anchors.fill: parent
        hoverEnabled: true
        preventStealing: true

        property real pressY: 0
        property real pressContentY: 0

        onPressed: function(mouse) {
            pressY = mouse.y
            pressContentY = root.flickable ? root.flickable.contentY : 0
        }

        onPositionChanged: function(mouse) {
            if (!pressed || !root.flickable)
                return
            const range = root.height - root.handleHeight
            if (range <= 0 || root.maxContentY <= 0)
                return
            const next = pressContentY + (mouse.y - pressY) * (root.maxContentY / range)
            root.flickable.contentY = Math.max(0, Math.min(root.maxContentY, next))
        }

        onWheel: function(wheel) {
            if (!root.flickable || root.maxContentY <= 0)
                return
            const delta = wheel.pixelDelta && wheel.pixelDelta.y !== 0
                          ? wheel.pixelDelta.y : wheel.angleDelta.y
            root.flickable.contentY = Math.max(0, Math.min(root.maxContentY,
                                                           root.flickable.contentY - delta))
            wheel.accepted = true
        }
    }
}
