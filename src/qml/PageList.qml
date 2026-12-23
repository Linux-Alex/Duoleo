import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Dupleo

ColumnLayout {
    id: panel
    spacing: 0

    RowLayout {
        Layout.fillWidth: true
        Layout.leftMargin: Kirigami.Units.largeSpacing
        Layout.rightMargin: Kirigami.Units.largeSpacing
        Layout.topMargin: Kirigami.Units.smallSpacing
        Layout.bottomMargin: Kirigami.Units.smallSpacing

        QQC.Label {
            text: qsTr("Pages")
            font.bold: true
        }
        Item { Layout.fillWidth: true }
        QQC.Label {
            text: App.pageCount
            opacity: 0.7
        }
    }

    Kirigami.Separator { Layout.fillWidth: true }

    QQC.ScrollView {
        Layout.fillWidth: true
        Layout.fillHeight: true

        ListView {
            id: list
            clip: true
            spacing: Kirigami.Units.smallSpacing
            topMargin: Kirigami.Units.smallSpacing
            bottomMargin: Kirigami.Units.smallSpacing
            model: App.pages
            currentIndex: App.currentPage

            delegate: QQC.ItemDelegate {
                id: entry

                required property int index
                required property var model

                readonly property bool active: entry.index === App.currentPage
                readonly property bool marked: entry.model.selected

                highlighted: entry.active || entry.marked
                width: list.width
                implicitHeight: Kirigami.Units.gridUnit * 5.5

                contentItem: RowLayout {
                    spacing: Kirigami.Units.smallSpacing

                    Rectangle {
                        Layout.preferredWidth: Kirigami.Units.gridUnit * 5.5
                        Layout.preferredHeight: Kirigami.Units.gridUnit * 4
                        color: "white"
                        border.width: 1
                        border.color: Kirigami.Theme.disabledTextColor

                        Image {
                            anchors.fill: parent
                            anchors.margins: 1
                            source: entry.model.thumbnail.length > 0 ? entry.model.thumbnail : ""
                            fillMode: Image.PreserveAspectFit
                            asynchronous: true
                            cache: true
                            smooth: true
                        }

                        QQC.Label {
                            anchors.centerIn: parent
                            visible: entry.model.blank
                            text: qsTr("Blank")
                            font.pointSize: Kirigami.Theme.smallFont.pointSize
                            opacity: 0.6
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0

                        QQC.Label {
                            Layout.fillWidth: true
                            text: entry.model.label
                            font.bold: true
                            elide: Text.ElideRight
                        }

                        QQC.Label {
                            Layout.fillWidth: true
                            visible: entry.model.suspected || entry.model.confirmed
                            text: entry.model.confirmed ? qsTr("Confirmed blank")
                                : entry.model.suspected ? qsTr("Review blank") : ""
                            color: Kirigami.Theme.neutralTextColor
                            font.pointSize: Kirigami.Theme.smallFont.pointSize
                            elide: Text.ElideRight
                        }
                    }

                    Kirigami.Icon {
                        visible: entry.model.suspected && !entry.model.confirmed
                        source: "dialog-warning"
                        color: Kirigami.Theme.neutralTextColor
                        implicitWidth: Kirigami.Units.iconSizes.small
                        implicitHeight: Kirigami.Units.iconSizes.small
                    }
                }

                onClicked: function(mouse) {
                    const toggle = (mouse.modifier & Qt.ControlModifier) !== 0
                    const range = (mouse.modifier & Qt.ShiftModifier) !== 0
                    App.selectPage(entry.index, toggle, range)
                }
            }
        }
    }

    Kirigami.PlaceholderMessage {
        Layout.alignment: Qt.AlignHCenter
        Layout.fillWidth: true
        Layout.topMargin: Kirigami.Units.largeSpacing * 2
        visible: App.pageCount === 0
        icon.name: "image-x-generic"
        text: qsTr("No pages yet")
        explanation: qsTr("Scan or import a document to fill this list.")
    }
}
