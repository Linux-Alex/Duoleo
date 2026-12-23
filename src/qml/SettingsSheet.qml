import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Dupleo

Kirigami.OverlaySheet {
    id: sheet

    title: qsTr("Dupleo Settings")

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing
        Layout.minimumWidth: Kirigami.Units.gridUnit * 28

        Kirigami.FormLayout {

            QQC.SpinBox {
                id: messageLimit
                Kirigami.FormData.label: qsTr("Maximum total email message")
                from: 0
                to: 1000
                textFromValue: function(value) { return value + qsTr(" MB") }
                value: Math.round(App.setting("email/messageMB", 25))
                onValueModified: App.setSetting("email/messageMB", value)
            }
            QQC.SpinBox {
                id: reservedSpace
                Kirigami.FormData.label: qsTr("Space reserved for message and other files")
                from: 0
                to: 1000
                textFromValue: function(value) { return value + qsTr(" MB") }
                value: Math.round(App.setting("email/reserveMB", 1))
                onValueModified: App.setSetting("email/reserveMB", value)
            }
            QQC.SpinBox {
                id: attachmentLimit
                Kirigami.FormData.label: qsTr("Separate PDF attachment limit")
                from: 0
                to: 1000
                textFromValue: function(value) { return value + qsTr(" MB") }
                value: Math.round(App.setting("email/attachmentMB", 0))
                onValueModified: App.setSetting("email/attachmentMB", value)
            }
        }

        Kirigami.Separator { Layout.fillWidth: true }

        Kirigami.FormLayout {
            QQC.Switch {
                id: automaticDetection
                Kirigami.FormData.label: qsTr("Blank pages")
                text: qsTr("Mark suspected blank pages after scanning")
                checked: App.setting("blank/automatic", false)
                onToggled: App.setSetting("blank/automatic", checked)
            }
            QQC.SpinBox {
                Kirigami.FormData.label: qsTr("Blank detection contrast threshold")
                from: 5
                to: 120
                value: App.setting("blank/contrast", 27)
                onValueModified: App.setSetting("blank/contrast", value)
            }
            QQC.SpinBox {
                Kirigami.FormData.label: qsTr("Maximum ink for a suspected blank page")
                from: 1
                to: 500
                textFromValue: function(value) { return value + " ‰" }
                value: Math.round(App.setting("blank/ink", 0.13) * 1000)
                onValueModified: App.setSetting("blank/ink", value / 1000)
            }
            QQC.SpinBox {
                Kirigami.FormData.label: qsTr("Clean up completed sessions after")
                from: 0
                to: 3650
                textFromValue: function(value) { return value + qsTr(" days") }
                value: App.setting("sessions/cleanupDays", 0)
                onValueModified: App.setSetting("sessions/cleanupDays", value)
            }
        }

        Kirigami.Separator { Layout.fillWidth: true }

        Kirigami.FormLayout {
            QQC.ComboBox {
                Kirigami.FormData.label: qsTr("Language")
                model: [
                    { label: qsTr("Follow system language"), code: "system" },
                    { label: "English", code: "en" },
                    { label: "Slovenščina", code: "sl" },
                    { label: "Deutsch", code: "de" }
                ]
                textRole: "label"
                currentIndex: {
                    for (let i = 0; i < model.length; ++i)
                        if (model[i].code === App.language)
                            return i
                    return 0
                }
                onActivated: App.language = model[index].code
            }
        }
    }

    footer: RowLayout {
        spacing: Kirigami.Units.smallSpacing
        Item { Layout.fillWidth: true }
        QQC.Button {
            text: qsTr("Close")
            onClicked: sheet.close()
        }
    }
}
