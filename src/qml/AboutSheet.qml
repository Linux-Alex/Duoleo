import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Dupleo

Kirigami.OverlaySheet {
    id: sheet

    title: qsTr("About Dupleo")

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing
        Layout.preferredWidth: Kirigami.Units.gridUnit * 28

        RowLayout {
            spacing: Kirigami.Units.largeSpacing

            Image {
                source: "qrc:/icons/dupleo.svg"
                sourceSize.width: Kirigami.Units.iconSizes.huge
                sourceSize.height: Kirigami.Units.iconSizes.huge
                Layout.preferredWidth: Kirigami.Units.iconSizes.huge
                Layout.preferredHeight: Kirigami.Units.iconSizes.huge
            }

            ColumnLayout {
                spacing: 0
                QQC.Label {
                    text: "Dupleo " + App.applicationVersion
                    font.bold: true
                    font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.3
                }
                QQC.Label {
                    text: qsTr("Scan. Flip. Combine. Compress.")
                    opacity: 0.75
                }
            }
        }

        QQC.Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: qsTr("Manual duplex scanning and PDF compression for KDE Plasma and other Linux desktops. Documents are processed locally.")
        }

        QQC.Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            opacity: 0.7
            text: qsTr("Built with Qt, Kirigami and SANE.")
        }
    }

    footer: RowLayout {
        Item { Layout.fillWidth: true }
        QQC.Button {
            text: qsTr("Close")
            onClicked: sheet.close()
        }
    }
}
