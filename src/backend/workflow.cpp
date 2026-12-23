#include "backend/controller.h"

#include "backend/imageprovider.h"
#include "backend/support.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonObject>
#include <QSettings>
#include <QStorageInfo>
#include <algorithm>

namespace dupleo {

void Controller::newDuplexScan() { newScan(true, false, false); }
void Controller::newSimplexScan() { newScan(false, false, false); }
void Controller::newDemoScan() { newScan(true, true, false); }
void Controller::startCalibration() { newScan(true, false, true); }

void Controller::openScannerSetup()
{
    if (m_busy)
        return;
    emit scannerSetupRequested();
}

void Controller::scannerApplied()
{
    QSettings().setValue("scanner/setupDismissed", false);
    refresh();
    if (!m_afterSetup)
        return;
    auto action = std::move(m_afterSetup);
    m_afterSetup = nullptr;
    action();
}

void Controller::newScan(bool duplex, bool mock, bool calibrationRun)
{
    if (m_busy)
        return;
    auto options = loadScanOptions();
    if (mock) {
        options = ScanOptions{};
        options.mock = true;
        options.source = "ADF";
        options.dpi = 300;
    } else if (options.device.isEmpty()) {
        m_afterSetup = [this, duplex, mock, calibrationRun] { newScan(duplex, mock, calibrationRun); };
        emit scannerSetupRequested();
        return;
    }
    const QString source = options.source.toLower();
    if (duplex && !source.contains("adf") && !source.contains("feeder")) {
        message(tr("Manual duplex scanning requires a document feeder. Choose an ADF source in Scanner Settings."), true);
        return;
    }
    QString error;
    auto created = Session::create(options, duplex, &error);
    if (!created) {
        message(error, true);
        return;
    }
    m_session = std::move(created);
    m_session->title = mock ? tr("Sample manual duplex")
        : calibrationRun ? tr("Scanner calibration") : tr("Untitled scan");
    if (calibrationRun)
        m_session->options.order = {};
    m_calibrating = calibrationRun;
    m_session->calibration = calibrationRun;
    m_mockSheets = 5;
    m_undo.clear();
    m_redo.clear();
    m_lastExport.clear();
    saveSession();
    resetVariants();
    syncModel(0);
    refresh();
    message(mock ? tr("The sample uses a virtual feeder. Select Start scanning to begin.")
                 : tr("Load the sheets into the selected scanner, then start scanning."));
}

void Controller::startScanning()
{
    if (!canWork())
        return;
    if (m_session->state == "front")
        scan(m_session->duplex ? "Front" : "Scan", !m_session->fronts.isEmpty());
    else if (m_session->state == "flip" || m_session->state == "back" || m_session->state == "mismatch")
        scan("Back", !m_session->backs.isEmpty());
}

void Controller::secondaryAction()
{
    if (!canWork())
        return;
    if (m_session->state == "mismatch" || m_session->state == "back") {
        if (!m_session->backs.isEmpty()) {
            ask(tr("Rescan back sides"), tr("Replace the current back-side pass? The front sides are saved."),
                tr("Rescan"), [this] { scan("Back"); });
            return;
        }
        scan("Back");
    } else if (m_session->duplex) {
        m_session->state = "flip";
        saveSession();
        refresh();
    } else {
        m_session->pages = m_session->fronts;
        readyDocument();
    }
}

void Controller::cancelOperation()
{
    if (!m_cancel)
        return;
    *m_cancel = true;
    message(tr("Cancelling…"));
}

void Controller::scan(const QString &side, bool append, QList<int> replace)
{
    if (!begin(side == "Back" ? tr("Scanning back sides…")
        : side == "Front" ? tr("Scanning front sides…") : tr("Scanning pages…")))
        return;
    auto &pass = side == "Back" ? m_session->backs : m_session->fronts;
    if (replace.isEmpty()) {
        if (!append)
            pass.clear();
        m_session->state = side == "Back" ? "back" : "front";
    } else {
        m_undo.append(m_session->pages);
        m_redo.clear();
        m_session->completed = false;
    }
    m_session->acquisition = uniqueName({});
    if (!saveSession()) {
        end();
        message(tr("Could not save the acquisition state. Free space or check session permissions."), true);
        return;
    }
    syncModel();
    const int limit = replace.isEmpty() ? 0 : int(replace.size());
    ScanRequest request{m_session->options, m_session->sources(), side, limit, m_mockSheets,
                        append && replace.isEmpty() ? int(pass.size()) : 0, {}};
    const Cancel flag = m_cancel;
    run([this, request, replace, flag, directory = m_session->directory, batch = m_session->acquisition] {
        std::unique_ptr<ScannerBackend> scanner;
        if (request.options.mock)
            scanner = std::make_unique<MockScanner>();
        else
            scanner = std::make_unique<SaneScanner>();
        return scanner->scan(request, flag, [this, request, replace, flag, directory, batch, index = 0](const Page &p) mutable {
            const int position = index++;
            const bool journaled = Session::recordPage(directory, batch, position, p,
                position < replace.size() ? replace.at(position) : -1);
            QMetaObject::invokeMethod(this, [this, p, request, replace, flag, position, journaled] {
                if (!m_session)
                    return;
                if (position < replace.size() && replace.at(position) >= 0 &&
                    replace.at(position) < m_session->pages.size()) {
                    Page &target = m_session->pages[replace.at(position)];
                    Page replacement = p;
                    replacement.side = target.side == "Front" || target.side == "Back"
                        ? target.side : QStringLiteral("Scan");
                    replacement.rotation = target.rotation;
                    target = replacement;
                    if (replace.at(position) == m_currentPage)
                        m_previewKey.clear();
                } else if (replace.isEmpty()) {
                    auto &current = request.side == "Back" ? m_session->backs : m_session->fronts;
                    current.append(p);
                    m_pages.append(p);
                }
                ++m_scanned;
                const bool saved = saveSession();
                if (!saved || !journaled) {
                    *flag = true;
                    message(tr("Session storage failed. Check free disk space and permissions."));
                } else {
                    message(tr("%1 pages scanned in this pass").arg(m_scanned));
                }
                refresh();
            }, Qt::QueuedConnection);
        });
    }, [this, side, replace](const ScanResult &result) { finishPass(side, result, replace); });
}

void Controller::finishPass(const QString &side, const ScanResult &result, const QList<int> &replace)
{
    end();
    m_session->finishAcquisition();
    if (!replace.isEmpty()) {
        if (!result.count && !m_undo.isEmpty())
            m_undo.removeLast();
        if (result.count)
            resetVariants(true);
        syncModel(replace.first());
        refresh();
        if (result.count < replace.size() && result.error.isEmpty() && !result.cancelled)
            message(tr("Rescanned %1 of %2 selected pages. The remaining originals are still in the document.")
                        .arg(result.count).arg(replace.size()), true);
    } else if (side == "Back") {
        if (result.cancelled || !result.error.isEmpty()) {
            m_session->state = "back";
        } else {
            reconstructDocument();
            return;
        }
    } else if (!result.cancelled && result.error.isEmpty() && !m_session->fronts.isEmpty()) {
        if (m_session->duplex) {
            m_session->state = "flip";
        } else {
            m_session->pages = m_session->fronts;
            readyDocument();
            return;
        }
    }
    saveSession();
    refresh();
    if (result.cancelled)
        message(tr("Scan cancelled. Successfully scanned pages were saved."));
    else if (!result.error.isEmpty())
        message(result.error, !m_closing);
    else if (!replace.isEmpty())
        message(tr("%1 selected pages rescanned.").arg(result.count));
    else
        message(tr("Front sides saved. Flip the stack when ready."));
}

void Controller::reconstructDocument()
{
    bool matched = false;
    const auto pages = reconstruct(m_session->fronts, m_session->backs, m_session->options.order, &matched);
    if (!matched || pages.isEmpty()) {
        m_session->state = "mismatch";
        saveSession();
        syncModel();
        refresh();
        message(tr("The counts differ. Scan more backs, rescan or assign pages and insert blanks."));
        return;
    }
    m_session->pages = pages;
    readyDocument();
    if (m_calibrating && !m_closing)
        emit orderEditorRequested(true);
}

void Controller::readyDocument()
{
    m_session->state = "review";
    m_session->completed = false;
    saveSession();
    resetVariants();
    syncModel(0);
    refresh();
    message(tr("Review the reconstructed pages and select a compression profile."));
    if (m_closing || m_calibrating || m_session->pages.isEmpty())
        return;
    if (QSettings().value("blank/automatic", false).toBool())
        detectBlankPages();
    else
        compression(false);
}

void Controller::importFiles(const QStringList &paths)
{
    if (m_busy || paths.isEmpty())
        return;
    if (!m_session || m_session->state != "review") {
        auto options = loadScanOptions();
        QString error;
        auto created = Session::create(options, false, &error);
        if (!created) {
            message(error, true);
            return;
        }
        m_session = std::move(created);
        m_session->state = "review";
        m_session->title = QFileInfo(paths.first()).completeBaseName();
        m_undo.clear();
        m_redo.clear();
        m_lastExport.clear();
        m_calibrating = false;
        saveSession();
        resetVariants();
        syncModel();
    }
    if (!begin(tr("Importing pages…")))
        return;
    const Pages before = m_session->pages;
    const QString directory = m_session->sources();
    const Cancel flag = m_cancel;
    m_session->acquisition = uniqueName({});
    if (!saveSession()) {
        end();
        message(tr("Could not save the import state. Check session storage."), true);
        return;
    }
    run([paths, directory, flag, root = m_session->directory, batch = m_session->acquisition, this] {
        return dupleo::importFiles(paths, directory, flag,
            [this, flag, root, batch, position = 0](const Page &page) mutable {
                const bool journaled = Session::recordPage(root, batch, position++, page);
                QMetaObject::invokeMethod(this, [this, page, flag, journaled] {
                    if (!m_session)
                        return;
                    m_session->pages.append(page);
                    m_session->completed = false;
                    m_pages.append(page);
                    const bool saved = saveSession();
                    if (!saved || !journaled)
                        *flag = true;
                    refresh();
                    message(tr("%1 pages imported").arg(++m_scanned));
                }, Qt::QueuedConnection);
            });
    }, [this, before, flag](const QString &error) {
        end();
        m_session->finishAcquisition();
        if (m_session->pages != before) {
            m_undo.append(before);
            m_redo.clear();
            resetVariants(true);
            syncModel();
        }
        refresh();
        if (!error.isEmpty())
            message(error, !m_closing);
        else if (*flag)
            message(tr("Import cancelled. Imported pages were saved."));
        else if (!m_closing)
            compression(false);
    });
}

QList<int> Controller::selectedRows() const
{
    QList<int> rows = m_pages.selected();
    if (rows.isEmpty() && m_currentPage >= 0 && m_currentPage < m_pages.count())
        rows.append(m_currentPage);
    return rows;
}

void Controller::selectPage(int row, bool toggle, bool range)
{
    if (row < 0 || row >= m_pages.count())
        return;
    if (range && m_currentPage >= 0) {
        m_pages.selectRange(m_currentPage, row);
    } else if (toggle) {
        const bool active = m_pages.data(m_pages.index(row), PageModel::SelectedRole).toBool();
        m_pages.setSelected(row, !active);
    } else {
        m_pages.clearSelection();
        m_pages.setSelected(row, true);
    }
    const int previous = m_currentPage;
    m_currentPage = row;
    if (previous != row) {
        emit currentPageChanged();
        refresh();
    } else {
        m_previewKey.clear();
        refresh();
    }
}

void Controller::edit(const Pages &pages, int row)
{
    if (!canWork() || m_session->state != "review" || pages == m_session->pages)
        return;
    m_undo.append(m_session->pages);
    if (m_undo.size() > 40)
        m_undo.removeFirst();
    m_redo.clear();
    m_session->pages = pages;
    m_session->completed = false;
    saveSession();
    resetVariants(true);
    syncModel(row);
    refresh();
}

void Controller::history(bool redo)
{
    if (!canWork())
        return;
    auto &from = redo ? m_redo : m_undo;
    auto &to = redo ? m_undo : m_redo;
    if (from.isEmpty())
        return;
    to.append(m_session->pages);
    m_session->pages = from.takeLast();
    m_session->completed = false;
    saveSession();
    resetVariants(true);
    syncModel();
    refresh();
}

void Controller::undo() { history(false); }
void Controller::redo() { history(true); }

void Controller::rotateSelected(int angle)
{
    if (!canWork() || !reviewMode())
        return;
    auto pages = m_session->pages;
    const auto rows = selectedRows();
    for (const int row : rows)
        if (row >= 0 && row < pages.size())
            pages[row].rotation = (pages[row].rotation + angle) % 360;
    edit(pages, m_currentPage);
}

void Controller::rotateAll(int angle)
{
    if (!canWork() || !reviewMode())
        return;
    auto pages = m_session->pages;
    for (auto &page : pages)
        page.rotation = (page.rotation + angle) % 360;
    edit(pages, m_currentPage);
}

void Controller::moveSelected(int delta)
{
    if (!canWork() || !reviewMode() || delta == 0)
        return;
    Pages pages = m_session->pages;
    const auto rows = selectedRows();
    if (rows.isEmpty())
        return;
    if (delta < 0) {
        for (const int row : rows) {
            if (row <= 0 || rows.contains(row - 1))
                continue;
            std::swap(pages[row], pages[row - 1]);
        }
    } else {
        for (auto entry = rows.crbegin(); entry != rows.crend(); ++entry) {
            const int row = *entry;
            if (row >= int(pages.size()) - 1 || rows.contains(row + 1))
                continue;
            std::swap(pages[row], pages[row + 1]);
        }
    }
    edit(pages, qBound(0, m_currentPage + (delta < 0 ? -1 : 1), int(pages.size()) - 1));
}

void Controller::deleteSelected()
{
    if (!canWork() || !reviewMode())
        return;
    auto pages = m_session->pages;
    const auto rows = selectedRows();
    if (rows.isEmpty())
        return;
    for (auto entry = rows.crbegin(); entry != rows.crend(); ++entry)
        pages.removeAt(*entry);
    edit(pages, pages.isEmpty() ? -1 : qBound(0, rows.first(), int(pages.size()) - 1));
}

void Controller::duplicateSelected()
{
    if (!canWork() || !reviewMode())
        return;
    auto pages = m_session->pages;
    const auto rows = selectedRows();
    for (auto entry = rows.crbegin(); entry != rows.crend(); ++entry)
        pages.insert(*entry + 1, pages[*entry]);
    edit(pages, m_currentPage + 1);
}

void Controller::insertBlankPage()
{
    if (!canWork() || !reviewMode())
        return;
    auto pages = m_session->pages;
    const int index = qBound(0, m_currentPage + 1, int(pages.size()));
    pages.insert(index, Page{{}, {}, 0, m_session->options.dpi, true, true});
    edit(pages, index);
}

void Controller::reverseOrder()
{
    if (!canWork() || !reviewMode())
        return;
    Pages pages = m_session->pages;
    std::reverse(pages.begin(), pages.end());
    edit(pages, pages.isEmpty() ? -1 : int(pages.size()) - 1 - m_currentPage);
}

void Controller::confirmBlankSelected()
{
    if (!canWork() || !reviewMode())
        return;
    auto pages = m_session->pages;
    for (const int row : selectedRows())
        if (row >= 0 && row < pages.size())
            pages[row].confirmed = true;
    edit(pages, m_currentPage);
}

void Controller::removeConfirmedBlank()
{
    if (!canWork() || !reviewMode())
        return;
    Pages pages;
    for (const auto &page : m_session->pages)
        if (!page.confirmed)
            pages.append(page);
    edit(pages, 0);
}

void Controller::detectBlankPages()
{
    if (!canWork() || m_session->pages.isEmpty() || !begin(tr("Checking pages for blank content…")))
        return;
    const auto pages = m_session->pages;
    const auto options = m_session->options;
    const auto directory = m_session->sources();
    const auto flag = m_cancel;
    const QSettings settings;
    const int contrast = settings.value("blank/contrast", 27).toInt();
    const double ink = settings.value("blank/ink", .13).toDouble();
    run([pages, options, directory, flag, contrast, ink] {
        Pages inspected = pages;
        for (auto &page : inspected) {
            if (*flag)
                return pages;
            page.suspected = page.file.isEmpty() ||
                looksBlank(pageImage(directory, page, options.landscape, 900), contrast, ink);
        }
        return inspected;
    }, [this, flag](const Pages &pages) {
        end();
        if (*flag)
            return;
        edit(pages, m_currentPage);
        const auto count = std::count_if(pages.begin(), pages.end(), [](const Page &p) { return p.suspected; });
        message(tr("%1 suspected blank pages. Review the marked pages before removing them.").arg(count));
        if (!m_closing)
            compression(false);
    });
}

void Controller::renameDocument(const QString &title)
{
    const QString trimmed = title.trimmed();
    if (!canWork() || trimmed.isEmpty())
        return;
    m_session->title = trimmed;
    saveSession();
    refresh();
}

QVariantMap Controller::assignmentData() const
{
    QVariantMap data;
    if (!m_session)
        return data;
    Pages fronts = m_session->fronts;
    Pages backs = m_session->backs;
    if (m_session->options.order.reverseFront)
        std::reverse(fronts.begin(), fronts.end());
    if (m_session->options.order.reverseBack)
        std::reverse(backs.begin(), backs.end());
    const auto serialise = [](const Pages &pages, const QString &side, int rotation) {
        QVariantList list;
        for (const Page &page : pages) {
            Page copy = page;
            copy.rotation = (copy.rotation + rotation) % 360;
            list.append(QVariantMap{{"side", side},
                                    {"blank", copy.file.isEmpty()},
                                    {"page", copy.json().toVariantMap()}});
        }
        return list;
    };
    data["fronts"] = serialise(fronts, "Front", m_session->options.order.frontRotation);
    data["backs"] = serialise(backs, "Back", m_session->options.order.backRotation);
    return data;
}

QString Controller::pageThumbnail(const QVariantMap &page, int edge) const
{
    if (!m_session)
        return {};
    return pageImageUrl(m_session->sources(), Page::fromJson(QJsonObject::fromVariantMap(page)),
                        m_session->options.landscape, edge);
}

void Controller::combineAssignment(const QVariantList &fronts, const QVariantList &backs)
{
    if (!canWork())
        return;
    if (fronts.isEmpty() || fronts.size() != backs.size()) {
        message(tr("Each front must have a back. Insert explicit blanks at missing positions before combining."), true);
        return;
    }
    Pages pages;
    for (int row = 0; row < fronts.size(); ++row) {
        pages.append(Page::fromJson(QJsonObject::fromVariantMap(fronts.at(row).toMap().value("page").toMap())));
        pages.append(Page::fromJson(QJsonObject::fromVariantMap(backs.at(row).toMap().value("page").toMap())));
    }
    edit(pages, 0);
    readyDocument();
}

QVariantList Controller::orderPreview(int orderIndex, int frontRotation, int backRotation) const
{
    QVariantList urls;
    if (!m_session || m_session->fronts.isEmpty() || m_session->fronts.size() != m_session->backs.size())
        return urls;
    const Order order{orderIndex >= 2, orderIndex % 2 == 0, frontRotation, backRotation};
    const Pages pages = reconstruct(m_session->fronts, m_session->backs, order);
    for (int i = 0; i < qMin<qsizetype>(6, pages.size()); ++i)
        urls.append(pageImageUrl(m_session->sources(), pages.at(i), m_session->options.landscape, 190));
    return urls;
}

QVariantMap Controller::orderSettings() const
{
    const Order order = m_session ? m_session->options.order : Order{};
    return {{"order", (order.reverseFront ? 2 : 0) + (order.reverseBack ? 0 : 1)},
            {"frontRotation", order.frontRotation},
            {"backRotation", order.backRotation}};
}

void Controller::applyOrder(int orderIndex, int frontRotation, int backRotation, bool saveProfile)
{
    if (!canWork() || !m_session || m_session->fronts.isEmpty() ||
        m_session->fronts.size() != m_session->backs.size()) {
        message(tr("Reconstruction requires two saved passes with equal page counts."), true);
        return;
    }
    m_session->options.order = Order{orderIndex >= 2, orderIndex % 2 == 0, frontRotation, backRotation};
    if (saveProfile) {
        QSettings settings;
        auto stored = settings.value("scanner/profiles").toMap();
        stored.insert(m_session->options.device, m_session->options.order.json().toVariantMap());
        settings.setValue("scanner/profiles", stored);
        auto options = loadScanOptions();
        if (options.device == m_session->options.device) {
            options.order = m_session->options.order;
            storeScanOptions(options);
        }
        m_calibrating = false;
        m_session->calibration = false;
    }
    edit(reconstruct(m_session->fronts, m_session->backs, m_session->options.order), 0);
    saveSession();
    if (saveProfile)
        message(tr("Calibration saved for this scanner and backend."));
}
}
