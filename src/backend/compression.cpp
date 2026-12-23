#include "backend/controller.h"

#include "backend/support.h"
#include "export/export.h"

#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QLocale>
#include <QMimeData>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QTimer>
#include <QUrl>

namespace dupleo {
namespace {

PdfJob pdfJobFor(const Session &session)
{
    return {session.sources(), QDir(session.variants()).filePath(session.signature()),
            session.pages, session.options.landscape};
}

QString cachedPath(const PdfJob &job, const Profile &profile)
{
    return QDir(job.cache).filePath(profile.key() + ".pdf");
}
}

void Controller::resetVariants(bool prune)
{
    const int row = m_variantIndex;
    m_variantList.clear();
    auto presets = profiles();
    const QStringList names{tr("Original"), tr("High quality"), tr("Balanced"),
                            tr("Email"), tr("Small file"), tr("Maximum compression")};
    for (int i = 0; i < presets.size() && i < names.size(); ++i)
        presets[i].name = names.at(i);
    presets << m_custom << Profile{tr("Target size")};

    const bool ready = reviewMode() && !m_session->pages.isEmpty();
    const PdfJob job = ready ? pdfJobFor(*m_session) : PdfJob{};
    const auto flag = std::make_shared<std::atomic_bool>(false);
    if (prune && m_session) {
        const auto existing = QDir(m_session->variants()).entryInfoList(
            QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks);
        for (const auto &entry : existing)
            if (entry.absoluteFilePath() != job.cache)
                QDir(entry.absoluteFilePath()).removeRecursively();
    }
    for (const auto &profile : presets) {
        Variant variant;
        variant.profile = profile;
        if (ready && variantSuffixes().at(m_variantList.size()) != "target" &&
            QFileInfo(cachedPath(job, profile)).size() > 0)
            variant = generatePdf(job, profile, flag);
        m_variantList.append(variant);
    }
    if (ready && QSettings().contains("compression/targetBytes")) {
        const auto cached = cachedTargetPdf(job, m_target);
        if (cached.bytes)
            m_variantList[targetIndex] = cached;
    }
    updateVariants();
    setVariantIndex(row >= 0 ? row : 3);
}

void Controller::updateVariants()
{
    m_variants.setVariants(m_variantList);
    refreshVariantDetails();
    emit variantChanged();
}

void Controller::refreshVariantDetails()
{
    if (m_variantIndex < 0 || m_variantIndex >= m_variantList.size() || !reviewMode()) {
        m_variantDetails.clear();
        return;
    }
    const Variant &variant = m_variantList.at(m_variantIndex);
    if (!variant.bytes) {
        m_variantDetails = m_variantIndex == 5
            ? tr("Up to 96 DPI. Fine text and details may become difficult to read.")
            : m_variantIndex == targetIndex
                ? tr("Set an attachment target to generate this variant.")
                : tr("Generate a PDF to see its actual size and email compatibility.");
        return;
    }
    const qint64 encoded = estimatedMimeSize(variant.bytes);
    const QSettings settings;
    const qint64 maximum = qRound64(settings.value("email/messageMB", 25).toDouble() * 1000000);
    const qint64 reserved = qRound64(settings.value("email/reserveMB", 1).toDouble() * 1000000);
    const qint64 attachment = qRound64(settings.value("email/attachmentMB", 0).toDouble() * 1000000);
    const bool fitsMessage = maximum <= 0 || encoded + reserved <= maximum;
    const bool fitsAttachment = attachment <= 0 || variant.bytes <= attachment;
    QString text = tr("PDF %1 · MIME estimate %2\n%3")
        .arg(formatSize(variant.bytes), formatSize(encoded),
             !fitsAttachment && !fitsMessage ? tr("Exceeds both configured email limits")
             : !fitsAttachment ? tr("Exceeds the attachment limit")
             : !fitsMessage ? tr("Exceeds the total message limit with reserved space")
                            : tr("Fits the configured email limits"));
    if (variant.effectiveDpi)
        text += tr("\nUp to %1 actual DPI · %2 · %3").arg(variant.effectiveDpi)
            .arg(colorName(variant.profile.colour), codecName(variant.profile.codec));
    if (variant.profile.codec == Codec::Jpeg)
        text += tr(" · JPEG quality %1").arg(variant.profile.quality);
    if (m_variantIndex == 5)
        text += tr("\nFine detail may be difficult to read at this setting.");
    if (variant.target)
        text += tr("\nTarget: less than %1 · %2").arg(formatSize(variant.target),
            variant.achieved ? tr("Achieved") : tr("Minimum quality reached before the target"));
    m_variantDetails = text;
}

void Controller::generateVariants()
{
    compression(true);
}

void Controller::compression(bool all, bool optimize)
{
    if (!canWork() || m_session->state != "review" || m_session->pages.isEmpty())
        return;
    if (!begin(optimize ? tr("Finding readable settings for the requested size…") : tr("Generating PDFs…")))
        return;
    const auto job = pdfJobFor(*m_session);
    const auto flag = m_cancel;
    const auto options = m_variantList;
    const auto requested = m_target;
    run([this, job, flag, options, requested, all, optimize] {
        QList<QPair<int, Variant>> results;
        if (optimize) {
            results.append({0, generatePdf(job, options[0].profile, flag)});
            if (!*flag && results.first().second.error.isEmpty()) {
                auto selected = optimizePdf(job, requested, flag, [this](int done, int total) {
                    QMetaObject::invokeMethod(this, [this, done, total] { setProgress(done, total); },
                                              Qt::QueuedConnection);
                });
                results.append({targetIndex, selected});
            }
            return results;
        }
        const int count = all ? 6 : 1;
        for (int i = 0; i < count && !*flag; ++i) {
            auto result = generatePdf(job, options[i].profile, flag, [this, i, count](int done, int total) {
                QMetaObject::invokeMethod(this, [this, i, count, done, total] {
                    setProgress(i * total + done, total * count);
                }, Qt::QueuedConnection);
            });
            results.append({i, result});
            if (!result.error.isEmpty())
                break;
        }
        return results;
    }, [this, flag, optimize](const QList<QPair<int, Variant>> &results) {
        QString error;
        for (const auto &[index, result] : results) {
            if (!result.error.isEmpty())
                error = result.error;
            if (!result.path.isEmpty() && index < m_variantList.size())
                m_variantList[index] = result;
        }
        updateVariants();
        if (optimize && m_variantList.at(targetIndex).bytes)
            setVariantIndex(targetIndex);
        end();
        if (!error.isEmpty())
            message(error, !m_closing);
        else if (*flag)
            message(tr("PDF generation cancelled. Completed variants are available."));
        else if (optimize && !m_variantList.at(targetIndex).achieved)
            message(tr("The target could not be reached within your quality limits. Inspect the smallest generated result or change the allowed settings."));
        else
            message(tr("PDF sizes are ready. Double-click a profile to inspect it."));
    });
}

void Controller::ensureVariant(int index, std::function<void(const Variant &)> continuation)
{
    if (!canWork() || m_session->state != "review" || m_session->pages.isEmpty()) {
        message(tr("Scan or import pages before exporting a PDF."));
        return;
    }
    if (index < 0 || index >= m_variantList.size())
        return;
    if (m_variantList.at(index).bytes > 0 && QFileInfo::exists(m_variantList.at(index).path)) {
        const Variant result = m_variantList.at(index);
        continuation(result);
        return;
    }
    if (index == targetIndex) {
        emit targetEditorRequested();
        return;
    }
    if (!begin(tr("Generating %1 PDF…").arg(m_variantList.at(index).profile.name)))
        return;
    const auto job = pdfJobFor(*m_session);
    const auto flag = m_cancel;
    const auto profile = m_variantList.at(index).profile;
    const auto originalProfile = m_variantList.at(0).profile;
    run([this, job, flag, profile, originalProfile, index] {
        const auto original = generatePdf(job, originalProfile, flag);
        if (!original.error.isEmpty() || index == 0 || *flag)
            return qMakePair(original, original);
        auto selected = generatePdf(job, profile, flag, [this](int done, int total) {
            QMetaObject::invokeMethod(this, [this, done, total] { setProgress(done, total); },
                                      Qt::QueuedConnection);
        });
        return qMakePair(original, selected);
    }, [this, flag, index, continuation](const QPair<Variant, Variant> &results) {
        end();
        if (results.first.bytes)
            m_variantList[0] = results.first;
        if (*flag) {
            message(tr("PDF generation cancelled."));
        } else if (!results.second.error.isEmpty()) {
            message(results.second.error, !m_closing);
        } else if (!m_closing) {
            m_variantList[index] = results.second;
            continuation(results.second);
        }
        updateVariants();
    });
}

QVariantMap Controller::customProfile() const
{
    return {{"name", m_custom.name}, {"dpi", m_custom.dpi}, {"quality", m_custom.quality},
            {"colour", int(m_custom.colour)}, {"codec", int(m_custom.codec)}};
}

QStringList Controller::savedCustomProfiles() const
{
    return QSettings().value("compression/customProfiles").toMap().keys();
}

void Controller::applyCustomProfile(const QString &name, int dpi, int quality, int colour, int codec)
{
    if (!canWork() || m_session->state != "review")
        return;
    const QString label = name.trimmed();
    m_custom = {label.isEmpty() ? tr("Custom") : label, qBound(36, dpi, 1200), qBound(1, quality, 100),
                Colour(qBound(0, colour, 2)), Codec(qBound(0, codec, 2))};
    QSettings settings;
    auto saved = settings.value("compression/customProfiles").toMap();
    saved.insert(m_custom.name, QVariantMap{{"dpi", m_custom.dpi}, {"quality", m_custom.quality},
                                            {"colour", int(m_custom.colour)}, {"codec", int(m_custom.codec)}});
    settings.setValue("compression/customProfiles", saved);
    settings.setValue("compression/customName", m_custom.name);
    settings.setValue("compression/customDpi", m_custom.dpi);
    settings.setValue("compression/customQuality", m_custom.quality);
    settings.setValue("compression/customColour", int(m_custom.colour));
    settings.setValue("compression/customCodec", int(m_custom.codec));

    if (m_variantList.size() > customIndex) {
        m_variantList[customIndex] = {};
        m_variantList[customIndex].profile = m_custom;
        updateVariants();
    }
    setVariantIndex(customIndex);
    ensureVariant(customIndex, [this](const Variant &) { message(tr("Custom PDF is ready.")); });
}

QVariantMap Controller::targetProfile() const
{
    return {{"megabytes", m_target.bytes / 1000000.0}, {"minimumDpi", m_target.minimumDpi},
            {"minimumQuality", m_target.minimumQuality}, {"gray", m_target.gray}, {"mono", m_target.mono}};
}

void Controller::applyTarget(double megabytes, int minimumDpi, int minimumQuality, bool gray, bool mono)
{
    if (!canWork() || m_session->state != "review" || m_session->pages.isEmpty())
        return;
    m_target = {qRound64(qBound(0.01, megabytes, 1000.0) * 1000000), qBound(72, minimumDpi, 600),
                qBound(20, minimumQuality, 100), gray, mono};
    QSettings settings;
    settings.setValue("compression/targetBytes", m_target.bytes);
    settings.setValue("compression/targetDpi", m_target.minimumDpi);
    settings.setValue("compression/targetQuality", m_target.minimumQuality);
    settings.setValue("compression/targetGray", m_target.gray);
    settings.setValue("compression/targetMono", m_target.mono);
    if (m_variantList.size() > targetIndex) {
        m_variantList[targetIndex] = {};
        m_variantList[targetIndex].profile.name = tr("Target size");
        updateVariants();
    }
    compression(false, true);
}

QString Controller::suggestedSavePath(int index) const
{
    const QString base = outputBase(m_session ? m_session->title : QString{});
    const QString suffix = index == 0 ? QStringLiteral(" - original") : QString{};
    return QDir(QSettings().value("export/directory", QDir::homePath()).toString())
        .filePath(base + suffix + ".pdf");
}

QString Controller::suggestedAttachmentPath() const
{
    return QDir(QSettings().value("export/directory", QDir::homePath()).toString())
        .filePath(outputBase(m_session ? m_session->title : QString{}) + ".pdf");
}

void Controller::savePdfTo(int index, const QString &path, bool force)
{
    if (!canWork()) {
        message(tr("Scan or import pages before exporting a PDF."));
        return;
    }
    if (path.isEmpty())
        return;
    const QString final = pdfSuffix(path);
    const qint64 margin = QStorageInfo(QFileInfo(final).absolutePath()).bytesAvailable();
    if (margin < 1024 * 1024) {
        message(tr("Free disk space in the destination folder before saving."), true);
        return;
    }
    ensureVariant(index, [this, index, final, force](const Variant &variant) {
        if (!force && final != variant.path && QFileInfo::exists(final)) {
            ask(tr("Replace PDF"), tr("Replace the existing file %1?").arg(QFileInfo(final).fileName()),
                tr("Replace"), [this, index, final] { savePdfTo(index, final, true); });
            return;
        }
        if (!force && variant.target && !variant.achieved) {
            ask(tr("Target size exceeded"),
                tr("This PDF is %1. The requested limit was %2. Save this result anyway?")
                    .arg(formatSize(variant.bytes), formatSize(variant.target)),
                tr("Save anyway"), [this, index, final] { savePdfTo(index, final, true); });
            return;
        }
        QString error;
        if (!copyPdf(variant.path, final, &error)) {
            message(tr("Could not save the PDF. %1").arg(error), true);
            return;
        }
        m_lastExport = final;
        QSettings().setValue("export/directory", QFileInfo(final).absolutePath());
        m_session->completed = true;
        saveSession();
        message(tr("Saved %1 · %2").arg(QFileInfo(final).fileName(), formatSize(variant.bytes)));
    });
}

void Controller::saveAllTo(const QString &folder, bool force)
{
    if (!canWork() || m_session->pages.isEmpty() || folder.isEmpty())
        return;
    const Variant attempt = m_variantList.size() > targetIndex ? m_variantList.at(targetIndex) : Variant{};
    const QString base = outputBase(m_session->title);
    QStringList destinations;
    bool overwrite = false;
    for (const auto &suffix : variantSuffixes()) {
        const QString path = QDir(folder).filePath(base + " - " + suffix + ".pdf");
        destinations << path;
        overwrite |= QFileInfo::exists(path);
    }
    if (!force && overwrite) {
        ask(tr("Replace existing PDFs"),
            tr("Replace existing variants with matching filenames in this folder?"), tr("Replace"),
            [this, folder] { saveAllTo(folder, true); });
        return;
    }
    if (!force && attempt.bytes && !attempt.achieved) {
        ask(tr("Target size exceeded"),
            tr("The target variant is %1 and exceeded the requested limit of %2. Save all variants including this attempt?")
                .arg(formatSize(attempt.bytes), formatSize(attempt.target)),
            tr("Save all"), [this, folder] { saveAllTo(folder, true); });
        return;
    }
    if (!begin(tr("Generating and saving PDF variants…")))
        return;
    const auto job = pdfJobFor(*m_session);
    const auto existing = m_variantList;
    const auto flag = m_cancel;
    run([job, existing, destinations, flag] {
        QList<Variant> output = existing;
        QString error;
        int saved = 0;
        for (int i = 0; i < output.size() && !*flag; ++i) {
            if (i < 6 && output[i].path.isEmpty())
                output[i] = generatePdf(job, output[i].profile, flag);
            if (!output[i].error.isEmpty()) {
                error = output[i].error;
                break;
            }
            if (!*flag && output[i].bytes) {
                if (!copyPdf(output[i].path, destinations.at(i), &error))
                    break;
                ++saved;
            }
        }
        return std::make_tuple(output, error, saved);
    }, [this, flag, folder, destinations](const std::tuple<QList<Variant>, QString, int> &result) {
        const auto &[savedVariants, error, saved] = result;
        if (savedVariants.size() == m_variantList.size())
            m_variantList = savedVariants;
        if (saved > 0) {
            m_lastExport = destinations.first();
            QSettings().setValue("export/directory", folder);
            m_session->completed = !*flag && error.isEmpty();
            saveSession();
        }
        updateVariants();
        end();
        message(!error.isEmpty() ? tr("Saved %1 PDFs before an error. %2").arg(saved).arg(error)
                : *flag ? tr("Cancelled after saving %1 PDFs.").arg(saved)
                        : tr("Saved %1 PDF variants.").arg(saved),
                !error.isEmpty() && !m_closing);
    });
}

void Controller::openFolder()
{
    QString path;
    if (!m_lastExport.isEmpty())
        path = QFileInfo(m_lastExport).absolutePath();
    else if (m_variantIndex < m_variantList.size() && !m_variantList.at(m_variantIndex).path.isEmpty())
        path = QFileInfo(m_variantList.at(m_variantIndex).path).absolutePath();
    else
        path = m_session ? m_session->directory : QDir::homePath();
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path)))
        message(tr("Could not open the folder."), true);
}

void Controller::copySelectedToClipboard()
{
    ensureVariant(m_variantIndex, [this](const Variant &variant) {
        const QString folder = QDir(m_session->directory).filePath("shared");
        const QString clipboardDir = QDir(folder).filePath(uniqueName({}));
        const QString path = QDir(clipboardDir).filePath(outputBase(m_session->title) + ".pdf");
        QString error;
        if (!privateDirectory(folder) || !privateDirectory(clipboardDir) || !copyPdf(variant.path, path, &error)) {
            message(tr("Could not prepare the PDF for the clipboard. %1").arg(error), true);
            return;
        }
        auto *data = new QMimeData;
        data->setUrls({QUrl::fromLocalFile(path)});
        data->setData("application/x-kde-cutselection", "0");
        QGuiApplication::clipboard()->setMimeData(data);
        message(tr("PDF copied to the clipboard as a file."));
    });
}

void Controller::openSelectedInViewer()
{
    ensureVariant(m_variantIndex, [this](const Variant &variant) {
        if (!QDesktopServices::openUrl(QUrl::fromLocalFile(variant.path)))
            message(tr("Could not open the default PDF viewer."), true);
    });
}

void Controller::composeEmailTo(const QString &path, bool force)
{
    if (!canWork() || path.isEmpty()) {
        message(tr("Scan or import pages before exporting a PDF."));
        return;
    }
    const QString final = pdfSuffix(path);
    ensureVariant(m_variantIndex, [this, final, force](const Variant &variant) {
        if (!force && final != variant.path && QFileInfo::exists(final)) {
            ask(tr("Replace PDF"), tr("Replace the existing file %1?").arg(QFileInfo(final).fileName()),
                tr("Replace"), [this, final] { composeEmailTo(final, true); });
            return;
        }
        QString error;
        if (!copyPdf(variant.path, final, &error)) {
            message(tr("Could not save the attachment. %1").arg(error), true);
            return;
        }
        m_lastExport = final;
        QSettings().setValue("export/directory", QFileInfo(final).absolutePath());
        m_session->completed = true;
        saveSession();
        composeAttachment(final, QString{});
    });
}

void Controller::composeAttachment(const QString &path, const QString &handler)
{
    const auto launch = [this, path](const QString &preferred) {
        const auto command = mailCommand(preferred, path, QStandardPaths::findExecutable("thunderbird"));
        if (command.detached && QProcess::startDetached(command.program, command.arguments)) {
            message(tr("Email composer requested. Verify it contains the PDF before sending."));
            return;
        }
        const auto fallback = mailCommand({}, path, {});
        auto *composer = new QProcess(this);
        connect(composer, &QProcess::errorOccurred, this, [this, composer, path](QProcess::ProcessError failure) {
            if (failure == QProcess::FailedToStart) {
                message(tr("Could not start xdg-email. You can attach %1 manually.").arg(path), true);
                composer->deleteLater();
            }
        });
        connect(composer, &QProcess::finished, this, [this, composer, path](int code, QProcess::ExitStatus exit) {
            composer->deleteLater();
            if (code != 0 || exit != QProcess::NormalExit)
                message(tr("The mail client did not accept the request. You can attach %1 manually.").arg(path), true);
            else
                message(tr("Email composer requested. Verify it contains the PDF before sending."));
        });
        composer->start(fallback.program, fallback.arguments);
    };
    if (!qEnvironmentVariableIsEmpty("MAILER")) {
        launch(handler);
        return;
    }
    auto *mime = new QProcess(this);
    connect(mime, &QProcess::errorOccurred, this, [mime, launch](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            mime->deleteLater();
            launch({});
        }
    });
    connect(mime, &QProcess::finished, this, [mime, launch](int code, QProcess::ExitStatus status) {
        const QString handler = !code && status == QProcess::NormalExit
            ? QString::fromUtf8(mime->readAllStandardOutput()).trimmed() : QString{};
        mime->deleteLater();
        launch(handler);
    });
    mime->start("xdg-mime", {"query", "default", "x-scheme-handler/mailto"});
    QTimer::singleShot(3000, mime, [mime] {
        if (mime->state() != QProcess::NotRunning)
            mime->kill();
    });
}

void Controller::requestPdfPreview(int index, bool compare)
{
    if (!canWork() || m_session->pages.isEmpty()) {
        message(tr("Scan or import pages before exporting a PDF."));
        return;
    }
    const int page = qMax(0, m_currentPage);
    ensureVariant(index, [this, compare, page](const Variant &variant) {
        const Variant original = m_variantList.isEmpty() ? Variant{} : m_variantList.first();
        emit pdfPreviewRequested(variant.path, compare ? original.path : QString{}, variant.profile.name,
                                 page, tr("Original · %1").arg(formatSize(original.bytes)));
    });
}
}
