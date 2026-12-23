import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Dupleo

QQC.Dialog {
    id: sheet

    parent: QQC.Overlay.overlay
    x: Math.round((parent.width - width) / 2)
    y: Math.round((parent.height - height) / 2)
    width: Math.min(parent.width - Kirigami.Units.gridUnit * 2, Kirigami.Units.gridUnit * 90)
    height: Math.min(parent.height - Kirigami.Units.gridUnit * 2, Kirigami.Units.gridUnit * 55)
    modal: true
    closePolicy: QQC.Popup.CloseOnEscape

    onClosed: App.closePreview()

    header: Rectangle {
        implicitHeight: headerRow.implicitHeight + Kirigami.Units.smallSpacing * 2
        color: Kirigami.Theme.backgroundColor

        RowLayout {
            id: headerRow
            anchors.fill: parent
            anchors.leftMargin: Kirigami.Units.smallSpacing
            anchors.rightMargin: Kirigami.Units.smallSpacing
            spacing: Kirigami.Units.smallSpacing

            QQC.ToolButton {
                icon.name: "go-previous"
                text: qsTr("Previous page")
                display: QQC.AbstractButton.IconOnly
                enabled: App.previewPage > 0
                QQC.ToolTip.text: text
                QQC.ToolTip.visible: hovered
                onClicked: App.stepPreviewPage(-1)
            }
            QQC.ToolButton {
                icon.name: "go-next"
                text: qsTr("Next page")
                display: QQC.AbstractButton.IconOnly
                enabled: App.previewPage + 1 < App.previewPageCount
                QQC.ToolTip.text: text
                QQC.ToolTip.visible: hovered
                onClicked: App.stepPreviewPage(1)
            }
            QQC.Label {
                text: (App.previewPage + 1) + " / " + Math.max(1, App.previewPageCount)
            }

            Item { Layout.fillWidth: true }

            QQC.Label {
                text: App.previewName
                font.bold: true
                elide: Text.ElideRight
            }

            QQC.ToolButton {
                icon.name: "zoom-out"
                text: qsTr("Zoom out")
                display: QQC.AbstractButton.IconOnly
                QQC.ToolTip.text: text
                QQC.ToolTip.visible: hovered
                onClicked: App.stepPreviewZoom(-1)
            }
            QQC.ToolButton {
                icon.name: "zoom-in"
                text: qsTr("Zoom in")
                display: QQC.AbstractButton.IconOnly
                QQC.ToolTip.text: text
                QQC.ToolTip.visible: hovered
                onClicked: App.stepPreviewZoom(1)
            }
            QQC.ToolButton {
                icon.name: "window-close"
                text: qsTr("Close")
                display: QQC.AbstractButton.IconOnly
                QQC.ToolTip.text: text
                QQC.ToolTip.visible: hovered
                onClicked: sheet.close()
            }
        }
    }

    contentItem: RowLayout {
        spacing: Kirigami.Units.smallSpacing

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Kirigami.Units.smallSpacing
            visible: App.previewComparing

            QQC.Label {
                text: App.previewOriginalLabel
                font.bold: true
            }

            QQC.ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true

                Image {
                    source: App.previewOriginalImageUrl
                    fillMode: Image.PreserveAspectFit
                    asynchronous: true
                    cache: false
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Kirigami.Units.smallSpacing

            QQC.Label {
                visible: App.previewComparing
                text: App.previewName
                font.bold: true
            }

            QQC.ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true

                Image {
                    source: App.previewImageUrl
                    fillMode: Image.PreserveAspectFit
                    asynchronous: true
                    cache: false
                }
            }
        }
    }
}
