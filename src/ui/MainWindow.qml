import QtQuick

BaseWindow {
    id: window

    title: "TeakDesk"
    iconSource: "qrc:/assets/icons/app_32.png"
    // 主窗口启动前保持隐藏，由 WindowManager 按主显示器工作区贴合几何并显示；
    // 位于桌面底层覆盖原桌面壁纸与图标，不受系统"显示桌面"影响的能力由 C++ 平台层 DesktopLayer
    // 提供。Windows 下不设 WindowStaysOnBottomHint：Qt 会强制 HWND_BOTTOM 把窗口压到桌面窗口之下，
    // 且无法在显示桌面时跟随 explorer 提升的桌面窗口；Windows 的 Z 序策略由平台层实现。
    // 其它平台保留该标志作为降级兜底；无标题栏且不可移动缩放
    visible: false
    resizable: false
    flags: Qt.Window | Qt.FramelessWindowHint
           | (Qt.platform.os === "windows" ? 0 : Qt.WindowStaysOnBottomHint)
    // 主窗口无应用标题栏与品牌区：整窗作为插件容器面板，空白区双击隐藏到托盘；
    // 隐藏后双击系统桌面空白区域恢复显示，退出由托盘与系统窗口事件负责
    showTitleBar: false
    // 主窗口不绘制 1px 外框，避免背景图片/材质边缘被线条覆盖
    showBorder: false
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
