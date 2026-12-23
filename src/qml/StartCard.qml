import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

QQC.AbstractButton {
    id: card

    property string iconName
    property string title
    property string subtitle

    // On hover the whole card inverts to the highlight colour, so the icon and
    // the labels have to switch to the highlighted text colour with it.
    readonly property bool inverted: card.hovered || card.visualFocus || card.down
    readonly property color foreground: inverted ? Kirigami.Theme.highlightedTextColor : Kirigami.Theme.textColor
    readonly property color accent: inverted ? Kirigami.Theme.highlightedTextColor : Kirigami.Theme.highlightColor

    implicitWidth: Kirigami.Units.gridUnit * 16
    implicitHeight: row.implicitHeight + Kirigami.Units.largeSpacing * 2

    background: Kirigami.ShadowedRectangle {
        color: card.inverted ? Kirigami.Theme.highlightColor : Kirigami.Theme.backgroundColor
        border.width: card.visualFocus ? 1 : 0
        border.color: Kirigami.Theme.focusColor
        radius: Kirigami.Units.cornerRadius
        shadow.size: card.inverted ? 12 : 8
        shadow.color: Qt.rgba(0, 0, 0, 0.15)
        shadow.yOffset: card.inverted ? 4 : 2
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
                color: card.accent
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0

            QQC.Label {
                Layout.fillWidth: true
                text: card.title
                color: card.foreground
                font.bold: true
                elide: Text.ElideRight
            }
            QQC.Label {
                Layout.fillWidth: true
                text: card.subtitle
                color: card.foreground
                opacity: 0.8
                wrapMode: Text.WordWrap
                font.pointSize: Kirigami.Theme.smallFont.pointSize
            }
        }
    }
}
