import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Dupleo

Item {
    id: pane

    property real zoom: 1.0

    Rectangle {
        anchors.fill: parent
        color: Kirigami.Theme.alternateBackgroundColor
    }

    Flickable {
        id: flick
        anchors.fill: parent
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        contentWidth: Math.max(width, sheet.width + Kirigami.Units.largeSpacing * 2)
        contentHeight: Math.max(height, sheet.height + Kirigami.Units.largeSpacing * 2)
        visible: App.pageCount > 0

        QQC.ScrollBar.vertical: QQC.ScrollBar {}
        QQC.ScrollBar.horizontal: QQC.ScrollBar {}

        Kirigami.ShadowedRectangle {
            id: sheet
            readonly property real fitted: Math.max(Kirigami.Units.gridUnit * 8,
                flick.width - Kirigami.Units.largeSpacing * 2)
            width: fitted * pane.zoom
            height: width / (App.landscape ? 1.414 : 0.7071)
            x: Math.max(Kirigami.Units.largeSpacing, (flick.contentWidth - width) / 2)
            y: Math.max(Kirigami.Units.largeSpacing, (flick.contentHeight - height) / 2)
            color: "white"
            radius: 2
            shadow.size: 12
            shadow.color: Qt.rgba(0, 0, 0, 0.28)
            shadow.yOffset: 3

            Image {
                anchors.fill: parent
                anchors.margins: Kirigami.Units.smallSpacing
                source: App.previewUrl
                fillMode: Image.PreserveAspectFit
                asynchronous: true
                cache: false
                smooth: true
            }

            QQC.Label {
                anchors.centerIn: parent
                visible: App.previewUrl.length === 0
                text: qsTr("Blank page")
                color: "#404040"
            }
        }
    }

    ColumnLayout {
        anchors.centerIn: parent
        width: Math.min(parent.width - Kirigami.Units.gridUnit * 4, Kirigami.Units.gridUnit * 26)
        spacing: Kirigami.Units.largeSpacing
        visible: App.pageCount === 0

        Kirigami.PlaceholderMessage {
            Layout.fillWidth: true
            icon.name: App.hasSession ? "scanner" : "image-x-generic"
            text: App.hasSession ? qsTr("No pages scanned yet") : qsTr("No document open")
            explanation: App.hasSession
                ? qsTr("Load the sheets into the feeder and start scanning.")
                : qsTr("Start a scan or import a document to begin.")
        }

        QQC.Button {
            Layout.alignment: Qt.AlignHCenter
            visible: App.hasSession && !App.busy
            text: App.primaryText.length > 0 ? App.primaryText : qsTr("Start scanning")
            icon.name: "media-playback-start"
            highlighted: true
            onClicked: App.startScanning()
        }
    }

    Kirigami.ShadowedRectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Kirigami.Units.gridUnit * 1.6
        visible: App.pageCount > 0
        width: zoomRow.implicitWidth + Kirigami.Units.largeSpacing * 2
        height: zoomRow.implicitHeight + Kirigami.Units.smallSpacing * 2
        color: Kirigami.Theme.backgroundColor
        radius: height / 2
        border.width: 1
        border.color: Qt.rgba(0, 0, 0, 0.12)
        shadow.size: 8
        shadow.color: Qt.rgba(0, 0, 0, 0.2)
        shadow.yOffset: 2

        RowLayout {
            id: zoomRow
            anchors.centerIn: parent
            spacing: 0

            QQC.ToolButton {
                icon.name: "zoom-out"
                text: qsTr("Zoom out")
                display: QQC.AbstractButton.IconOnly
                QQC.ToolTip.text: text
                QQC.ToolTip.visible: hovered
                onClicked: pane.zoom = Math.max(0.25, pane.zoom / 1.15)
            }
            QQC.Label {
                text: Math.round(pane.zoom * 100) + "%"
                opacity: 0.75
                Layout.minimumWidth: Kirigami.Units.gridUnit * 3
                horizontalAlignment: Text.AlignHCenter
            }
            QQC.ToolButton {
                icon.name: "zoom-fit-best"
                text: qsTr("Fit page")
                display: QQC.AbstractButton.IconOnly
                QQC.ToolTip.text: text
                QQC.ToolTip.visible: hovered
                onClicked: {
                    pane.zoom = 1.0
                    flick.contentX = 0
                    flick.contentY = 0
                }
            }
            QQC.ToolButton {
                icon.name: "zoom-in"
                text: qsTr("Zoom in")
                display: QQC.AbstractButton.IconOnly
                QQC.ToolTip.text: text
                QQC.ToolTip.visible: hovered
                onClicked: pane.zoom = Math.min(5.0, pane.zoom * 1.15)
            }
        }
    }
}
