import QtQuick
import QtQuick.Layouts

BaseWindow {
    id: window

    width: 560
    height: 520
    minimumWidth: 560
    minimumHeight: 520
    maximumWidth: 560
    maximumHeight: 520
    title: qsTr("Folder Settings")
    resizable: false

    property string errorText: ""
    // 本地目录列表与递归状态：添加/移除只改本地列表，保存时由 C++ 统一校验、去重并写盘
    property var folderPaths: []
    property int selectedPathIndex: -1
    property bool recursive: false
    // 过滤类型输入框显式宽度，与卡片内容区和目录区协调
    readonly property real filterInputWidth: 342

    // 回填当前文件夹设置（全部目录、过滤类型与递归开关）；兼容仅返回 path 的旧数据
    function loadSettings() {
        const data = DesktopLayout.folderSettingsData(WindowManager.folderSettingsRow,
                                                       WindowManager.folderSettingsChildIndex)
        const paths = []
        if (data.paths && data.paths.length !== undefined && data.paths.length > 0) {
            for (let i = 0; i < data.paths.length; ++i) {
                const value = data.paths[i] ? String(data.paths[i]) : ""
                if (value.length > 0 && paths.indexOf(value) < 0)
                    paths.push(value)
            }
        } else if (data.path) {
            paths.push(String(data.path))
        }
        window.folderPaths = paths
        window.selectedPathIndex = paths.length > 0 ? 0 : -1
        extensionsInput.text = data.extensions ? String(data.extensions) : ""
        window.recursive = data.recursive === true
        window.errorText = ""
    }

    // 路径去重键：忽略大小写与末尾分隔符（根路径如 "C:/" 保留）
    function pathKey(value) {
        let key = String(value).trim()
        while (key.length > 1 && (key.endsWith("/") || key.endsWith("\\"))
               && !/^[A-Za-z]:[\\/]$/.test(key)) {
            key = key.slice(0, -1)
        }
        return key.toLowerCase()
    }

    function addPath(value) {
        const text = value === undefined || value === null ? "" : String(value).trim()
        if (text.length === 0)
            return false
        const key = window.pathKey(text)
        for (let i = 0; i < window.folderPaths.length; ++i) {
            if (window.pathKey(window.folderPaths[i]) === key) {
                window.selectedPathIndex = i
                return false
            }
        }
        const next = window.folderPaths.slice()
        next.push(text)
        window.folderPaths = next
        // 新增目录后选中它并滚动到可见位置
        window.selectedPathIndex = next.length - 1
        Qt.callLater(function() { window.revealSelected() })
        window.errorText = ""
        return true
    }

    // 将当前选中条目滚动到列表框可见区域，避免追加到列表末尾后被遮挡
    function revealSelected() {
        if (window.selectedPathIndex < 0)
            return
        const rowTop = window.selectedPathIndex * Theme.space6
        const rowBottom = rowTop + Theme.space6
        const maxY = Math.max(0, pathFlick.contentHeight - pathFlick.height)
        if (rowTop < pathFlick.contentY)
            pathFlick.contentY = Math.min(maxY, Math.max(0, rowTop))
        else if (rowBottom > pathFlick.contentY + pathFlick.height)
            pathFlick.contentY = Math.min(maxY, Math.max(0, rowBottom - pathFlick.height))
    }

    function removePath(index) {
        if (index < 0 || index >= window.folderPaths.length)
            return
        const next = window.folderPaths.slice()
        next.splice(index, 1)
        window.folderPaths = next
        // 移除后修正选中索引：删掉选中项时落到同位置或末项，删掉前面的项时选中项前移
        if (next.length === 0)
            window.selectedPathIndex = -1
        else if (window.selectedPathIndex === index)
            window.selectedPathIndex = Math.min(index, next.length - 1)
        else if (window.selectedPathIndex > index)
            window.selectedPathIndex -= 1
        window.errorText = ""
    }

    // 列表框下方唯一的添加入口：原生目录选择器，取消选择不改动列表
    function addFolder() {
        const startPath = window.selectedPathIndex >= 0
                          && window.selectedPathIndex < window.folderPaths.length
                          ? window.folderPaths[window.selectedPathIndex]
                          : window.folderPaths.length > 0
                            ? window.folderPaths[window.folderPaths.length - 1] : ""
        const chosen = WindowManager.chooseFolder(startPath)
        if (chosen && chosen.length > 0)
            window.addPath(chosen)
    }

    function submit() {
        const result = DesktopLayout.applyFolderSettings(WindowManager.folderSettingsRow,
                                                          WindowManager.folderSettingsChildIndex, {
                                                              "paths": window.folderPaths,
                                                              "extensions": extensionsInput.text,
                                                              "recursive": window.recursive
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
            text: qsTr("Choose which folders and files to show when the folder expands.")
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

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: Theme.space3

                    Text {
                        Layout.fillWidth: true
                        text: qsTr("File directories")
                        color: Theme.textPrimary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontBody
                        font.weight: Theme.fontWeightMedium
                    }

                    Rectangle {
                        id: pathListBox
                        Layout.fillWidth: true
                        implicitHeight: Theme.space6 * 3 + Theme.space4
                        // 列表框底色与 Dropdown 展开列表一致；选中行使用 bgSurfaceActive 区分
                        color: Theme.bgSurface
                        radius: Theme.radiusMd
                        border.width: 1
                        border.color: Theme.borderSubtle
                        clip: true

                        // 仅在滚轮/滚动条操作时滚动，interactive 关闭避免误拖动选中；滚轮由下方热区换算
                        Flickable {
                            id: pathFlick
                            anchors.left: parent.left
                            anchors.top: parent.top
                            anchors.bottom: parent.bottom
                            anchors.right: pathScrollBar.left
                            clip: true
                            interactive: false
                            boundsBehavior: Flickable.StopAtBounds
                            contentWidth: width
                            contentHeight: pathColumn.height
                            onContentHeightChanged: contentY = Math.max(0, Math.min(contentY, Math.max(0, contentHeight - height)))
                            onHeightChanged: contentY = Math.max(0, Math.min(contentY, Math.max(0, contentHeight - height)))

                            Column {
                                id: pathColumn
                                width: pathFlick.width
                                spacing: 0

                                Repeater {
                                    model: window.folderPaths

                                    Rectangle {
                                        id: pathRow
                                        required property string modelData
                                        required property int index
                                        // 选中样式对齐 SidebarItem / Dropdown：bgSurfaceActive + 左侧 accent 条 + 加粗文字
                                        readonly property bool selected: window.selectedPathIndex === pathRow.index
                                        width: pathColumn.width
                                        height: Theme.space6
                                        radius: Theme.radiusSm
                                        color: pathRow.selected ? Theme.bgSurfaceActive
                                             : pathRowMouse.containsMouse ? Theme.bgSurfaceHover
                                             : "transparent"
                                        activeFocusOnTab: true
                                        border.width: pathRow.activeFocus ? 2 : 0
                                        border.color: Theme.focusRing

                                        Keys.onSpacePressed: window.selectedPathIndex = pathRow.index
                                        Keys.onReturnPressed: window.selectedPathIndex = pathRow.index

                                        // 选中指示条复用 SidebarItem 视觉语言：左侧 3px accent，选中文字加重
                                        Rectangle {
                                            visible: pathRow.selected
                                            anchors.left: parent.left
                                            anchors.leftMargin: Theme.space1
                                            anchors.verticalCenter: parent.verticalCenter
                                            width: 3
                                            height: Theme.space4
                                            radius: Theme.radiusSm
                                            color: Theme.accent
                                        }

                                        Text {
                                            anchors.left: parent.left
                                            anchors.leftMargin: Theme.space3
                                            anchors.right: removeButton.left
                                            anchors.rightMargin: Theme.space2
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: pathRow.modelData
                                            elide: Text.ElideRight
                                            color: pathRow.selected ? Theme.textPrimary : Theme.textSecondary
                                            font.family: Theme.fontFamily
                                            font.pixelSize: Theme.fontBody
                                            font.weight: pathRow.selected ? Theme.fontWeightSemiBold
                                                                          : Theme.fontWeightRegular
                                        }

                                        // 覆盖整行的选中热区放在移除按钮之下，按钮点击优先；
                                        // 鼠标点击只切换选中并清除行键盘焦点，避免选中行出现 focusRing 描边
                                        MouseArea {
                                            id: pathRowMouse
                                            anchors.fill: parent
                                            hoverEnabled: true
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: {
                                                window.contentItem.forceActiveFocus()
                                                window.selectedPathIndex = pathRow.index
                                            }
                                        }

                                        IconButton {
                                            id: removeButton
                                            anchors.right: parent.right
                                            anchors.rightMargin: Theme.space1
                                            anchors.verticalCenter: parent.verticalCenter
                                            onClicked: window.removePath(pathRow.index)

                                            Text {
                                                anchors.centerIn: parent
                                                text: "×"
                                                color: removeButton.glyphColor
                                                font.family: Theme.fontFamily
                                                font.pixelSize: Theme.fontSubtitle
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        Text {
                            anchors.centerIn: parent
                            width: Math.max(0, parent.width - Theme.space4 * 2)
                            visible: !window.folderPaths || window.folderPaths.length === 0
                            horizontalAlignment: Text.AlignHCenter
                            text: qsTr("No folders added yet.")
                            color: Theme.textDisabled
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontBody
                        }

                        // 滚轮热区：NoButton 不拦截按下/点击，仅处理滚轮滚动，条目选中与移除按钮照常工作
                        MouseArea {
                            anchors.fill: pathFlick
                            acceptedButtons: Qt.NoButton
                            onWheel: function(wheel) {
                                const maxY = Math.max(0, pathFlick.contentHeight - pathFlick.height)
                                if (maxY <= 0)
                                    return
                                const delta = wheel.pixelDelta && wheel.pixelDelta.y !== 0
                                              ? wheel.pixelDelta.y : wheel.angleDelta.y
                                pathFlick.contentY = Math.max(0, Math.min(maxY, pathFlick.contentY - delta))
                                wheel.accepted = true
                            }
                        }

                        ScrollBar {
                            id: pathScrollBar
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.bottom: parent.bottom
                            width: Theme.space2
                            flickable: pathFlick
                        }
                    }

                    // 列表下方仅保留单一“添加”按钮，点击弹原生目录选择器
                    TextButton {
                        Layout.alignment: Qt.AlignLeft
                        text: qsTr("Add")
                        onClicked: window.addFolder()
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
                            Layout.preferredWidth: window.filterInputWidth
                            placeholder: qsTr("e.g. png, jpg, txt (comma separated, empty for all)")
                        }
                    }
                }

                Checkbox {
                    Layout.alignment: Qt.AlignLeft
                    checked: window.recursive
                    text: qsTr("Include files in subfolders")
                    onToggled: function(checked) {
                        window.recursive = checked
                    }
                }
            }
        }

        Text {
            Layout.fillWidth: true
            text: qsTr("Leave empty or use * to show all types; folders are always shown.")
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
