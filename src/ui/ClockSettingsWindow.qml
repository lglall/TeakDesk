import QtQuick
import QtQuick.Layouts

// 时钟设置对话框：与文件夹设置对话框共用 DialogWindow 窗口壳、DialogCard 卡片、DialogListBox 列表框与 DialogActionBar 底栏；
// 由时钟插件标题栏“设置”打开，修改先写入本地草稿，点击“确定”一次性应用并作用于所有时钟组件，取消/关闭丢弃草稿
DialogWindow {
    id: window

    title: qsTr("Clock Settings")

    // 本地草稿：打开时从 AppSettings 回填，确定前不改动任何全局设置
    property string draftStyle: "digital"
    property var draftZones: []
    property var draftZoneNames: ({})
    property string searchText: ""

    // 仅在对话框创建时获取一次 UTC/UTC 偏移时区目录，不常驻缓存；关闭即销毁释放
    // 退出阶段宿主可能先销毁 deskSDK，绑定重算时判空返回空目录避免 TypeError
    readonly property var availableZones: (typeof deskSDK !== "undefined" && deskSDK !== null)
                                          ? deskSDK.sys.availableTimeZones() : []
    readonly property var filteredZones: {
        const query = window.searchText.trim().toLowerCase()
        if (query === "")
            return window.availableZones
        const result = []
        for (let i = 0; i < window.availableZones.length; ++i) {
            const zone = window.availableZones[i]
            // 仅按 UTC/UTC 偏移时区 ID 搜索
            if (zone.id.toLowerCase().indexOf(query) >= 0)
                result.push(zone)
        }
        return result
    }

    // 回填当前全局配置为草稿；名称映射需浅克隆，避免用户输入直接改到 AppSettings 持有的对象
    function loadDraft() {
        window.draftStyle = AppSettings.clockStyle
        window.draftZones = AppSettings.clockTimeZones.slice()
        window.draftZoneNames = window.cloneNames(AppSettings.clockTimeZoneNames)
        window.searchText = ""
    }

    function cloneNames(source) {
        const copy = {}
        if (!source)
            return copy
        for (const id in source) {
            if (Object.prototype.hasOwnProperty.call(source, id))
                copy[id] = String(source[id])
        }
        return copy
    }

    // 勾选/取消仅更新草稿；至少保留一个时区，取消最后一个直接忽略（受控 Checkbox 绑定保持勾选）
    function setDraftZoneSelected(id, selected) {
        const index = window.draftZones.indexOf(id)
        if (selected) {
            if (index >= 0)
                return
            const next = window.draftZones.slice()
            next.push(id)
            window.draftZones = next
            return
        }
        if (index < 0 || window.draftZones.length <= 1)
            return
        const next = window.draftZones.slice()
        next.splice(index, 1)
        window.draftZones = next
    }

    // 别名输入仅更新草稿映射；空字符串暂按删除处理，重新勾选时保留其他草稿项
    function setDraftZoneName(id, name) {
        const next = window.cloneNames(window.draftZoneNames)
        if (name === "")
            delete next[id]
        else
            next[id] = name
        window.draftZoneNames = next
    }

    // 确认提交：复用既有 setter 顺序应用草稿，先增后减保证时区列表始终至少有一个
    function submit() {
        AppSettings.clockStyle = window.draftStyle

        for (let i = 0; i < window.draftZones.length; ++i)
            AppSettings.setClockTimeZoneSelected(window.draftZones[i], true)

        const currentZones = AppSettings.clockTimeZones.slice()
        for (let i = 0; i < currentZones.length; ++i) {
            if (window.draftZones.indexOf(currentZones[i]) < 0)
                AppSettings.setClockTimeZoneSelected(currentZones[i], false)
        }

        const currentNames = window.cloneNames(AppSettings.clockTimeZoneNames)
        for (let i = 0; i < window.draftZones.length; ++i) {
            const id = window.draftZones[i]
            const raw = window.draftZoneNames[id]
            const nextName = raw ? String(raw).trim() : ""
            const prevName = currentNames[id] ? String(currentNames[id]) : ""
            if (nextName !== prevName)
                AppSettings.setClockTimeZoneName(id, nextName)
        }
        window.close()
    }

    Component.onCompleted: loadDraft()

    onWindowClosing: function(close) {
        close.accepted = true
        WindowManager.clockSettingsClosed(window)
    }

    // 全局时钟样式：所有时钟组件共用，草稿确认后写入 AppSettings.clockStyle
    DialogCard {
        SettingRow {
            Layout.fillWidth: true
            // 与文件夹设置各设置行保持统一紧凑行高
            Layout.minimumHeight: Theme.space6 + Theme.space1
            title: qsTr("Clock style")

            SegmentedControl {
                options: [
                    { text: qsTr("Digital"), value: "digital" },
                    { text: qsTr("Analog"), value: "analog" }
                ]
                currentValue: window.draftStyle
                onActivated: function(value) { window.draftStyle = value }
            }
        }
    }

    // 时区：勾选多个时区后，桌面时钟在同组件内同时显示
    DialogCard {
        Layout.fillHeight: true

        Text {
            Layout.fillWidth: true
            text: qsTr("Time zones")
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            font.weight: Theme.fontWeightMedium
        }

        Text {
            Layout.fillWidth: true
            text: qsTr("Select time zones to show on the clock. At least one time zone is kept.")
            color: Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontCaption
            wrapMode: Text.WordWrap
        }

        TextInputField {
            id: searchField
            Layout.fillWidth: true
            placeholder: qsTr("Search time zones")
            onTextChanged: window.searchText = searchField.text
        }

        DialogListBox {
            Layout.fillHeight: true
            flickable: zoneList

            // ListView 懒创建 delegate，按需实例化全部时区行（105 项）
            ListView {
                id: zoneList
                anchors.fill: parent
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: window.filteredZones

                delegate: Item {
                    id: zoneRow
                    required property var modelData
                    required property int index
                    readonly property string zoneId: modelData.id
                    readonly property bool selected:
                        window.draftZones.indexOf(zoneRow.zoneId) >= 0

                    width: zoneList.width
                    // 时区与别名固定同一行，不展开第二行
                    height: Theme.space6

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: Theme.space3
                        anchors.rightMargin: Theme.space2
                        spacing: Theme.space2

                        Checkbox {
                            Layout.alignment: Qt.AlignVCenter
                            text: zoneRow.modelData.isSystem
                                  ? qsTr("%1 (Local)").arg(zoneRow.zoneId)
                                  : zoneRow.zoneId
                            checked: zoneRow.selected
                            onToggled: function(checked) {
                                window.setDraftZoneSelected(zoneRow.zoneId, checked)
                            }
                        }

                        // 已选时区在时区 ID 右侧同一行编辑别名；未选中时隐藏并保留右侧空白
                        TextInputField {
                            visible: zoneRow.selected
                            Layout.fillWidth: true
                            Layout.preferredHeight: Theme.space6
                            Layout.minimumHeight: Theme.space6
                            Layout.maximumHeight: Theme.space6
                            placeholder: qsTr("Custom name (optional)")
                            text: window.draftZoneNames[zoneRow.zoneId] || ""
                            onTextEdited: function(text) {
                                window.setDraftZoneName(zoneRow.zoneId, text)
                            }
                        }
                    }
                }
            }

            Text {
                anchors.centerIn: parent
                visible: window.filteredZones.length === 0
                text: qsTr("No matching time zones")
                color: Theme.textDisabled
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontCaption
            }
        }
    }

    // 共享底部操作栏：取消/关闭丢弃草稿，确定一次性应用并关闭
    DialogActionBar {
        onCancelRequested: window.close()
        onAccepted: window.submit()
    }
}
