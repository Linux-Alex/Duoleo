#include "backend/controller.h"

#include "backend/support.h"

#include <QCoreApplication>
#include <QDir>
#include <QSettings>

namespace dupleo {

QString Controller::applicationVersion() const
{
    return QCoreApplication::applicationVersion();
}

void Controller::selectVariant(int index)
{
    setVariantIndex(index);
}

void Controller::requestSave(int index)
{
    if (!canWork()) {
        message(tr("Scan or import pages before exporting a PDF."));
        return;
    }
    emit saveDialogRequested(index, suggestedSavePath(index));
}

void Controller::requestSaveAll()
{
    if (!canWork())
        return;
    const QString folder = QSettings().value("export/directory", QDir::homePath()).toString();
    emit folderDialogRequested(folder);
}

void Controller::requestAttachment()
{
    if (!canWork()) {
        message(tr("Scan or import pages before exporting a PDF."));
        return;
    }
    emit saveDialogRequested(-1, suggestedAttachmentPath());
}

void Controller::requestImport()
{
    if (!canWork() && m_busy)
        return;
    emit importDialogRequested();
}

void Controller::requestRename()
{
    if (!canWork() || !m_session)
        return;
    emit renameRequested(m_session->title);
}

void Controller::openAssignment()
{
    if (!canWork() || !m_session || m_session->fronts.isEmpty())
        return;
    emit assignPagesRequested();
}

void Controller::openOrderEditor()
{
    if (!canWork() || !m_session)
        return;
    emit orderEditorRequested(false);
}

void Controller::openCustomProfile()
{
    if (!canWork() || !reviewMode())
        return;
    emit customProfileRequested();
}

void Controller::openTargetProfile()
{
    if (!canWork() || !reviewMode())
        return;
    emit targetEditorRequested();
}

void Controller::requestSettings()
{
    emit settingsRequested();
}

void Controller::requestAbout()
{
    emit aboutRequested();
}

void Controller::requestSessions()
{
    emit recoveryOffered();
}

QVariantMap Controller::customProfileNamed(const QString &name) const
{
    const QVariantMap saved = QSettings().value("compression/customProfiles").toMap();
    if (!saved.contains(name))
        return {};
    return saved.value(name).toMap();
}

void Controller::requestRescan()
{
    if (!canWork() || !reviewMode())
        return;
    const QList<int> rows = selectedRows();
    if (rows.isEmpty())
        return;
    if (!m_session->options.mock && m_session->options.device.isEmpty()) {
        m_afterSetup = [this] { requestRescan(); };
        emit scannerSetupRequested();
        return;
    }
    if (!m_session->options.mock) {
        auto setup = loadScanOptions();
        if (!setup.device.isEmpty()) {
            setup.landscape = m_session->options.landscape;
            m_session->options = setup;
            saveSession();
        }
    }
    ask(tr("Rescan selected pages"),
        tr("Load %1 replacement sides facing the scanner, in the same order as the selected page numbers. The scanner will replace those pages in order.").arg(rows.size()),
        tr("Rescan"), [this, rows] { scan("Scan", false, rows); });
}
}
