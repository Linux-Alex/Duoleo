import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import QtQuick.Dialogs
import org.kde.kirigami as Kirigami
import Dupleo

Kirigami.ApplicationWindow {
    id: root

    title: App.windowTitle
    width: 1380
    height: 900
    minimumWidth: 940
    minimumHeight: 620

    pageStack.initialPage: Kirigami.Page {
        id: rootPage
        padding: 0
        title: App.hasSession ? App.stepTitle : "Dupleo"

        // Everything needed for the everyday flow sits in the header. The drawer
        // keeps the rest: calibration, saved sessions, settings, about and quit.
        actions: [
            Kirigami.Action {
                text: App.primaryText.length > 0 ? App.primaryText : qsTr("Start scanning")
                icon.name: "media-playback-start"
                visible: App.primaryVisible
                onTriggered: App.startScanning()
            },
            Kirigami.Action {
                text: qsTr("New scan")
                icon.name: "document-new"
                tooltip: qsTr("New manual duplex scan")
                shortcut: StandardKey.New
                visible: !App.primaryVisible
                enabled: !App.busy
                onTriggered: App.newDuplexScan()
            },
            Kirigami.Action {
                text: qsTr("Import…")
                icon.name: "document-open"
                tooltip: qsTr("Import PDF or images")
                enabled: !App.busy
                onTriggered: App.requestImport()
            },
            Kirigami.Action {
                text: qsTr("Scanner…")
                icon.name: "scanner"
                tooltip: qsTr("Scanner settings")
                enabled: !App.busy
                onTriggered: App.openScannerSetup()
            },
            Kirigami.Action {
                text: qsTr("Save PDF…")
                icon.name: "document-save"
                shortcut: StandardKey.Save
                visible: App.reviewMode && !App.busy
                onTriggered: App.requestSave(App.variantIndex)
            },
            Kirigami.Action {
                text: qsTr("Cancel")
                icon.name: "dialog-cancel"
                visible: App.busy
                onTriggered: App.cancelOperation()
            }
        ]

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            StepHeader {
                Layout.fillWidth: true
                visible: App.hasSession
            }

            StackLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: !App.hasSession ? 0 : (App.state === "flip" && !App.busy ? 1 : 2)

                LandingView {
                    onNewDuplexScan: App.newDuplexScan()
                    onNewSimplexScan: App.newSimplexScan()
                    onImportRequested: importDialog.open()
                    onDemoRequested: App.newDemoScan()
                }
                FlipView {}
                WorkView {}
            }

            StatusFooter {
                Layout.fillWidth: true
                visible: App.statusMessage.length > 0
            }
        }
    }

    Connections {
        target: App
        function onScannerSetupRequested() { scannerSheet.open() }
        function onRecoveryOffered() { sessionsSheet.open() }
        function onOrderEditorRequested(calibrating) {
            orderSheet.calibrating = calibrating
            orderSheet.open()
        }
        function onAssignPagesRequested() { assignSheet.open() }
        function onTargetEditorRequested() { targetSheet.open() }
        function onCustomProfileRequested() { customSheet.open() }
        function onPdfPreviewRequested() { pdfSheet.open() }
        function onSaveDialogRequested(index, proposal) {
            if (index < 0) {
                attachmentDialog.selectedFile = proposal
                attachmentDialog.open()
            } else {
                saveDialog.variantIndex = index
                saveDialog.selectedFile = proposal
                saveDialog.open()
            }
        }
        function onFolderDialogRequested(proposal) {
            folderDialog.currentFolder = proposal
            folderDialog.open()
        }
        function onImportDialogRequested() { importDialog.open() }
        function onRenameRequested(current) { renameSheet.openWith(current) }
        function onSettingsRequested() { settingsSheet.open() }
        function onAboutRequested() { aboutSheet.open() }
        function onCloseRequested() { root.close() }
    }

    globalDrawer: Kirigami.GlobalDrawer {
        title: "Dupleo"
        titleIcon: "qrc:/icons/dupleo.svg"
        actions: [
            Kirigami.Action {
                text: qsTr("New manual duplex scan")
                icon.name: "document-new"
                shortcut: StandardKey.New
                onTriggered: App.newDuplexScan()
            },
            Kirigami.Action {
                text: qsTr("New single-sided scan")
                icon.name: "document-new"
                onTriggered: App.newSimplexScan()
            },
            Kirigami.Action {
                text: qsTr("Import PDF or images…")
                icon.name: "document-open"
                shortcut: StandardKey.Open
                onTriggered: App.requestImport()
            },
            Kirigami.Action {
                text: qsTr("Try a sample scan")
                icon.name: "media-playback-start"
                onTriggered: App.newDemoScan()
            },
            Kirigami.Action { separator: true },
            Kirigami.Action {
                text: qsTr("Scanner settings…")
                icon.name: "scanner"
                enabled: !App.busy
                onTriggered: App.openScannerSetup()
            },
            Kirigami.Action {
                text: qsTr("Calibrate manual duplex…")
                icon.name: "measure"
                enabled: !App.busy
                onTriggered: calibrationDialog.open()
            },
            Kirigami.Action {
                text: qsTr("Saved sessions…")
                icon.name: "document-multiple"
                enabled: !App.busy
                onTriggered: App.requestSessions()
            },
            Kirigami.Action { separator: true },
            Kirigami.Action {
                text: qsTr("Settings…")
                icon.name: "settings-configure"
                shortcut: StandardKey.Preferences
                onTriggered: App.requestSettings()
            },
            Kirigami.Action {
                text: qsTr("About Dupleo")
                icon.name: "help-about"
                onTriggered: App.requestAbout()
            },
            Kirigami.Action {
                text: qsTr("Quit")
                icon.name: "application-exit"
                shortcut: StandardKey.Quit
                onTriggered: App.requestClose()
            }
        ]
    }

    FileDialog {
        id: importDialog
        title: qsTr("Import PDF or image files")
        fileMode: FileDialog.OpenFiles
        nameFilters: [
            qsTr("Documents and images (*.pdf *.png *.jpg *.jpeg *.tif *.tiff *.bmp *.webp *.gif *.pnm *.ppm *.pgm *.pbm)"),
            qsTr("All files (*)")
        ]
        onAccepted: {
            const urls = []
            for (let i = 0; i < selectedFiles.length; ++i)
                urls.push(selectedFiles[i].toString())
            App.importFiles(urls)
        }
    }

    FileDialog {
        id: saveDialog
        property int variantIndex: 3
        title: qsTr("Save PDF")
        fileMode: FileDialog.SaveFile
        nameFilters: [qsTr("PDF documents (*.pdf)")]
        onAccepted: App.savePdfTo(variantIndex, selectedFile.toString(), false)
    }

    FileDialog {
        id: attachmentDialog
        title: qsTr("Save attachment for your email client")
        fileMode: FileDialog.SaveFile
        nameFilters: [qsTr("PDF documents (*.pdf)")]
        onAccepted: App.composeEmailTo(selectedFile.toString(), false)
    }

    FolderDialog {
        id: folderDialog
        title: qsTr("Save all PDF variants")
        onAccepted: App.saveAllTo(selectedFolder.toString(), false)
    }

    Kirigami.PromptDialog {
        id: askDialog
        visible: App.askPending
        title: App.askTitle
        subtitle: App.askText
        preferredWidth: Kirigami.Units.gridUnit * 26
        maximumWidth: Kirigami.Units.gridUnit * 30
        standardButtons: Kirigami.Dialog.NoButton
        closePolicy: QQC.Popup.CloseOnEscape
        customFooterActions: [
            Kirigami.Action {
                text: App.askAcceptText
                icon.name: "dialog-ok"
                onTriggered: App.answerConfirmation(true)
            },
            Kirigami.Action {
                text: qsTr("Cancel")
                icon.name: "dialog-cancel"
                onTriggered: App.answerConfirmation(false)
            }
        ]
    }

    Kirigami.PromptDialog {
        id: calibrationDialog
        preferredWidth: Kirigami.Units.gridUnit * 26
        maximumWidth: Kirigami.Units.gridUnit * 30
        title: qsTr("Manual duplex calibration")
        subtitle: qsTr("Use two or three A4 sheets. Write a large page number and an arrow pointing to the top of each side. Put 1 and 2 on the first sheet, 3 and 4 on the second, and 5 and 6 on the third if used. Load the odd sides for the first pass, then flip the stack as shown. After scanning, choose the order and rotations that make the preview read 1, 2, 3, 4 and optionally 5, 6 upright.")
        standardButtons: Kirigami.Dialog.NoButton
        customFooterActions: [
            Kirigami.Action {
                text: qsTr("Start calibration")
                icon.name: "dialog-ok"
                onTriggered: App.startCalibration()
            },
            Kirigami.Action {
                text: qsTr("Cancel")
                icon.name: "dialog-cancel"
                onTriggered: calibrationDialog.close()
            }
        ]
    }

    ScannerSheet { id: scannerSheet }
    SessionsSheet { id: sessionsSheet }
    SettingsSheet { id: settingsSheet }
    OrderSheet { id: orderSheet }
    AssignSheet { id: assignSheet }
    TargetSheet { id: targetSheet }
    CustomSheet { id: customSheet }
    PdfSheet { id: pdfSheet }
    AboutSheet { id: aboutSheet }
    RenameSheet { id: renameSheet }
}
