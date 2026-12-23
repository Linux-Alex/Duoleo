import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Dupleo

Item {
    id: flipView

    ColumnLayout {
        anchors.centerIn: parent
        width: Math.min(parent.width - Kirigami.Units.gridUnit * 4, Kirigami.Units.gridUnit * 36)
        spacing: Kirigami.Units.largeSpacing

        QQC.Label {
            Layout.alignment: Qt.AlignHCenter
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: qsTr("Remove the scanned documents, flip the entire stack and place it back into the document feeder.")
            font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.4
        }

        FlipIllustration {
            Layout.fillWidth: true
            Layout.preferredHeight: Kirigami.Units.gridUnit * 9
        }

        QQC.Label {
            Layout.alignment: Qt.AlignHCenter
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            opacity: 0.75
            text: qsTr("Turn the whole stack over together and reload it without changing the order of the sheets.")
        }

        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            spacing: Kirigami.Units.largeSpacing

            QQC.Button {
                text: qsTr("Ready to scan backs")
                icon.name: "media-playback-start"
                highlighted: true
                onClicked: App.startScanning()
            }
            QQC.Button {
                text: qsTr("Use scanned pages")
                icon.name: "document-edit"
                visible: !App.hasSession || App.secondaryVisible
                onClicked: App.secondaryAction()
            }
        }
    }
}
