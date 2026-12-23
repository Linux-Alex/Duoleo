import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Dupleo

Kirigami.OverlaySheet {
    id: sheet

    title: qsTr("Rename document")

    function openWith(name) {
        nameField.text = name
        nameField.forceActiveFocus()
        nameField.selectAll()
        open()
    }

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing
        Layout.minimumWidth: Kirigami.Units.gridUnit * 24

        QQC.Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            opacity: 0.8
            text: qsTr("Filename without .pdf")
        }

        QQC.TextField {
            id: nameField
            Layout.fillWidth: true
            placeholderText: qsTr("Document name")
            onAccepted: acceptButton.clicked()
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
            id: acceptButton
            text: qsTr("Rename")
            icon.name: "edit-rename"
            highlighted: true
            enabled: nameField.text.trim().length > 0
            onClicked: {
                App.renameDocument(nameField.text)
                sheet.close()
            }
        }
    }
}
