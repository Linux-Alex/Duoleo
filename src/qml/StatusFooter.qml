import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Dupleo

Rectangle {
    id: footer
    color: Kirigami.Theme.alternateBackgroundColor
    implicitHeight: layout.implicitHeight + Kirigami.Units.smallSpacing * 2

    Kirigami.Separator {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
    }

    RowLayout {
        id: layout
        anchors.fill: parent
        anchors.leftMargin: Kirigami.Units.largeSpacing
        anchors.rightMargin: Kirigami.Units.largeSpacing
        spacing: Kirigami.Units.largeSpacing

        Kirigami.Icon {
            source: App.statusIsError ? "dialog-warning" : "dialog-information"
            color: App.statusIsError ? Kirigami.Theme.negativeTextColor : Kirigami.Theme.textColor
            implicitWidth: Kirigami.Units.iconSizes.smallMedium
            implicitHeight: Kirigami.Units.iconSizes.smallMedium
        }

        QQC.Label {
            Layout.fillWidth: true
            text: App.statusMessage
            elide: Text.ElideRight
            color: App.statusIsError ? Kirigami.Theme.negativeTextColor : Kirigami.Theme.textColor
        }

        QQC.Label {
            text: App.freeSpaceText
            opacity: 0.7
        }
    }
}
