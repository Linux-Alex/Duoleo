import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Dupleo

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

        // The plugin keeps the two buttons reachable without leaving the page.
        Kirigami.ShadowedRectangle {
            Layout.fillWidth: true
            visible: !App.scannerConfigured
            implicitHeight: banner.implicitHeight + Kirigami.Units.largeSpacing * 2
            color: Kirigami.Theme.backgroundColor
            radius: Kirigami.Units.cornerRadius
            border.width: 1
            border.color: Kirigami.Theme.neutralTextColor
            shadow.size: 6
            shadow.color: Qt.rgba(0, 0, 0, 0.12)

            RowLayout {
                id: banner
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.margins: Kirigami.Units.largeSpacing
                spacing: Kirigami.Units.largeSpacing

                Kirigami.Icon {
                    source: "scanner"
                    color: Kirigami.Theme.neutralTextColor
                    implicitWidth: Kirigami.Units.iconSizes.medium
                    implicitHeight: Kirigami.Units.iconSizes.medium
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0

                    QQC.Label {
                        Layout.fillWidth: true
                        text: qsTr("No scanner is set up yet")
                        font.bold: true
                    }
                    QQC.Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        opacity: 0.75
                        text: qsTr("Dupleo needs to know which scanner and feeder source to use before it can scan.")
                    }
                }

                QQC.Button {
                    text: qsTr("Set up scanner")
                    icon.name: "scanner"
                    highlighted: true
                    onClicked: App.openScannerSetup()
                }
            }
        }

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
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            opacity: 0.7
            text: qsTr("Scan both sides of a stack through a single-sided document feeder and export an email-friendly PDF. Everything runs on this computer.")
        }

        QQC.Label {
            Layout.alignment: Qt.AlignHCenter
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            opacity: 0.65
            font.pointSize: Kirigami.Theme.smallFont.pointSize
            text: App.scannerSummary
        }

        GridLayout {
            Layout.alignment: Qt.AlignHCenter
            columns: landing.width > Kirigami.Units.gridUnit * 40 ? 2 : 1
            columnSpacing: Kirigami.Units.largeSpacing
            rowSpacing: Kirigami.Units.largeSpacing
            Layout.topMargin: Kirigami.Units.smallSpacing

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
