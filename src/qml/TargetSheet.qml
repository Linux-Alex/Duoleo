import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Dupleo

Kirigami.OverlaySheet {
    id: sheet

    title: qsTr("Compress to target size")

    readonly property var presets: [1, 2, 5, 10, 15, 20, 25]

    onOpened: {
        const settings = App.targetProfile()
        let index = preset.count - 1
        for (let i = 0; i < sheet.presets.length; ++i)
            if (sheet.presets[i] === Math.round(settings.megabytes))
                index = i
        preset.currentIndex = index
        megabyteField.text = settings.megabytes.toFixed(2)
        dpiField.value = settings.minimumDpi
        qualityField.value = settings.minimumQuality
        grayCheck.checked = settings.gray
        monoCheck.checked = settings.mono
    }

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing
        Layout.minimumWidth: Kirigami.Units.gridUnit * 28

        Kirigami.FormLayout {

            QQC.ComboBox {
                id: preset
                Kirigami.FormData.label: qsTr("Attachment size limit")
                model: {
                    const entries = []
                    for (let i = 0; i < sheet.presets.length; ++i)
                        entries.push(qsTr("%1 MB").arg(sheet.presets[i]))
                    entries.push(qsTr("Custom"))
                    return entries
                }
                onActivated: function(index) {
                    if (index < sheet.presets.length)
                        megabyteField.text = sheet.presets[index].toFixed(2)
                }
            }
            QQC.TextField {
                id: megabyteField
                Kirigami.FormData.label: qsTr("Maximum PDF size")
                Layout.preferredWidth: Kirigami.Units.gridUnit * 8
                enabled: preset.currentIndex === sheet.presets.length
                text: "5.00"
                inputMethodHints: Qt.ImhFormattedNumbersOnly
                validator: RegularExpressionValidator { regularExpression: /[0-9]{1,4}([.,][0-9]{1,2})?/ }
                onEditingFinished: text = value().toFixed(2)
                function value() {
                    const parsed = parseFloat(text.replace(",", "."))
                    return isNaN(parsed) ? 5 : Math.min(1000, Math.max(0.01, parsed))
                }
            }
            QQC.SpinBox {
                id: dpiField
                Kirigami.FormData.label: qsTr("Minimum DPI for downsampling")
                from: 72
                to: 600
                value: 120
            }
            QQC.SpinBox {
                id: qualityField
                Kirigami.FormData.label: qsTr("Minimum JPEG quality")
                from: 20
                to: 100
                value: 45
            }
        }

        Kirigami.FormLayout {
            QQC.CheckBox {
                id: grayCheck
                Kirigami.FormData.label: qsTr("Conversions")
                text: qsTr("Allow grayscale when needed")
            }
            QQC.CheckBox {
                id: monoCheck
                text: qsTr("Allow black-and-white conversion when needed")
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
            text: qsTr("Find the best settings")
            icon.name: "document-compress"
            highlighted: true
            onClicked: {
                const megabytes = preset.currentIndex < sheet.presets.length
                    ? sheet.presets[preset.currentIndex] : megabyteField.value()
                App.applyTarget(megabytes, dpiField.value, qualityField.value,
                                grayCheck.checked, monoCheck.checked)
                sheet.close()
            }
        }
    }
}
