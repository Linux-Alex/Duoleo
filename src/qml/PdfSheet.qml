import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import QtQuick.Pdf
import org.kde.kirigami as Kirigami

QQC.Dialog {
    id: sheet

    property string selectedPath
    property string originalPath
    property string variantName
    property string originalLabel
    property int startPage: 0
    property real zoom: 1.0

    parent: QQC.Overlay.overlay
    x: Math.round((parent.width - width) / 2)
    y: Math.round((parent.height - height) / 2)
    width: Math.min(parent.width - Kirigami.Units.gridUnit * 2, Kirigami.Units.gridUnit * 90)
    height: Math.min(parent.height - Kirigami.Units.gridUnit * 2, Kirigami.Units.gridUnit * 55)
    modal: true
    closePolicy: QQC.Popup.CloseOnEscape

    function show(selected, original, name, page, originalTitle) {
        selectedPath = selected
        originalPath = original
        variantName = name
        originalLabel = originalTitle
        startPage = page
        open()
    }

    function goTo(page) {
        selectedView.goToPage(page)
        if (sheet.originalPath.length > 0)
            originalView.goToPage(page)
    }

    onOpened: {
        selectedView.goToPage(startPage)
        if (originalPath.length > 0)
            originalView.goToPage(startPage)
    }

    header: QQC.ToolBar {
        RowLayout {
            anchors.fill: parent
            spacing: Kirigami.Units.smallSpacing

            QQC.ToolButton {
                icon.name: "go-previous"
                text: qsTr("Previous page")
                display: QQC.AbstractButton.IconOnly
                QQC.ToolTip.text: text
                QQC.ToolTip.visible: hovered
                enabled: selectedView.currentPage > 0
                onClicked: sheet.goTo(selectedView.currentPage - 1)
            }
            QQC.ToolButton {
                icon.name: "go-next"
                text: qsTr("Next page")
                display: QQC.AbstractButton.IconOnly
                QQC.ToolTip.text: text
                QQC.ToolTip.visible: hovered
                enabled: selectedView.currentPage + 1 < selectedView.document.pageCount
                onClicked: sheet.goTo(selectedView.currentPage + 1)
            }
            QQC.Label {
                text: (selectedView.currentPage + 1) + " / " + Math.max(1, selectedView.document.pageCount)
            }

            Item { Layout.fillWidth: true }

            QQC.Label {
                text: sheet.variantName
                font.bold: true
            }

            QQC.ToolButton {
                icon.name: "zoom-out"
                text: qsTr("Zoom out")
                display: QQC.AbstractButton.IconOnly
                QQC.ToolTip.text: text
                QQC.ToolTip.visible: hovered
                onClicked: sheet.zoom = Math.max(0.25, sheet.zoom / 1.25)
            }
            QQC.ToolButton {
                icon.name: "zoom-in"
                text: qsTr("Zoom in")
                display: QQC.AbstractButton.IconOnly
                QQC.ToolTip.text: text
                QQC.ToolTip.visible: hovered
                onClicked: sheet.zoom = Math.min(6.0, sheet.zoom * 1.25)
            }
            QQC.ToolButton {
                icon.name: "zoom-fit-best"
                text: qsTr("Fit page")
                display: QQC.AbstractButton.IconOnly
                QQC.ToolTip.text: text
                QQC.ToolTip.visible: hovered
                onClicked: sheet.zoom = 1.0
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
            visible: sheet.originalPath.length > 0

            QQC.Label {
                text: sheet.originalLabel
                font.bold: true
            }

            PdfScrollablePageView {
                id: originalView
                Layout.fillWidth: true
                Layout.fillHeight: true
                document: PdfDocument { source: sheet.originalPath }
                renderScale: sheet.zoom
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Kirigami.Units.smallSpacing

            QQC.Label {
                visible: sheet.originalPath.length > 0
                text: sheet.variantName
                font.bold: true
            }

            PdfScrollablePageView {
                id: selectedView
                Layout.fillWidth: true
                Layout.fillHeight: true
                document: PdfDocument { source: sheet.selectedPath }
                renderScale: sheet.zoom
            }
        }
    }
}
