import QtQuick

Window {
    id: window

    width: 520
    height: 440
    minimumWidth: 520
    minimumHeight: 440
    maximumWidth: 520
    maximumHeight: 440
    visible: true
    title: qsTr("Settings")
    flags: Qt.Window | Qt.FramelessWindowHint
    color: "transparent"

    onClosing: function(close) {
        close.accepted = true
        WindowManager.settingsClosed(window)
    }

    GlassSurface {
        anchors.fill: parent
        effectiveMaterial: "solid"
        windowActive: window.active
        windowVisible: window.visible
    }

    AppTitleBar {
        id: titleBar
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: 40
        title: qsTr("Settings")
        showMinimizeButton: false
        windowRef: window
        z: 5
        onCloseClicked: window.close()
    }

    Text {
        anchors.centerIn: parent
        text: qsTr("Settings are coming soon.")
        color: Theme.textDisabled
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontBody
    }

    Shortcut {
        sequences: [StandardKey.Cancel]
        onActivated: window.close()
    }
}
