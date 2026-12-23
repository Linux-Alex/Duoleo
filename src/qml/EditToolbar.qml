import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Dupleo

Rectangle {
    id: toolbar
    color: Kirigami.Theme.backgroundColor
    implicitHeight: row.implicitHeight + Kirigami.Units.smallSpacing

    Kirigami.Separator {
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
    }

    QQC.ScrollView {
        anchors.fill: parent
        contentHeight: row.implicitHeight
        QQC.ScrollBar.vertical.policy: QQC.ScrollBar.AlwaysOff

        RowLayout {
            id: row
            spacing: 0
            height: parent.height

            EditButton {
                iconName: "edit-undo"
                label: qsTr("Undo")
                shortcut: "Ctrl+Z"
                enabled: App.canUndo
                onClicked: App.undo()
            }
            EditButton {
                iconName: "edit-redo"
                label: qsTr("Redo")
                shortcut: "Ctrl+Shift+Z"
                enabled: App.canRedo
                onClicked: App.redo()
            }

            Rectangle {
                Layout.fillHeight: true
                Layout.preferredWidth: 1
                color: Kirigami.Theme.disabledTextColor
                opacity: 0.5
            }

            EditButton {
                iconName: "object-rotate-left"
                label: qsTr("Rotate selected counterclockwise")
                onClicked: App.rotateSelected(270)
            }
            EditButton {
                iconName: "object-rotate-right"
                label: qsTr("Rotate selected clockwise")
                shortcut: "Ctrl+R"
                onClicked: App.rotateSelected(90)
            }
            EditButton {
                iconName: "go-up"
                label: qsTr("Move selected up")
                onClicked: App.moveSelected(-1)
            }
            EditButton {
                iconName: "go-down"
                label: qsTr("Move selected down")
                onClicked: App.moveSelected(1)
            }

            Rectangle {
                Layout.fillHeight: true
                Layout.preferredWidth: 1
                color: Kirigami.Theme.disabledTextColor
                opacity: 0.5
            }

            EditButton {
                iconName: "edit-copy"
                label: qsTr("Duplicate selected")
                shortcut: "Ctrl+D"
                onClicked: App.duplicateSelected()
            }
            EditButton {
                iconName: "edit-delete"
                label: qsTr("Delete selected")
                shortcut: "Del"
                onClicked: App.deleteSelected()
            }
            EditButton {
                iconName: "insert-page"
                label: qsTr("Insert blank page")
                shortcut: "Ctrl+Ins"
                onClicked: App.insertBlankPage()
            }
            EditButton {
                iconName: "view-sort-ascending"
                label: qsTr("Reverse document order")
                onClicked: App.reverseOrder()
            }

            Rectangle {
                Layout.fillHeight: true
                Layout.preferredWidth: 1
                color: Kirigami.Theme.disabledTextColor
                opacity: 0.5
            }

            EditButton {
                iconName: "document-search"
                label: qsTr("Find suspected blank pages")
                onClicked: App.detectBlankPages()
            }
            EditButton {
                iconName: "checkbox"
                label: qsTr("Confirm selected as blank")
                onClicked: App.confirmBlankSelected()
            }
            EditButton {
                iconName: "edit-clear"
                label: qsTr("Remove confirmed blank pages")
                onClicked: App.removeConfirmedBlank()
            }

            Rectangle {
                Layout.fillHeight: true
                Layout.preferredWidth: 1
                color: Kirigami.Theme.disabledTextColor
                opacity: 0.5
            }

            EditButton {
                iconName: "view-refresh"
                label: qsTr("Rescan selected pages…")
                onClicked: App.requestRescan()
            }
            EditButton {
                iconName: "edit-rename"
                label: qsTr("Rename document…")
                shortcut: "F2"
                onClicked: App.requestRename()
            }
            EditButton {
                iconName: "transform-rotate"
                label: qsTr("Reconstruct with a different order…")
                onClicked: App.openOrderEditor()
            }

            Item { Layout.fillWidth: true }
        }
    }
}
