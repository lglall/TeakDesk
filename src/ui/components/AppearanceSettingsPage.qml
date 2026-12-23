import QtQuick
import QtQuick.Layouts

ColumnLayout {
    id: root

    spacing: Theme.space4

    Text {
        text: qsTr("Appearance")
        color: Theme.textPrimary
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontTitle
        font.weight: Theme.fontWeightSemiBold
    }

    Rectangle {
        Layout.fillWidth: true
        implicitHeight: rows.implicitHeight + Theme.space4 * 2
        color: Theme.bgSurface
        radius: Theme.radiusLg
        border.color: Theme.borderSubtle
        border.width: 1

        ColumnLayout {
            id: rows
            anchors.fill: parent
            anchors.margins: Theme.space4
            spacing: Theme.space3

            SettingRow {
                Layout.fillWidth: true
                Layout.minimumHeight: 44
                title: qsTr("Background image")

                RowLayout {
                    spacing: Theme.space2

                    TextButton {
                        text: AppSettings.backgroundImage !== "" ? qsTr("Change image…") : qsTr("Choose image…")
                        primary: true
                        onClicked: WindowManager.chooseBackgroundImage()
                    }

                    TextButton {
                        text: qsTr("Clear")
                        visible: AppSettings.backgroundImage !== ""
                        onClicked: AppSettings.backgroundImage = ""
                    }
                }
            }

            SettingRow {
                Layout.fillWidth: true
                Layout.minimumHeight: 44
                title: qsTr("Material")
                description: MaterialBackend.degraded
                    ? qsTr("Acrylic is unavailable on this system; a fallback appearance is used.")
                    : ""

                SegmentedControl {
                    options: [
                        { text: qsTr("Solid"), value: "solid" },
                        { text: qsTr("Acrylic"), value: "acrylic" }
                    ]
                    currentValue: AppSettings.material
                    onActivated: function(value) { AppSettings.material = value }
                }
            }

            SettingRow {
                Layout.fillWidth: true
                Layout.minimumHeight: 44
                title: qsTr("Color mode")

                SegmentedControl {
                    options: [
                        { text: qsTr("Light"), value: "light" },
                        { text: qsTr("Dark"), value: "dark" }
                    ]
                    currentValue: AppSettings.themeMode
                    onActivated: function(value) { AppSettings.themeMode = value }
                }
            }

            SettingRow {
                Layout.fillWidth: true
                Layout.minimumHeight: 44
                title: qsTr("Effects")

                Dropdown {
                    options: [
                        { text: qsTr("No effects"), value: "none" },
                        { text: qsTr("Aurora"), value: "aurora" },
                        { text: qsTr("Shimmer"), value: "shimmer" },
                        { text: qsTr("Starlight"), value: "starlight" }
                    ]
                    currentValue: AppSettings.effect
                    onActivated: function(value) { AppSettings.effect = value }
                }
            }
        }
    }

    Item {
        Layout.fillHeight: true
    }

    Text {
        text: qsTr("More options are on the way.")
        color: Theme.textDisabled
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontCaption
    }
}
