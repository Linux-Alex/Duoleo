#include "backend/controller.h"

#include "backend/imageprovider.h"
#include "backend/support.h"
#include "export/export.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QMimeData>
#include <QPdfDocument>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QTimer>
#include <QTranslator>
#include <QUrl>
#include <algorithm>

namespace dupleo {

Controller::Controller(QObject *parent)
    : QObject(parent)
{
    const QSettings settings;
    m_custom = {settings.value("compression/customName", tr("Custom")).toString(),
                settings.value("compression/customDpi", 180).toInt(),
                settings.value("compression/customQuality", 72).toInt(),
                Colour(settings.value("compression/customColour", 0).toInt()),
                Codec(settings.value("compression/customCodec", 1).toInt())};
    m_target = {settings.value("compression/targetBytes", 5000000).toLongLong(),
                settings.value("compression/targetDpi", 120).toInt(),
                settings.value("compression/targetQuality", 45).toInt(),
                settings.value("compression/targetGray", false).toBool(),
                settings.value("compression/targetMono", false).toBool()};
    m_language = settings.value("ui/language", "system").toString();
    if (m_language != "system" && m_language != "en" && m_language != "sl" && m_language != "de")
        m_language = "system";

    m_elapsed.setInterval(1000);
    connect(&m_elapsed, &QTimer::timeout, this, [this] {
        ++m_seconds;
        emit changed();
        if (m_seconds % 10 == 0)
            diskSpace();
    });
    connect(&m_scanner, &ScannerSetup::applied, this, &Controller::scannerApplied);

    applyLanguage();
    diskSpace();
    resetVariants();
    refresh();
}

Controller::~Controller()
{
    if (m_cancel)
        *m_cancel = true;
}

QString Controller::windowTitle() const
{
    if (!m_session)
        return tr("Dupleo");
    return tr("%1 — Dupleo").arg(m_session->title + ".pdf");
}

QString Controller::elapsedText() const
{
    return tr("%1:%2 elapsed").arg(m_seconds / 60).arg(m_seconds % 60, 2, 10, QLatin1Char('0'));
}

const Pages &Controller::visiblePages() const
{
    static const Pages empty;
    if (!m_session)
        return empty;
    if (m_session->state == "review")
        return m_session->pages;
    if (m_session->state == "back" || m_session->state == "mismatch")
        return m_session->backs;
    return m_session->fronts;
}

void Controller::refresh()
{
    const bool loaded = bool(m_session);
    const bool ready = loaded && m_session->state == "review";
    const bool back = loaded && (m_session->state == "back" || m_session->state == "mismatch");
    const bool front = loaded && m_session->state == "front";
    const bool flipping = loaded && m_session->state == "flip";
    const bool mismatch = loaded && m_session->state == "mismatch";

    m_primaryVisible = loaded && !m_busy && !ready;
    m_secondaryVisible = !m_busy && ((front && !m_session->fronts.isEmpty()) || (back && !m_session->backs.isEmpty()));
    m_assignVisible = !m_busy && back;

    if (ready) {
        m_stepTitle = tr("Review and compress");
        m_stepDescription = tr("%1 pages").arg(m_session->pages.size());
    } else if (flipping) {
        m_stepTitle = tr("Flip the stack");
        m_stepDescription = tr("%1 front sides scanned").arg(m_session->fronts.size());
        m_primaryText = tr("Ready to scan backs");
    } else if (back) {
        m_stepTitle = mismatch ? tr("Resolve page counts") : tr("Scan back sides");
        m_stepDescription = tr("%1 fronts · %2 backs").arg(m_session->fronts.size()).arg(m_session->backs.size());
        m_primaryText = m_session->backs.isEmpty() ? tr("Scan backs") : tr("Scan additional backs");
        m_secondaryText = tr("Rescan backs…");
    } else if (front) {
        m_stepTitle = m_session->duplex ? tr("Scan front sides") : tr("Scan single-sided document");
        m_stepDescription = tr("%1 pages scanned").arg(m_session->fronts.size());
        m_primaryText = m_session->fronts.isEmpty() ? tr("Start scanning") : tr("Scan remaining sheets");
        m_secondaryText = tr("Use scanned pages");
    } else {
        m_stepTitle.clear();
        m_stepDescription.clear();
    }

    if (loaded) {
        const auto &options = m_session->options;
        const QString scanMode = options.mode == "Color" ? tr("Colour")
            : options.mode == "Gray" ? tr("Grayscale")
            : options.mode == "Lineart" ? tr("Black and white") : options.mode;
        m_documentSummary = tr("%1\n%2 pages\nA4 · %3\n%4")
            .arg(m_session->title + ".pdf")
            .arg(visiblePages().size())
            .arg(options.landscape ? tr("Landscape · 297 × 210 mm") : tr("Portrait · 210 × 297 mm"))
            .arg(m_session->fronts.isEmpty() && ready ? tr("Imported or edited pages")
                                                      : tr("%1 DPI · %2").arg(options.dpi).arg(scanMode));
    } else {
        m_documentSummary = tr("Scan or import a document to get started.");
    }

    updatePreview();
    refreshVariantDetails();
    emit changed();
}

void Controller::updatePreview()
{
    QString key;
    if (m_session && m_currentPage >= 0 && m_currentPage < m_pages.count()) {
        const Page &page = visiblePages().at(m_currentPage);
        key = m_session->directory + u'/' + page.file +
              QStringLiteral(":%1:%2").arg(page.rotation).arg(m_session->options.landscape);
    }
    if (key == m_previewKey)
        return;
    m_previewKey = key;
    m_previewUrl = key.isEmpty()
        ? QString{}
        : m_pages.data(m_pages.index(m_currentPage), PageModel::PreviewRole).toString();
}

void Controller::syncModel(int row)
{
    if (!m_session) {
        m_pages.setDocument({}, true);
        m_pages.setPages({});
        m_currentPage = -1;
        m_previewKey.clear();
        emit currentPageChanged();
        emit changed();
        return;
    }
    m_pages.setDocument(m_session->sources(), m_session->options.landscape);
    m_pages.setPages(visiblePages());
    const int wanted = row >= 0 ? row : m_currentPage;
    m_currentPage = m_pages.count() ? qBound(0, wanted, m_pages.count() - 1) : -1;
    if (m_currentPage >= 0)
        m_pages.setSelected(m_currentPage, true);
    m_previewKey.clear();
    emit currentPageChanged();
    emit changed();
}

void Controller::setCurrentPage(int row)
{
    const int clamped = m_pages.count() ? qBound(0, row, m_pages.count() - 1) : -1;
    if (clamped == m_currentPage)
        return;
    m_currentPage = clamped;
    emit currentPageChanged();
    refresh();
}

void Controller::setVariantIndex(int row)
{
    const int clamped = qBound(0, row, m_variantList.isEmpty() ? 0 : int(m_variantList.size()) - 1);
    if (clamped == m_variantIndex && !m_variantDetails.isEmpty())
        return;
    m_variantIndex = clamped;
    refreshVariantDetails();
    emit variantChanged();
}

void Controller::message(const QString &text, bool error)
{
    m_statusMessage = text;
    m_statusIsError = error;
    emit statusChanged();
}

void Controller::ask(const QString &title, const QString &text, const QString &accept, std::function<void()> action)
{
    m_askTitle = title;
    m_askText = text;
    m_askAcceptText = accept;
    m_pending = std::move(action);
    emit askChanged();
}

void Controller::answerConfirmation(bool accepted)
{
    if (!m_pending)
        return;
    auto action = std::move(m_pending);
    m_pending = nullptr;
    m_askTitle.clear();
    m_askText.clear();
    m_askAcceptText.clear();
    emit askChanged();
    if (accepted)
        action();
}

bool Controller::saveSession()
{
    if (!m_session)
        return false;
    QString error;
    if (m_session->save(&error))
        return true;
    message(tr("Session could not be saved: %1").arg(error), true);
    return false;
}

bool Controller::canWork() const
{
    return m_session && !m_busy;
}

bool Controller::begin(const QString &label)
{
    if (!canWork())
        return false;
    if (QStorageInfo(m_session->directory).bytesAvailable() < 64 * 1024 * 1024) {
        message(tr("Free at least 64 MB in the session workspace before continuing."), true);
        return false;
    }
    m_busy = true;
    m_cancel = std::make_shared<std::atomic_bool>(false);
    m_seconds = 0;
    m_scanned = 0;
    setProgress(0, 0);
    m_elapsed.start(1000);
    message(label);
    refresh();
    return true;
}

void Controller::end()
{
    m_elapsed.stop();
    m_busy = false;
    m_cancel.reset();
    refresh();
    if (m_closing)
        QTimer::singleShot(0, this, &Controller::closeRequested);
}

void Controller::setProgress(int value, int maximum)
{
    m_progressValue = value;
    m_progressMax = maximum;
    emit progressChanged();
}

void Controller::diskSpace()
{
    const QString path = m_session ? m_session->directory : QDir::homePath();
    const QStorageInfo disk(path);
    m_freeSpaceText = tr("%1 free").arg(formatSize(qMax<qint64>(0, disk.bytesAvailable())));
}

void Controller::requestClose()
{
    if (m_busy) {
        m_closing = true;
        if (m_cancel)
            *m_cancel = true;
        message(tr("Stopping the current operation and saving the session…"));
        return;
    }
    saveSession();
    emit closeRequested();
}

void Controller::startup(bool demo)
{
    Session::cleanCompleted(QSettings().value("sessions/cleanupDays", 0).toInt());
    if (demo) {
        newDemoScan();
        return;
    }
    for (const auto &path : Session::available()) {
        QFile file(QDir(path).filePath("session.json"));
        if (!file.open(QIODevice::ReadOnly))
            continue;
        if (!QJsonDocument::fromJson(file.readAll()).object()["completed"].toBool(true)) {
            emit recoveryOffered();
            return;
        }
    }
    // Nothing to recover and no scanner configured yet: the first thing the
    // application needs is a device to scan with.
    if (!scannerConfigured() && !QSettings().value("scanner/setupDismissed", false).toBool())
        emit scannerSetupRequested();
}
}
