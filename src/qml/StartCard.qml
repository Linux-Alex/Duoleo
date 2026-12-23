import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

QQC.AbstractButton {
    id: card

    property string iconName
    property string title
    property string subtitle

    implicitWidth: Kirigami.Units.gridUnit * 16
    implicitHeight: row.implicitHeight + Kirigami.Units.largeSpacing * 2

    background: Kirigami.ShadowedRectangle {
        color: card.hovered ? Kirigami.Theme.hoverColor : Kirigami.Theme.backgroundColor
        border.width: card.visualFocus ? 1 : 0
        border.color: Kirigami.Theme.focusColor
        radius: Kirigami.Units.cornerRadius
        shadow.size: 8
        shadow.color: Qt.rgba(0, 0, 0, 0.15)
        shadow.yOffset: 2
    }

    contentItem: RowLayout {
        id: row
        spacing: Kirigami.Units.largeSpacing

        Item {
            Layout.preferredWidth: Kirigami.Units.iconSizes.large * 1.6
            Layout.preferredHeight: Kirigami.Units.iconSizes.large * 1.6

            Kirigami.Icon {
                anchors.centerIn: parent
                source: card.iconName
                implicitWidth: Kirigami.Units.iconSizes.large
                implicitHeight: Kirigami.Units.iconSizes.large
                color: Kirigami.Theme.highlightColor
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0

            QQC.Label {
                Layout.fillWidth: true
                text: card.title
                font.bold: true
                elide: Text.ElideRight
            }
            QQC.Label {
                Layout.fillWidth: true
                text: card.subtitle
                opacity: 0.75
                wrapMode: Text.WordWrap
                font.pointSize: Kirigami.Theme.smallFont.pointSize
            }
        }
    }
}
