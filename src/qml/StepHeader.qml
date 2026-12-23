import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Dupleo

Item {
    id: header
    implicitHeight: layout.implicitHeight + Kirigami.Units.largeSpacing

    RowLayout {
        id: layout
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: Kirigami.Units.largeSpacing
        anchors.rightMargin: Kirigami.Units.largeSpacing
        spacing: Kirigami.Units.largeSpacing

        ColumnLayout {
            spacing: 0
            Layout.fillWidth: true

            QQC.Label {
                Layout.fillWidth: true
                text: App.stepDescription
                elide: Text.ElideRight
                opacity: 0.75
                font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.1
            }
        }

        QQC.ProgressBar {
            Layout.preferredWidth: Kirigami.Units.gridUnit * 12
            visible: App.busy
            from: 0
            to: App.progressMax > 0 ? App.progressMax : 100
            value: App.progressMax > 0 ? App.progressValue : 0
            indeterminate: App.progressMax <= 0
        }

        QQC.Label {
            visible: App.busy
            text: App.elapsedText
            opacity: 0.75
        }
    }
}
