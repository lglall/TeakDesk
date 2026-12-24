import QtQuick

Window {
    id: root

    property bool showMinimizeButton: false
    property bool resizable: true
    property string iconSource: ""
    property url backgroundImage: ""

    readonly property real titleBarHeight: titleBar.height

    signal minimizeRequested()
    signal titleBarCloseRequested()
    signal windowClosing(var close)

    visible: true
    flags: Qt.Window | Qt.FramelessWindowHint
    color: "transparent"

    onClosing: function(close) {
        root.windowClosing(close)
    }

    GlassSurface {
        anchors.fill: parent
        backgroundImage: root.backgroundImage
    }

    // 可选装饰特效层：位于内容之上、标题栏与缩放热区之下
    EffectLayer {
        anchors.fill: parent
        effect: AppSettings.effect
        z: 4
    }

    AppTitleBar {
        id: titleBar
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: 40
        title: root.title
        iconSource: root.iconSource
        showMinimizeButton: root.showMinimizeButton
        windowRef: root
        z: 5
        onMinimizeClicked: root.minimizeRequested()
        onCloseClicked: root.titleBarCloseRequested()
    }

    // 缩放热区：四边 Theme.resizeEdge，四角 Theme.resizeCorner
    Item {
        anchors.fill: parent
        visible: root.resizable
        z: 10

        MouseArea {
            x: 0
            y: 0
            width: parent.width - Theme.resizeCorner
            height: Theme.resizeEdge
            cursorShape: Qt.SizeVerCursor
            onPressed: root.startSystemResize(Qt.TopEdge)
        }

        MouseArea {
            x: 0
            y: parent.height - Theme.resizeEdge
            width: parent.width - Theme.resizeCorner
            height: Theme.resizeEdge
            cursorShape: Qt.SizeVerCursor
            onPressed: root.startSystemResize(Qt.BottomEdge)
        }

        MouseArea {
            x: 0
            y: 0
            width: Theme.resizeEdge
            height: parent.height - Theme.resizeCorner
            cursorShape: Qt.SizeHorCursor
            onPressed: root.startSystemResize(Qt.LeftEdge)
        }

        MouseArea {
            x: parent.width - Theme.resizeEdge
            y: 0
            width: Theme.resizeEdge
            height: parent.height - Theme.resizeCorner
            cursorShape: Qt.SizeHorCursor
            onPressed: root.startSystemResize(Qt.RightEdge)
        }

        MouseArea {
            x: 0
            y: 0
            width: Theme.resizeCorner
            height: Theme.resizeCorner
            cursorShape: Qt.SizeFDiagCursor
            onPressed: root.startSystemResize(Qt.TopEdge | Qt.LeftEdge)
        }

        MouseArea {
            x: parent.width - Theme.resizeCorner
            y: 0
            width: Theme.resizeCorner
            height: Theme.resizeCorner
            cursorShape: Qt.SizeBDiagCursor
            onPressed: root.startSystemResize(Qt.TopEdge | Qt.RightEdge)
        }

        MouseArea {
            x: 0
            y: parent.height - Theme.resizeCorner
            width: Theme.resizeCorner
            height: Theme.resizeCorner
            cursorShape: Qt.SizeBDiagCursor
            onPressed: root.startSystemResize(Qt.BottomEdge | Qt.LeftEdge)
        }

        MouseArea {
            x: parent.width - Theme.resizeCorner
            y: parent.height - Theme.resizeCorner
            width: Theme.resizeCorner
            height: Theme.resizeCorner
            cursorShape: Qt.SizeFDiagCursor
            onPressed: root.startSystemResize(Qt.BottomEdge | Qt.RightEdge)
        }
    }
}
