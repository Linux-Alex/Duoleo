import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Dupleo

Kirigami.OverlaySheet {
    id: sheet

    property var saved: []

    title: qsTr("Custom compression profile")

    function synchronise() {
        const fax = codecBox.currentIndex === 2
        if (fax && colourBox.currentIndex !== 2)
            colourBox.currentIndex = 2
        if (colourBox.currentIndex === 2 && codecBox.currentIndex === 1)
            codecBox.currentIndex = 0
        colourBox.enabled = !fax
        qualityBox.enabled = codecBox.currentIndex === 1
    }

    onOpened: {
        const profile = App.customProfile()
        sheet.saved = App.savedCustomProfiles()
        nameBox.editText = profile.name
        dpiBox.value = profile.dpi
        qualityBox.value = profile.quality
        colourBox.currentIndex = profile.colour
        codecBox.currentIndex = profile.codec
        synchronise()
    }

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing
        Layout.minimumWidth: Kirigami.Units.gridUnit * 28

        Kirigami.FormLayout {

            QQC.ComboBox {
                id: nameBox
                Kirigami.FormData.label: qsTr("Profile name")
                editable: true
                model: sheet.saved
                onActivated: function(index) {
                    const settings = App.customProfileNamed(model[index])
                    if (!settings)
                        return
                    dpiBox.value = settings.dpi
                    qualityBox.value = settings.quality
                    colourBox.currentIndex = settings.colour
                    codecBox.currentIndex = settings.codec
                    synchronise()
                }
            }
            QQC.SpinBox {
                id: dpiBox
                Kirigami.FormData.label: qsTr("Maximum resolution")
                from: 36
                to: 1200
                textFromValue: function(value) { return value + qsTr(" DPI") }
                value: 180
            }
            QQC.SpinBox {
                id: qualityBox
                Kirigami.FormData.label: qsTr("JPEG quality")
                from: 1
                to: 100
                value: 72
            }
            QQC.ComboBox {
                id: colourBox
                Kirigami.FormData.label: qsTr("Colour conversion")
                model: [qsTr("Source colours"), qsTr("Grayscale"), qsTr("Black and white")]
                onActivated: sheet.synchronise()
            }
            QQC.ComboBox {
                id: codecBox
                Kirigami.FormData.label: qsTr("Image compression")
                model: [qsTr("Lossless Flate"), qsTr("JPEG"), qsTr("CCITT Group 4")]
                onActivated: sheet.synchronise()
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
            text: qsTr("Generate custom PDF")
            icon.name: "document-export"
            highlighted: true
            onClicked: {
                App.applyCustomProfile(nameBox.editText, dpiBox.value, qualityBox.value,
                                       colourBox.currentIndex, codecBox.currentIndex)
                sheet.close()
            }
        }
    }
}
