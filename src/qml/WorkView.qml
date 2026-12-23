import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Dupleo

Item {
    id: work

    RowLayout {
        anchors.fill: parent
        spacing: 0

        PageList {
            Layout.fillWidth: false
            Layout.fillHeight: true
            Layout.preferredWidth: Kirigami.Units.gridUnit * 16
            Layout.minimumWidth: Kirigami.Units.gridUnit * 11
            Layout.maximumWidth: Kirigami.Units.gridUnit * 22
        }

        Rectangle {
            Layout.fillHeight: true
            Layout.preferredWidth: 1
            color: Kirigami.Theme.disabledTextColor
            opacity: 0.5
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            EditToolbar {
                Layout.fillWidth: true
                visible: App.reviewMode
            }

            PreviewPane {
                Layout.fillWidth: true
                Layout.fillHeight: true
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: Kirigami.Units.smallSpacing
                Layout.bottomMargin: Kirigami.Units.smallSpacing
                visible: App.secondaryVisible || App.assignVisible
                spacing: Kirigami.Units.smallSpacing

                Item { Layout.fillWidth: true }
                QQC.Button {
                    text: App.secondaryText
                    visible: App.secondaryVisible
                    onClicked: App.secondaryAction()
                }
                QQC.Button {
                    text: qsTr("Assign pages…")
                    visible: App.assignVisible
                    onClicked: App.openAssignment()
                }
                Item { Layout.fillWidth: true }
            }
        }

        Rectangle {
            Layout.fillHeight: true
            Layout.preferredWidth: 1
            color: Kirigami.Theme.disabledTextColor
            opacity: 0.5
        }

        VariantPanel {
            Layout.fillWidth: false
            Layout.fillHeight: true
            Layout.preferredWidth: Kirigami.Units.gridUnit * 22
            Layout.minimumWidth: Kirigami.Units.gridUnit * 17
            Layout.maximumWidth: Kirigami.Units.gridUnit * 28
        }
    }
}
