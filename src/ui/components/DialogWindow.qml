import QtQuick
import QtQuick.Layouts

// 设置类对话框共享窗口壳：固定 560×560 紧凑方形、不可缩放，统一内容边距、标题栏关闭与 Esc 关闭；
// 关闭后的销毁与资源释放由具体对话框在 onWindowClosing 中通知 WindowManager 处理
BaseWindow {
    id: root

    property alias spacing: contentLayout.spacing
    default property alias content: contentLayout.data

    width: 560
    height: 560
    minimumWidth: 560
    minimumHeight: 560
    maximumWidth: 560
    maximumHeight: 560
    resizable: false

    onTitleBarCloseRequested: root.close()

    ColumnLayout {
        id: contentLayout
        anchors.fill: parent
        anchors.leftMargin: Theme.space5
        anchors.rightMargin: Theme.space5
        anchors.topMargin: root.titleBarHeight + Theme.space3
        anchors.bottomMargin: Theme.space4
        spacing: Theme.space3
    }

    Shortcut {
        sequences: [StandardKey.Cancel]
        onActivated: root.close()
    }
}
