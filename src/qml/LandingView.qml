import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Item {
    id: landing

    signal newDuplexScan()
    signal newSimplexScan()
    signal importRequested()
    signal demoRequested()

    ColumnLayout {
        anchors.centerIn: parent
        width: Math.min(parent.width - Kirigami.Units.gridUnit * 4, Kirigami.Units.gridUnit * 34)
        spacing: Kirigami.Units.largeSpacing

        Image {
            Layout.alignment: Qt.AlignHCenter
            source: "qrc:/icons/dupleo.svg"
            sourceSize.width: Kirigami.Units.iconSizes.huge * 2
            sourceSize.height: Kirigami.Units.iconSizes.huge * 2
            Layout.preferredWidth: Kirigami.Units.iconSizes.huge * 2
            Layout.preferredHeight: Kirigami.Units.iconSizes.huge * 2
        }

        QQC.Label {
            Layout.alignment: Qt.AlignHCenter
            text: "Dupleo"
            font.pointSize: Kirigami.Theme.defaultFont.pointSize * 2.4
            font.bold: true
        }

        QQC.Label {
            Layout.alignment: Qt.AlignHCenter
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: qsTr("Scan. Flip. Combine. Compress.")
            opacity: 0.8
            font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.2
        }

        QQC.Label {
            Layout.alignment: Qt.AlignHCenter
            Layout.fillWidth: true
            Layout.topMargin: Kirigami.Units.smallSpacing
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            opacity: 0.7
            text: qsTr("Scan both sides of a stack through a single-sided document feeder and export an email-friendly PDF. Everything runs on this computer.")
        }

        Item { height: Kirigami.Units.largeSpacing * 2 }

        GridLayout {
            Layout.alignment: Qt.AlignHCenter
            columns: landing.width > Kirigami.Units.gridUnit * 40 ? 2 : 1
            columnSpacing: Kirigami.Units.largeSpacing
            rowSpacing: Kirigami.Units.largeSpacing

            StartCard {
                iconName: "document-new"
                title: qsTr("New manual duplex scan")
                subtitle: qsTr("Scan the fronts, flip the stack, scan the backs")
                onClicked: landing.newDuplexScan()
            }
            StartCard {
                iconName: "document-new"
                title: qsTr("New single-sided scan")
                subtitle: qsTr("Scan one side of every sheet")
                onClicked: landing.newSimplexScan()
            }
            StartCard {
                iconName: "document-open"
                title: qsTr("Import PDF or images")
                subtitle: qsTr("Continue from a PDF, photo or scan")
                onClicked: landing.importRequested()
            }
            StartCard {
                iconName: "media-playback-start"
                title: qsTr("Try a sample scan")
                subtitle: qsTr("Use a virtual feeder with five sheets")
                onClicked: landing.demoRequested()
            }
        }
    }
}
