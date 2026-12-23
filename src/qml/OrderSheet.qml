import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Dupleo

Kirigami.OverlaySheet {
    id: sheet

    property bool calibrating: false
    property var previews: []

    title: calibrating ? qsTr("Finish duplex calibration") : qsTr("Duplex reconstruction order")

    function selectedOrder() {
        return orderBox.currentIndex
    }

    function reload() {
        const settings = App.orderSettings()
        orderBox.currentIndex = settings.order
        frontRotation.currentIndex = Math.round(settings.frontRotation / 90)
        backRotation.currentIndex = Math.round(settings.backRotation / 90)
        updatePreviews()
    }

    function updatePreviews() {
        sheet.previews = App.orderPreview(orderBox.currentIndex,
                                          frontRotation.currentIndex * 90,
                                          backRotation.currentIndex * 90)
    }

    onOpened: reload()

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing
        Layout.minimumWidth: Kirigami.Units.gridUnit * 32

        QQC.Label {
            visible: sheet.calibrating
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: qsTr("Choose settings so the numbered pages read in ascending order and all arrows point up.")
            opacity: 0.8
        }

        Kirigami.FormLayout {

            QQC.ComboBox {
                id: orderBox
                Kirigami.FormData.label: qsTr("Page order")
                model: [
                    qsTr("Front normal, back reversed"),
                    qsTr("Front normal, back normal"),
                    qsTr("Front reversed, back reversed"),
                    qsTr("Front reversed, back normal")
                ]
                onActivated: sheet.updatePreviews()
            }
            QQC.ComboBox {
                id: frontRotation
                Kirigami.FormData.label: qsTr("Front rotation")
                model: ["0°", "90°", "180°", "270°"]
                onActivated: sheet.updatePreviews()
            }
            QQC.ComboBox {
                id: backRotation
                Kirigami.FormData.label: qsTr("Back rotation")
                model: ["0°", "90°", "180°", "270°"]
                onActivated: sheet.updatePreviews()
            }
        }

        RowLayout {
            spacing: Kirigami.Units.smallSpacing

            Repeater {
                model: 6

                Rectangle {
                    Layout.preferredWidth: Kirigami.Units.gridUnit * 4.5
                    Layout.preferredHeight: Kirigami.Units.gridUnit * 3.4
                    color: "white"
                    border.width: 1
                    border.color: Kirigami.Theme.disabledTextColor

                    Image {
                        anchors.fill: parent
                        anchors.margins: 1
                        fillMode: Image.PreserveAspectFit
                        asynchronous: true
                        cache: false
                        source: index < sheet.previews.length ? sheet.previews[index] : ""
                    }
                }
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
            text: sheet.calibrating ? qsTr("Save scanner profile") : qsTr("Apply")
            icon.name: "dialog-ok"
            highlighted: true
            onClicked: {
                if (sheet.calibrating) {
                    App.applyOrder(orderBox.currentIndex, frontRotation.currentIndex * 90,
                                   backRotation.currentIndex * 90, true)
                    sheet.close()
                } else {
                    confirmDialog.open()
                }
            }
        }
    }

    Kirigami.PromptDialog {
        id: confirmDialog
        title: qsTr("Reconstruct scanned passes")
        subtitle: qsTr("Rebuild the document from the scanned passes? Use Undo to restore the current edited pages.")
        standardButtons: Kirigami.Dialog.NoButton
        customFooterActions: [
            Kirigami.Action {
                text: qsTr("Apply")
                icon.name: "dialog-ok"
                onTriggered: {
                    App.applyOrder(orderBox.currentIndex, frontRotation.currentIndex * 90,
                                   backRotation.currentIndex * 90, false)
                    confirmDialog.close()
                    sheet.close()
                }
            },
            Kirigami.Action {
                text: qsTr("Cancel")
                icon.name: "dialog-cancel"
                onTriggered: confirmDialog.close()
            }
        ]
    }
}
