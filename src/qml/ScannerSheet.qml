import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Dupleo

Kirigami.OverlaySheet {
    id: sheet

    title: qsTr("Scanner Settings")
    onOpened: App.scanner.reload()
    onClosed: App.scannerSetupClosed()

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        RowLayout {
            spacing: Kirigami.Units.smallSpacing
            Layout.minimumWidth: Kirigami.Units.gridUnit * 26

            QQC.TextField {
                id: ipField
                Layout.fillWidth: true
                text: App.scanner.ip
                placeholderText: "192.168.1.153"
                enabled: !App.scanner.working
                onEditingFinished: App.scanner.ip = text
                onAccepted: {
                    App.scanner.ip = text
                    App.scanner.discover()
                }
            }
            QQC.Button {
                text: qsTr("Discover")
                icon.name: "view-refresh"
                enabled: !App.scanner.working
                onClicked: {
                    App.scanner.ip = ipField.text
                    App.scanner.discover()
                }
            }
        }

        Kirigami.FormLayout {
            enabled: !App.scanner.working

            QQC.ComboBox {
                Kirigami.FormData.label: qsTr("Scanner and backend")
                Layout.fillWidth: true
                Layout.minimumWidth: Kirigami.Units.gridUnit * 20
                model: App.scanner.devices
                currentIndex: App.scanner.deviceIndex
                onActivated: App.scanner.chooseDevice(index)
            }
            QQC.ComboBox {
                Kirigami.FormData.label: qsTr("Source")
                Layout.fillWidth: true
                model: App.scanner.sources
                currentIndex: App.scanner.sourceIndex
                onActivated: App.scanner.chooseSource(index)
            }
            QQC.ComboBox {
                Kirigami.FormData.label: qsTr("Colour mode")
                Layout.fillWidth: true
                model: App.scanner.modes
                currentIndex: App.scanner.modeIndex
                onActivated: App.scanner.chooseMode(index)
            }
            QQC.ComboBox {
                Kirigami.FormData.label: qsTr("Resolution")
                Layout.fillWidth: true
                model: App.scanner.resolutions
                currentIndex: App.scanner.resolutionIndex
                onActivated: App.scanner.resolutionIndex = index
            }
            QQC.ComboBox {
                Kirigami.FormData.label: qsTr("A4 orientation")
                Layout.fillWidth: true
                model: [qsTr("Landscape"), qsTr("Portrait")]
                currentIndex: App.scanner.landscape ? 0 : 1
                onActivated: App.scanner.landscape = index === 0
            }
        }

        RowLayout {
            spacing: Kirigami.Units.smallSpacing

            QQC.BusyIndicator {
                visible: App.scanner.working
                running: App.scanner.working
                Layout.preferredWidth: Kirigami.Units.iconSizes.small
                Layout.preferredHeight: Kirigami.Units.iconSizes.small
            }
            QQC.Label {
                Layout.fillWidth: true
                text: App.scanner.info
                wrapMode: Text.WordWrap
                opacity: 0.8
            }
        }
    }

    footer: RowLayout {
        spacing: Kirigami.Units.smallSpacing
        Item { Layout.fillWidth: true }
        QQC.Button {
            text: qsTr("Cancel")
            onClicked: sheet.close()
        }
        QQC.Button {
            text: qsTr("Save scanner settings")
            icon.name: "dialog-ok"
            highlighted: true
            enabled: App.scanner.canAccept
            onClicked: {
                App.scanner.apply()
                sheet.close()
            }
        }
    }
}
