import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Dupleo

Kirigami.OverlaySheet {
    id: sheet

    property var sessions: []
    property int pendingDelete: -1

    title: qsTr("Saved scan sessions")
    onOpened: sessions = App.savedSessions(false)

    Connections {
        target: App
        function onChanged() { if (sheet.visible) sheet.sessions = App.savedSessions(false) }
    }

    QQC.ScrollView {
        Layout.fillWidth: true
        Layout.preferredWidth: Kirigami.Units.gridUnit * 28
        Layout.preferredHeight: Math.min(Kirigami.Units.gridUnit * 24,
            Math.max(Kirigami.Units.gridUnit * 6, list.contentHeight))

        ListView {
            id: list
            model: sheet.sessions
            clip: true
            spacing: Kirigami.Units.smallSpacing

            delegate: RowLayout {
                id: entry
                required property var modelData
                required property int index

                width: list.width
                spacing: Kirigami.Units.smallSpacing

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0

                    QQC.Label {
                        Layout.fillWidth: true
                        text: entry.modelData.title
                        elide: Text.ElideRight
                        font.bold: entry.modelData.current
                    }
                    QQC.Label {
                        Layout.fillWidth: true
                        text: entry.modelData.modified + (entry.modelData.completed ? " · " + qsTr("Finished") : " · " + qsTr("In progress"))
                        opacity: 0.7
                        font.pointSize: Kirigami.Theme.smallFont.pointSize
                    }
                }

                QQC.Button {
                    text: qsTr("Restore")
                    icon.name: "document-open"
                    enabled: !entry.modelData.current
                    onClicked: {
                        App.restoreSession(entry.modelData.path)
                        sheet.close()
                    }
                }
                QQC.ToolButton {
                    icon.name: "edit-delete"
                    text: qsTr("Delete session…")
                    display: QQC.AbstractButton.IconOnly
                    QQC.ToolTip.text: text
                    QQC.ToolTip.visible: hovered
                    onClicked: {
                        sheet.pendingDelete = entry.index
                        deleteDialog.open()
                    }
                }
            }
        }
    }

    Kirigami.PlaceholderMessage {
        Layout.fillWidth: true
        Layout.preferredWidth: Kirigami.Units.gridUnit * 28
        visible: sheet.sessions.length === 0
        icon.name: "document-multiple"
        text: qsTr("There are no saved sessions.")
    }

    footer: RowLayout {
        Item { Layout.fillWidth: true }
        QQC.Button {
            text: qsTr("Close")
            onClicked: sheet.close()
        }
    }

    Kirigami.PromptDialog {
        id: deleteDialog
        title: qsTr("Delete session")
        subtitle: qsTr("Permanently delete the scanned images and cached PDFs for this session?")
        standardButtons: Kirigami.Dialog.NoButton
        customFooterActions: [
            Kirigami.Action {
                text: qsTr("Delete session")
                icon.name: "edit-delete"
                onTriggered: {
                    const sessions = App.savedSessions(false)
                    if (sheet.pendingDelete >= 0 && sheet.pendingDelete < sessions.length)
                        App.deleteSession(sessions[sheet.pendingDelete].path)
                    sheet.pendingDelete = -1
                    deleteDialog.close()
                }
            },
            Kirigami.Action {
                text: qsTr("Cancel")
                icon.name: "dialog-cancel"
                onTriggered: {
                    sheet.pendingDelete = -1
                    deleteDialog.close()
                }
            }
        ]
    }
}
