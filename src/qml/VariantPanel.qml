import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Dupleo

ColumnLayout {
    id: panel
    spacing: 0

    QQC.ScrollView {
        Layout.fillWidth: true
        Layout.fillHeight: true

        ColumnLayout {
            width: panel.width
            spacing: Kirigami.Units.smallSpacing

            ColumnLayout {
                Layout.fillWidth: true
                Layout.leftMargin: Kirigami.Units.largeSpacing
                Layout.rightMargin: Kirigami.Units.largeSpacing
                Layout.topMargin: Kirigami.Units.smallSpacing
                spacing: 0

                QQC.Label {
                    text: qsTr("Document")
                    font.bold: true
                }
                QQC.Label {
                    Layout.fillWidth: true
                    text: App.documentSummary
                    wrapMode: Text.WordWrap
                    opacity: 0.75
                    font.pointSize: Kirigami.Theme.smallFont.pointSize
                }
            }

            Kirigami.Separator { Layout.fillWidth: true }

            QQC.Label {
                Layout.leftMargin: Kirigami.Units.largeSpacing
                text: qsTr("Compression")
                font.bold: true
            }

            ListView {
                id: variants
                Layout.fillWidth: true
                Layout.preferredHeight: contentHeight
                interactive: false
                model: App.variants
                currentIndex: App.variantIndex

                delegate: QQC.ItemDelegate {
                    id: row

                    required property int index
                    required property var model

                    width: variants.width
                    highlighted: row.index === App.variantIndex
                    implicitHeight: Kirigami.Units.gridUnit * 2.2

                    contentItem: RowLayout {
                        spacing: Kirigami.Units.smallSpacing

                        QQC.Label {
                            Layout.fillWidth: true
                            text: row.model.name
                            elide: Text.ElideRight
                        }
                        QQC.Label {
                            Layout.preferredWidth: Kirigami.Units.gridUnit * 3
                            horizontalAlignment: Text.AlignRight
                            text: row.model.resolution
                            opacity: 0.75
                        }
                        QQC.Label {
                            Layout.preferredWidth: Kirigami.Units.gridUnit * 4
                            horizontalAlignment: Text.AlignRight
                            text: row.model.sizeText
                        }
                        QQC.Label {
                            Layout.preferredWidth: Kirigami.Units.gridUnit * 3.5
                            horizontalAlignment: Text.AlignRight
                            text: row.model.reduction
                            opacity: 0.75
                        }
                    }

                    onClicked: App.selectVariant(row.index)
                    onDoubleClicked: App.requestPdfPreview(row.index, false)
                }
            }

            Kirigami.InlineMessage {
                Layout.fillWidth: true
                Layout.leftMargin: Kirigami.Units.smallSpacing
                Layout.rightMargin: Kirigami.Units.smallSpacing
                visible: App.variantDetails.length > 0
                text: App.variantDetails
                type: Kirigami.MessageType.Information
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: Kirigami.Units.smallSpacing
                Layout.rightMargin: Kirigami.Units.smallSpacing
                spacing: Kirigami.Units.smallSpacing

                QQC.Button {
                    Layout.fillWidth: true
                    text: qsTr("Generate PDF variants")
                    icon.name: "document-export"
                    enabled: App.reviewMode && !App.busy
                    onClicked: App.generateVariants()
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: Kirigami.Units.smallSpacing
                Layout.rightMargin: Kirigami.Units.smallSpacing
                Layout.bottomMargin: Kirigami.Units.smallSpacing
                spacing: Kirigami.Units.smallSpacing

                QQC.Button {
                    Layout.fillWidth: true
                    text: qsTr("Compress to target size…")
                    icon.name: "document-compress"
                    enabled: App.reviewMode && !App.busy
                    onClicked: App.openTargetProfile()
                }
                QQC.Button {
                    Layout.fillWidth: true
                    text: qsTr("Custom profile…")
                    icon.name: "configure"
                    enabled: App.reviewMode && !App.busy
                    onClicked: App.openCustomProfile()
                }
            }
        }
    }

    Kirigami.Separator { Layout.fillWidth: true }

    ColumnLayout {
        Layout.fillWidth: true
        Layout.margins: Kirigami.Units.smallSpacing
        spacing: Kirigami.Units.smallSpacing

        RowLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing

            QQC.Button {
                Layout.fillWidth: true
                text: qsTr("Save PDF…")
                icon.name: "document-save"
                highlighted: true
                enabled: App.reviewMode && !App.busy
                onClicked: App.requestSave(App.variantIndex)
            }
            QQC.ToolButton {
                icon.name: "document-open"
                text: qsTr("Open in default PDF viewer")
                display: QQC.AbstractButton.IconOnly
                enabled: App.reviewMode && !App.busy
                QQC.ToolTip.text: text
                QQC.ToolTip.visible: hovered
                onClicked: App.openSelectedInViewer()
            }
            QQC.ToolButton {
                icon.name: "kdepim-use-mail"
                text: qsTr("Compose email with attachment…")
                display: QQC.AbstractButton.IconOnly
                enabled: App.reviewMode && !App.busy
                QQC.ToolTip.text: text
                QQC.ToolTip.visible: hovered
                onClicked: App.requestAttachment()
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing

            QQC.Button {
                Layout.fillWidth: true
                text: qsTr("Save all variants…")
                icon.name: "document-save-as"
                enabled: App.reviewMode && !App.busy
                onClicked: App.requestSaveAll()
            }
            QQC.ToolButton {
                icon.name: "edit-copy"
                text: qsTr("Copy PDF file to clipboard")
                display: QQC.AbstractButton.IconOnly
                enabled: App.reviewMode && !App.busy
                QQC.ToolTip.text: text
                QQC.ToolTip.visible: hovered
                onClicked: App.copySelectedToClipboard()
            }
            QQC.ToolButton {
                icon.name: "folder-open"
                text: qsTr("Open containing folder")
                display: QQC.AbstractButton.IconOnly
                enabled: App.hasSession
                QQC.ToolTip.text: text
                QQC.ToolTip.visible: hovered
                onClicked: App.openFolder()
            }
        }
    }
}
