import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Dupleo

Kirigami.OverlaySheet {
    id: sheet

    property var fronts: []
    property var backs: []
    property var inspected: null

    title: qsTr("Assign front and back pages")

    onOpened: {
        const data = App.assignmentData()
        sheet.fronts = data.fronts
        sheet.backs = data.backs
        sheet.inspected = sheet.fronts.length > 0 ? sheet.fronts[0].page : null
    }

    function listOf(which) {
        return which === 0 ? sheet.fronts : sheet.backs
    }

    function store(which, value) {
        if (which === 0)
            sheet.fronts = value
        else
            sheet.backs = value
    }

    function movePage(which, row, delta) {
        const source = listOf(which)
        const target = row + delta
        if (target < 0 || target >= source.length)
            return
        const copy = source.slice()
        const swap = copy[row]
        copy[row] = copy[target]
        copy[target] = swap
        store(which, copy)
    }

    function removePage(which, row) {
        const copy = listOf(which).slice()
        copy.splice(row, 1)
        store(which, copy)
    }

    function insertBlank(which, row) {
        const copy = listOf(which).slice()
        const side = which === 0 ? "Front" : "Back"
        copy.splice(row + 1, 0, {
            side: side,
            blank: true,
            page: { file: "", side: side, rotation: 0, dpi: 300, suspected: true, confirmed: true }
        })
        store(which, copy)
    }

    component ColumnEditor: ColumnLayout {
        id: columnView

        required property int which
        required property string sideName
        required property var entries

        Layout.fillWidth: true
        Layout.alignment: Qt.AlignTop
        spacing: Kirigami.Units.smallSpacing

        QQC.Label {
            text: columnView.sideName + " · " + columnView.entries.length
            font.bold: true
        }

        QQC.ScrollView {
            Layout.fillWidth: true
            Layout.preferredHeight: Kirigami.Units.gridUnit * 22
            clip: true

            ListView {
                id: entriesView
                model: columnView.entries
                spacing: Kirigami.Units.smallSpacing

                delegate: Rectangle {
                    id: entry

                    required property var modelData
                    required property int index

                    width: entriesView.width
                    height: Kirigami.Units.gridUnit * 4.4
                    color: sheet.inspected === entry.modelData.page
                        ? Kirigami.Theme.highlightColor
                        : Kirigami.Theme.alternateBackgroundColor
                    border.width: 1
                    border.color: Kirigami.Theme.disabledTextColor
                    radius: 3

                    MouseArea {
                        anchors.fill: parent
                        onClicked: sheet.inspected = entry.modelData.page
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: Kirigami.Units.smallSpacing
                        spacing: Kirigami.Units.smallSpacing

                        Rectangle {
                            Layout.preferredWidth: Kirigami.Units.gridUnit * 4
                            Layout.preferredHeight: Kirigami.Units.gridUnit * 3
                            color: "white"

                            Image {
                                anchors.fill: parent
                                anchors.margins: 1
                                fillMode: Image.PreserveAspectFit
                                asynchronous: true
                                source: entry.modelData.blank ? "" : App.pageThumbnail(entry.modelData.page, 160)
                            }
                        }

                        QQC.Label {
                            Layout.fillWidth: true
                            text: entry.modelData.blank
                                ? qsTr("Blank")
                                : columnView.sideName + " " + (entry.index + 1)
                            elide: Text.ElideRight
                        }

                        QQC.ToolButton {
                            icon.name: "go-up"
                            text: qsTr("Move up")
                            display: QQC.AbstractButton.IconOnly
                            QQC.ToolTip.text: text
                            QQC.ToolTip.visible: hovered
                            onClicked: sheet.movePage(columnView.which, entry.index, -1)
                        }
                        QQC.ToolButton {
                            icon.name: "go-down"
                            text: qsTr("Move down")
                            display: QQC.AbstractButton.IconOnly
                            QQC.ToolTip.text: text
                            QQC.ToolTip.visible: hovered
                            onClicked: sheet.movePage(columnView.which, entry.index, 1)
                        }
                        QQC.ToolButton {
                            icon.name: "insert-page"
                            text: qsTr("Insert blank here")
                            display: QQC.AbstractButton.IconOnly
                            QQC.ToolTip.text: text
                            QQC.ToolTip.visible: hovered
                            onClicked: sheet.insertBlank(columnView.which, entry.index)
                        }
                        QQC.ToolButton {
                            icon.name: "edit-delete"
                            text: qsTr("Exclude page from pairing")
                            display: QQC.AbstractButton.IconOnly
                            QQC.ToolTip.text: text
                            QQC.ToolTip.visible: hovered
                            onClicked: sheet.removePage(columnView.which, entry.index)
                        }
                    }
                }
            }
        }
    }

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing
        Layout.preferredWidth: Kirigami.Units.gridUnit * 46

        QQC.Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            opacity: 0.8
            text: qsTr("Order the pages in each column. Each row makes one pair. Insert a blank at a missing position, then verify both sides before combining.")
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing

            ColumnEditor {
                which: 0
                sideName: qsTr("Front")
                entries: sheet.fronts
            }
            ColumnEditor {
                which: 1
                sideName: qsTr("Back")
                entries: sheet.backs
            }

            ColumnLayout {
                Layout.alignment: Qt.AlignTop
                spacing: Kirigami.Units.smallSpacing

                QQC.Label {
                    text: qsTr("Inspect")
                    font.bold: true
                }

                Rectangle {
                    Layout.preferredWidth: Kirigami.Units.gridUnit * 12
                    Layout.preferredHeight: Kirigami.Units.gridUnit * 9
                    color: "white"
                    border.width: 1
                    border.color: Kirigami.Theme.disabledTextColor

                    Image {
                        anchors.fill: parent
                        anchors.margins: 2
                        fillMode: Image.PreserveAspectFit
                        asynchronous: true
                        cache: false
                        source: sheet.inspected && sheet.inspected.file ? App.pageThumbnail(sheet.inspected, 700) : ""
                    }

                    QQC.Label {
                        anchors.centerIn: parent
                        visible: !sheet.inspected || !sheet.inspected.file
                        text: qsTr("Blank")
                        opacity: 0.6
                    }
                }
            }
        }
    }

    footer: RowLayout {
        spacing: Kirigami.Units.smallSpacing
        QQC.Label {
            visible: sheet.fronts.length !== sheet.backs.length
            color: Kirigami.Theme.negativeTextColor
            text: qsTr("Each front must have a back. Insert explicit blanks at missing positions before combining.")
        }
        Item { Layout.fillWidth: true }
        QQC.Button {
            text: qsTr("Cancel")
            onClicked: sheet.close()
        }
        QQC.Button {
            text: qsTr("Combine pages")
            icon.name: "dialog-ok"
            highlighted: true
            enabled: sheet.fronts.length > 0 && sheet.fronts.length === sheet.backs.length
            onClicked: {
                App.combineAssignment(sheet.fronts, sheet.backs)
                sheet.close()
            }
        }
    }
}
