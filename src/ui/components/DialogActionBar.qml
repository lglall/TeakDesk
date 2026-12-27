import QtQuick
import QtQuick.Layouts

// 设置类对话框共享底部操作栏：右对齐“取消”次按钮 + “确定”主按钮；
// 不自行关闭窗口，由使用方决定取消丢弃与确认提交逻辑
RowLayout {
    id: root

    signal cancelRequested()
    signal accepted()

    Layout.alignment: Qt.AlignRight
    spacing: Theme.space2

    TextButton {
        text: qsTr("Cancel")
        onClicked: root.cancelRequested()
    }

    TextButton {
        text: qsTr("OK")
        primary: true
        onClicked: root.accepted()
    }
}
