import QtQuick

BaseWindow {
    id: window

    width: 960
    height: 640
    minimumWidth: 720
    minimumHeight: 480
    title: "TeakDesk"
    iconSource: "qrc:/assets/icons/app_32.png"
    // 主窗口无应用标题栏与品牌区：整窗作为插件容器面板，隐藏/退出由托盘与系统窗口事件负责
    showTitleBar: false
    backgroundImage: AppSettings.backgroundImageUrl

    onWindowClosing: function(close) {
        close.accepted = false
        WindowManager.hideMain()
    }

    // 透明桌面布局面板四边铺满整个窗口，背景图片/材质/颜色与可选特效透过空白区域可见
    DesktopSurface {
        id: surface
        anchors.fill: parent
    }

    // 接收资源管理器等外部来源的文件拖放：此处只转发 URL 与落点，类型判定与定位避让由 C++ 处理
    DropArea {
        id: externalDrop
        anchors.fill: parent
        onDropped: function(drop) {
            if (drop.hasUrls)
                surface.handleExternalDrop(drop.urls, externalDrop, drop.x, drop.y)
        }
    }
}
