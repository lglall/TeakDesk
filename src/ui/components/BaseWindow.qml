import QtQuick

Window {
    id: root

    property bool showTitleBar: true
    property bool showMinimizeButton: false
    property bool resizable: true
    // 是否绘制窗口 1px 外框：主窗口关闭，设置/市场弹窗保持默认
    property bool showBorder: true
    property string iconSource: ""
    property url backgroundImage: ""
    // 由 WindowManager 在系统移动/缩放期间置 true，驱动特效暂停
    property bool windowMoving: false

    // 主窗口隐藏标题栏（showTitleBar=false）时不占标题栏高度，内容可从窗口顶部铺满
    readonly property real titleBarHeight: root.showTitleBar ? titleBar.height : 0

    signal minimizeRequested()
    signal titleBarCloseRequested()
    signal windowClosing(var close)

    // 系统移动/缩放在 Windows 上为阻塞式模态循环，进入前先置 windowMoving 暂停特效；
    // 原生毛玻璃保持开启，拖动/缩放期间仍有真实模糊，返回后由 WindowManager 去抖恢复特效
    function startWindowMove() {
        WindowManager.beginWindowMove(root)
        root.startSystemMove()
        WindowManager.endWindowMove(root)
    }

    function startResize(edges) {
        WindowManager.beginWindowMove(root)
        root.startSystemResize(edges)
        WindowManager.endWindowMove(root)
    }

    // 共享无边框窗口壳：负责材质背景、可选特效层、自绘标题栏与窗口缩放热区，
    // 具体窗口通过属性/信号定制标题、最小化按钮与关闭行为
    visible: true
    flags: Qt.Window | Qt.FramelessWindowHint
    color: "transparent"

    onClosing: function(close) {
        root.windowClosing(close)
    }

    GlassSurface {
        anchors.fill: parent
        backgroundImage: root.backgroundImage
        showBorder: root.showBorder
    }

    // 可选装饰特效层：位于内容之上、标题栏与缩放热区之下
    EffectLayer {
        anchors.fill: parent
        effect: AppSettings.effect
        hostMoving: root.windowMoving
        z: 4
    }

    AppTitleBar {
        id: titleBar
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: 40
        visible: root.showTitleBar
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
            onPressed: root.startResize(Qt.TopEdge)
        }

        MouseArea {
            x: 0
            y: parent.height - Theme.resizeEdge
            width: parent.width - Theme.resizeCorner
            height: Theme.resizeEdge
            cursorShape: Qt.SizeVerCursor
            onPressed: root.startResize(Qt.BottomEdge)
        }

        MouseArea {
            x: 0
            y: 0
            width: Theme.resizeEdge
            height: parent.height - Theme.resizeCorner
            cursorShape: Qt.SizeHorCursor
            onPressed: root.startResize(Qt.LeftEdge)
        }

        MouseArea {
            x: parent.width - Theme.resizeEdge
            y: 0
            width: Theme.resizeEdge
            height: parent.height - Theme.resizeCorner
            cursorShape: Qt.SizeHorCursor
            onPressed: root.startResize(Qt.RightEdge)
        }

        MouseArea {
            x: 0
            y: 0
            width: Theme.resizeCorner
            height: Theme.resizeCorner
            cursorShape: Qt.SizeFDiagCursor
            onPressed: root.startResize(Qt.TopEdge | Qt.LeftEdge)
        }

        MouseArea {
            x: parent.width - Theme.resizeCorner
            y: 0
            width: Theme.resizeCorner
            height: Theme.resizeCorner
            cursorShape: Qt.SizeBDiagCursor
            onPressed: root.startResize(Qt.TopEdge | Qt.RightEdge)
        }

        MouseArea {
            x: 0
            y: parent.height - Theme.resizeCorner
            width: Theme.resizeCorner
            height: Theme.resizeCorner
            cursorShape: Qt.SizeBDiagCursor
            onPressed: root.startResize(Qt.BottomEdge | Qt.LeftEdge)
        }

        MouseArea {
            x: parent.width - Theme.resizeCorner
            y: parent.height - Theme.resizeCorner
            width: Theme.resizeCorner
            height: Theme.resizeCorner
            cursorShape: Qt.SizeFDiagCursor
            onPressed: root.startResize(Qt.BottomEdge | Qt.RightEdge)
        }
    }
}
