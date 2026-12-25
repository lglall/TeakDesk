import QtQuick
import QtQuick.Layouts

BaseWindow {
    id: window

    width: 560
    height: 380
    minimumWidth: 560
    minimumHeight: 380
    maximumWidth: 560
    maximumHeight: 380
    title: qsTr("Folder Settings")
    resizable: false

    property string errorText: ""
    // 两个输入框统一宽度；浏览按钮固定宽度，过滤类型输入框与上方整行（输入框+间距+浏览按钮）等宽对齐
    readonly property real inputWidth: 250
    readonly property real browseWidth: 84
    readonly property real controlWidth: inputWidth + Theme.space2 + browseWidth

    // 回填当前文件夹设置（文件目录与过滤类型）；取消/关闭不写盘
    function loadSettings() {
        const data = DesktopLayout.folderSettingsData(WindowManager.folderSettingsRow,
                                                       WindowManager.folderSettingsChildIndex)
        pathInput.text = data.path ? String(data.path) : ""
        extensionsInput.text = data.extensions ? String(data.extensions) : ""
        window.errorText = ""
    }

    function browse() {
        const chosen = WindowManager.chooseFolder(pathInput.text)
        if (chosen && chosen.length > 0) {
            pathInput.text = chosen
            window.errorText = ""
        }
    }

    function submit() {
        const result = DesktopLayout.applyFolderSettings(WindowManager.folderSettingsRow,
                                                          WindowManager.folderSettingsChildIndex, {
                                                              "path": pathInput.text,
                                                              "extensions": extensionsInput.text
                                                          })
        if (!result.ok) {
            window.errorText = result.error ? String(result.error) : ""
            return
        }
        window.errorText = ""
        window.close()
    }

    Component.onCompleted: loadSettings()
    onTitleBarCloseRequested: window.close()
    onWindowClosing: function(close) {
        close.accepted = true
        WindowManager.folderSettingsClosed(window)
    }

    Connections {
        target: WindowManager
        function onFolderSettingsTargetChanged() {
            window.loadSettings()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.space5
        anchors.rightMargin: Theme.space5
        anchors.topMargin: window.titleBarHeight + Theme.space4
        anchors.bottomMargin: Theme.space5
        spacing: Theme.space3

        Text {
            Layout.fillWidth: true
            text: qsTr("Choose which files to show when the folder expands.")
            color: Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            wrapMode: Text.WordWrap
        }

        Rectangle {
            Layout.fillWidth: true
            // 卡片高度由内部行布局决定：仅靠内部 anchors.fill 不会贡献 implicitHeight，缺省会塌成 0 导致整体错位
            implicitHeight: rows.implicitHeight + Theme.space4 * 2
            color: Theme.bgSurface
            radius: Theme.radiusLg
            border.width: 1
            border.color: Theme.borderSubtle

            ColumnLayout {
                id: rows
                anchors.fill: parent
                anchors.margins: Theme.space4
                spacing: Theme.space3

                SettingRow {
                    Layout.fillWidth: true
                    Layout.minimumHeight: 44
                    title: qsTr("File directory")

                    RowLayout {
                        spacing: Theme.space2

                        TextInputField {
                            id: pathInput
                            Layout.preferredWidth: window.inputWidth
                        }

                        TextButton {
                            id: browseButton
                            // 固定宽度并同步给过滤行占位，保证两行控件区总宽一致
                            Layout.preferredWidth: window.browseWidth
                            text: qsTr("Browse…")
                            onClicked: window.browse()
                        }
                    }
                }

                SettingRow {
                    Layout.fillWidth: true
                    Layout.minimumHeight: 44
                    title: qsTr("Filter types")

                    RowLayout {
                        spacing: Theme.space2

                        TextInputField {
                            id: extensionsInput
                            // 与上方目录行整体等宽（目录输入框 + 间距 + 浏览按钮），左右边界都对齐
                            Layout.preferredWidth: window.controlWidth
                            placeholder: qsTr("e.g. png, jpg, txt (comma separated, empty for all)")
                        }
                    }
                }
            }
        }

        Text {
            Layout.fillWidth: true
            text: qsTr("Leave empty or use * to show all types.")
            color: Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontCaption
            wrapMode: Text.WordWrap
        }

        Text {
            Layout.fillWidth: true
            visible: window.errorText !== ""
            text: window.errorText
            color: Theme.danger
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontCaption
            wrapMode: Text.WordWrap
        }

        Item {
            Layout.fillHeight: true
        }

        RowLayout {
            Layout.alignment: Qt.AlignRight
            spacing: Theme.space2

            TextButton {
                text: qsTr("Cancel")
                onClicked: window.close()
            }

            TextButton {
                text: qsTr("Save")
                primary: true
                onClicked: window.submit()
            }
        }
    }

    Shortcut {
        sequences: [StandardKey.Cancel]
        onActivated: window.close()
    }
}
