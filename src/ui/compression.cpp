#include "ui/window.h"
#include "export/export.h"

#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QLabel>
#include <QListWidget>
#include <QApplication>
#include <QLocale>
#include <tuple>
#include <QMessageBox>
#include <QMimeData>
#include <QPdfDocument>
#include <QPdfPageNavigator>
#include <QPdfView>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollBar>
#include <QSettings>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSplitter>
#include <QStandardPaths>
#include <QTimer>
#include <QTableWidget>
#include <QVBoxLayout>

namespace dupleo {
namespace {
QString outputBase(QString name)
{
    name.replace('/', '_').replace('\\', '_');
    if (name.endsWith(".pdf", Qt::CaseInsensitive))
        name.chop(4);
    return name.isEmpty() ? QStringLiteral("Dupleo") : name;
}

QString pdfSuffix(QString path)
{
    if (!path.endsWith(".pdf", Qt::CaseInsensitive))
        path += ".pdf";
    return path;
}


QString colorName(Colour value)
{
    switch (value) {
    case Colour::Preserve: return Window::tr("Source colours");
    case Colour::Gray: return Window::tr("Grayscale");
    case Colour::Mono: return Window::tr("Black and white");
    }
    return {};
}

QString codecName(Codec value)
{
    switch (value) {
    case Codec::Lossless: return Window::tr("Lossless Flate");
    case Codec::Jpeg: return Window::tr("JPEG");
    case Codec::Group4: return Window::tr("CCITT Group 4");
    }
    return {};
}

const QStringList variantSuffixes{"original", "high", "balanced", "email", "small", "maximum", "custom", "target"};
constexpr int customIndex = 6;
constexpr int targetIndex = 7;

PdfJob pdfJob(const Session &session)
{
    return {session.sources(), QDir(session.variants()).filePath(session.signature()), session.pages, session.options.landscape};
}

QString cachedPath(const PdfJob &job, const Profile &profile)
{
    return QDir(job.cache).filePath(profile.key() + ".pdf");
}
}

void Window::resetVariants(bool prune)
{
    const int row = currentVariant();
    variants.clear();
    auto presets = profiles();
    const QStringList names{tr("Original"), tr("High quality"), tr("Balanced"), tr("Email"), tr("Small file"), tr("Maximum compression")};
    for (int i = 0; i < presets.size(); ++i)
        presets[i].name = names[i];
    presets << custom << Profile{tr("Target size")};
    const bool ready = session && session->state == "review" && !session->pages.isEmpty();
    const PdfJob job = ready ? pdfJob(*session) : PdfJob{};
    const auto flag = std::make_shared<std::atomic_bool>(false);
    if (prune && session) {
        const auto old = QDir(session->variants()).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks);
        for (const auto &entry : old)
            if (entry.absoluteFilePath() != job.cache)
                QDir(entry.absoluteFilePath()).removeRecursively();
    }
    for (const auto &profile : presets) {
        Variant variant;
        variant.profile = profile;
        if (ready && variantSuffixes.at(variants.size()) != "target" && QFileInfo(cachedPath(job, profile)).size() > 0)
            variant = generatePdf(job, profile, flag);
        variants.append(variant);
    }
    if (ready && QSettings().contains("compression/targetBytes")) {
        const auto cached = cachedTargetPdf(job, target);
        if (cached.bytes)
            variants[targetIndex] = cached;
    }
    updateVariants();
    table->selectRow(row >= 0 ? row : 3);
    variantDetails();
}

void Window::updateVariants()
{
    const QSignalBlocker block(table);
    const int active = currentVariant();
    table->setRowCount(variants.size());
    const qint64 original = variants.isEmpty() ? 0 : variants.first().bytes;
    for (int i = 0; i < variants.size(); ++i) {
        const auto &variant = variants[i];
        const QString name = i == targetIndex ? tr("Target size") : variant.profile.name;
        const QString size = variant.bytes > 0 ? formatSize(variant.bytes) : QStringLiteral("—");
        const QString reduction = variant.bytes > 0 && original > 0 ?
            QLocale().toString(100.0 - 100.0 * variant.bytes / original, 'f', 1) + '%' : QStringLiteral("—");
        table->setItem(i, 0, new QTableWidgetItem(name));
        const QString dpi = variant.effectiveDpi ? QString::number(variant.effectiveDpi)
            : variant.profile.dpi ? tr("≤%1").arg(variant.profile.dpi) : QStringLiteral("—");
        table->setItem(i, 1, new QTableWidgetItem(dpi));
        table->setItem(i, 2, new QTableWidgetItem(size));
        table->setItem(i, 3, new QTableWidgetItem(reduction));
        if (variant.profile.dpi)
            table->item(i, 0)->setToolTip(tr("Up to %1 DPI").arg(variant.profile.dpi));
        if (variant.bytes)
            table->item(i, 2)->setToolTip(tr("%L1 bytes").arg(variant.bytes));
    }
    if (active >= 0)
        table->selectRow(active);
}

int Window::currentVariant() const
{
    return table->currentRow() < 0 ? 3 : table->currentRow();
}

void Window::variantDetails()
{
    const int row = currentVariant();
    if (row < 0 || row >= variants.size() || !session || session->state != "review") {
        email->clear();
        return;
    }
    const auto &variant = variants[row];
    if (!variant.bytes) {
        email->setText(row == 5 ? tr("Up to 96 DPI. Fine text and details may become difficult to read.") :
                       row == targetIndex ? tr("Set an attachment target to generate this variant.") :
                       tr("Generate a PDF to see its actual size and email compatibility."));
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
            !fitsAttachment && !fitsMessage ? tr("Exceeds both configured email limits") :
            !fitsAttachment ? tr("Exceeds the attachment limit") :
            !fitsMessage ? tr("Exceeds the total message limit with reserved space") : tr("Fits the configured email limits"));
    if (variant.effectiveDpi)
        text += tr("\nUp to %1 actual DPI · %2 · %3").arg(variant.effectiveDpi)
            .arg(colorName(variant.profile.colour), codecName(variant.profile.codec));
    if (variant.profile.codec == Codec::Jpeg)
        text += tr(" · JPEG quality %1").arg(variant.profile.quality);
    if (row == 5)
        text += tr("\nFine detail may be difficult to read at this setting.");
    if (variant.target) {
        text += tr("\nTarget: less than %1 · %2").arg(formatSize(variant.target),
            variant.achieved ? tr("Achieved") : tr("Minimum quality reached before the target"));
    }
    email->setText(text);
}

void Window::compression(bool all, bool optimize)
{
    if (!canWork() || session->state != "review" || session->pages.isEmpty())
        return;
    if (!begin(optimize ? tr("Finding readable settings for the requested size…") : tr("Generating PDFs…")))
        return;
    const auto job = pdfJob(*session);
    const auto flag = cancel;
    const auto options = variants;
    const auto requested = target;
    run([this, job, flag, options, requested, all, optimize] {
        QList<QPair<int, Variant>> results;
        if (optimize) {
            results.append({0, generatePdf(job, options[0].profile, flag)});
            if (!*flag && results.first().second.error.isEmpty()) {
                auto selected = optimizePdf(job, requested, flag, [this](int done, int total) {
                    QMetaObject::invokeMethod(this, [this, done, total] {
                        progress->setRange(0, total);
                        progress->setValue(done);
                    }, Qt::QueuedConnection);
                });
                results.append({targetIndex, selected});
            }
            return results;
        }
        const int count = all ? 6 : 1;
        for (int i = 0; i < count && !*flag; ++i) {
            auto result = generatePdf(job, options[i].profile, flag, [this, i, count](int done, int total) {
                QMetaObject::invokeMethod(this, [this, i, count, done, total] {
                    progress->setRange(0, total * count);
                    progress->setValue(i * total + done);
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
            if (!result.path.isEmpty())
                variants[index] = result;
        }
        updateVariants();
        if (optimize && variants[targetIndex].bytes)
            table->selectRow(targetIndex);
        variantDetails();
        end();
        if (!error.isEmpty())
            message(error, !closing);
        else if (*flag)
            message(tr("PDF generation cancelled. Completed variants are available."));
        else if (optimize && !variants[targetIndex].achieved)
            message(tr("The target could not be reached within your quality limits. Inspect the smallest generated result or change the allowed settings."));
        else
            message(tr("PDF sizes are ready. Double-click a profile to inspect it."));
    });
}

void Window::ensureVariant(int index, std::function<void(const Variant &)> continuation)
{
    if (!canWork() || session->state != "review" || session->pages.isEmpty()) {
        message(tr("Scan or import pages before exporting a PDF."));
        return;
    }
    if (index < 0 || index >= variants.size())
        return;
    if (variants[index].bytes > 0 && QFileInfo::exists(variants[index].path)) {
        const Variant result = variants[index];
        continuation(result);
        return;
    }
    if (index == targetIndex) {
        targetCompression();
        return;
    }
    if (!begin(tr("Generating %1 PDF…").arg(variants[index].profile.name)))
        return;
    const auto job = pdfJob(*session);
    const auto flag = cancel;
    const auto profile = variants[index].profile;
    const auto originalProfile = variants[0].profile;
    run([this, job, flag, profile, originalProfile, index] {
        const auto original = generatePdf(job, originalProfile, flag);
        if (!original.error.isEmpty() || index == 0 || *flag)
            return qMakePair(original, original);
        auto selected = generatePdf(job, profile, flag, [this](int done, int total) {
            QMetaObject::invokeMethod(this, [this, done, total] {
                progress->setRange(0, total);
                progress->setValue(done);
            }, Qt::QueuedConnection);
        });
        return qMakePair(original, selected);
    }, [this, flag, index, continuation](const QPair<Variant, Variant> &results) {
        end();
        if (results.first.bytes)
            variants[0] = results.first;
        if (*flag) {
            message(tr("PDF generation cancelled."));
        } else if (!results.second.error.isEmpty()) {
            message(results.second.error, !closing);
        } else if (!closing) {
            variants[index] = results.second;
            continuation(results.second);
        }
        updateVariants();
        variantDetails();
    });
}

void Window::customCompression()
{
    if (!canWork() || session->state != "review")
        return;
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Custom compression profile"));
    auto *form = new QFormLayout(&dialog);
    QSettings settings;
    auto saved = settings.value("compression/customProfiles").toMap();
    auto *name = new QComboBox;
    name->setEditable(true);
    name->setInsertPolicy(QComboBox::NoInsert);
    name->addItems(saved.keys());
    name->setCurrentText(custom.name);
    auto *dpi = new QSpinBox;
    dpi->setRange(36, 1200);
    dpi->setValue(custom.dpi);
    dpi->setSuffix(tr(" DPI"));
    auto *quality = new QSpinBox;
    quality->setRange(1, 100);
    quality->setValue(custom.quality);
    auto *colour = new QComboBox;
    for (auto value : {Colour::Preserve, Colour::Gray, Colour::Mono})
        colour->addItem(colorName(value), int(value));
    colour->setCurrentIndex(int(custom.colour));
    auto *codec = new QComboBox;
    for (auto value : {Codec::Lossless, Codec::Jpeg, Codec::Group4})
        codec->addItem(codecName(value), int(value));
    codec->setCurrentIndex(int(custom.codec));
    const auto synchronize = [=] {
        const bool fax = codec->currentIndex() == int(Codec::Group4);
        if (fax)
            colour->setCurrentIndex(int(Colour::Mono));
        if (colour->currentIndex() == int(Colour::Mono) && codec->currentIndex() == int(Codec::Jpeg))
            codec->setCurrentIndex(int(Codec::Lossless));
        colour->setEnabled(!fax);
        quality->setEnabled(codec->currentIndex() == int(Codec::Jpeg));
    };
    connect(codec, &QComboBox::currentIndexChanged, &dialog, synchronize);
    connect(colour, &QComboBox::currentIndexChanged, &dialog, synchronize);
    synchronize();
    connect(name, &QComboBox::activated, &dialog, [&, dpi, quality, colour, codec](int index) {
        const auto data = saved.value(name->itemText(index)).toMap();
        if (data.isEmpty())
            return;
        const QSignalBlocker blockColour(colour);
        const QSignalBlocker blockCodec(codec);
        dpi->setValue(data.value("dpi").toInt());
        quality->setValue(data.value("quality").toInt());
        colour->setCurrentIndex(data.value("colour").toInt());
        codec->setCurrentIndex(data.value("codec").toInt());
        synchronize();
    });
    form->addRow(tr("Profile name"), name);
    form->addRow(tr("Maximum resolution"), dpi);
    form->addRow(tr("JPEG quality"), quality);
    form->addRow(tr("Colour conversion"), colour);
    form->addRow(tr("Image compression"), codec);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted)
        return;
    const QString label = name->currentText().trimmed();
    custom = {label.isEmpty() ? tr("Custom") : label, dpi->value(), quality->value(),
              Colour(colour->currentData().toInt()), Codec(codec->currentData().toInt())};
    saved.insert(custom.name, QVariantMap{{"dpi", custom.dpi}, {"quality", custom.quality},
        {"colour", int(custom.colour)}, {"codec", int(custom.codec)}});
    settings.setValue("compression/customProfiles", saved);
    settings.setValue("compression/customName", custom.name);
    settings.setValue("compression/customDpi", custom.dpi);
    settings.setValue("compression/customQuality", custom.quality);
    settings.setValue("compression/customColour", int(custom.colour));
    settings.setValue("compression/customCodec", int(custom.codec));
    variants[customIndex] = {};
    variants[customIndex].profile = custom;
    table->selectRow(customIndex);
    ensureVariant(customIndex, [this](const Variant &) { message(tr("Custom PDF is ready.")); });
}

void Window::targetCompression()
{
    if (!canWork() || session->state != "review" || session->pages.isEmpty())
        return;
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Compress to target size"));
    auto *form = new QFormLayout(&dialog);
    auto *preset = new QComboBox;
    for (int mb : {1, 2, 5, 10, 15, 20, 25})
        preset->addItem(tr("%1 MB").arg(mb), mb * 1000000);
    preset->addItem(tr("Custom"), 0);
    const int fixed = preset->findData(target.bytes);
    preset->setCurrentIndex(fixed >= 0 ? fixed : preset->count() - 1);
    auto *maximum = new QDoubleSpinBox;
    maximum->setDecimals(2);
    maximum->setRange(.01, 1000);
    maximum->setValue(target.bytes / 1000000.0);
    maximum->setSuffix(tr(" MB"));
    maximum->setEnabled(preset->currentData().toInt() == 0);
    connect(preset, &QComboBox::currentIndexChanged, &dialog, [=] {
        const int cap = preset->currentData().toInt();
        maximum->setEnabled(cap == 0);
        if (cap > 0) maximum->setValue(cap / 1000000.0);
    });
    auto *minimumDpi = new QSpinBox;
    minimumDpi->setRange(72, 600);
    minimumDpi->setValue(target.minimumDpi);
    auto *minimumQuality = new QSpinBox;
    minimumQuality->setRange(20, 100);
    minimumQuality->setValue(target.minimumQuality);
    auto *grayscale = new QCheckBox(tr("Allow grayscale when needed"));
    grayscale->setChecked(target.gray);
    auto *monochrome = new QCheckBox(tr("Allow black-and-white conversion when needed"));
    monochrome->setChecked(target.mono);
    form->addRow(tr("Attachment size limit"), preset);
    form->addRow(tr("Maximum PDF size"), maximum);
    form->addRow(tr("Minimum DPI for downsampling"), minimumDpi);
    form->addRow(tr("Minimum JPEG quality"), minimumQuality);
    form->addRow(grayscale);
    form->addRow(monochrome);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted)
        return;
    target = {qRound64(maximum->value() * 1000000), minimumDpi->value(), minimumQuality->value(),
              grayscale->isChecked(), monochrome->isChecked()};
    QSettings settings;
    settings.setValue("compression/targetBytes", target.bytes);
    settings.setValue("compression/targetDpi", target.minimumDpi);
    settings.setValue("compression/targetQuality", target.minimumQuality);
    settings.setValue("compression/targetGray", target.gray);
    settings.setValue("compression/targetMono", target.mono);
    variants[targetIndex] = {};
    variants[targetIndex].profile.name = tr("Target size");
    compression(false, true);
}

void Window::previewPdf(bool compare)
{
    if (!canWork())
        return;
    const int row = currentVariant();
    const int initialPage = qMax(0, list->currentRow());
    ensureVariant(row, [this, compare, initialPage](const Variant &variant) {
        QDialog dialog(this);
        dialog.setWindowTitle(compare ? tr("Compare original and compressed PDF") : tr("PDF preview · %1").arg(variant.profile.name));
        dialog.resize(compare ? 1250 : 930, 750);
        auto *layout = new QVBoxLayout(&dialog);
        auto *controls = new QHBoxLayout;
        layout->addLayout(controls);
        auto *previous = new QPushButton(tr("Previous page"));
        auto *next = new QPushButton(tr("Next page"));
        auto *pageText = new QLabel;
        controls->addWidget(previous);
        controls->addWidget(next);
        controls->addWidget(pageText);
        controls->addStretch();
        auto *zoomOut = new QPushButton(tr("Zoom out"));
        auto *zoomIn = new QPushButton(tr("Zoom in"));
        auto *fit = new QPushButton(tr("Fit width"));
        auto *close = new QPushButton(tr("Close"));
        for (auto *button : {zoomOut, zoomIn, fit, close})
            controls->addWidget(button);
        auto *split = new QSplitter;
        layout->addWidget(split, 1);
        QList<QPdfView *> views;
        const auto pane = [&](const QString &heading, const QString &path) {
            auto *widget = new QWidget;
            auto *column = new QVBoxLayout(widget);
            column->setContentsMargins(2, 2, 2, 2);
            column->addWidget(new QLabel(heading));
            auto *view = new QPdfView(widget);
            auto *document = new QPdfDocument(view);
            if (document->load(path) != QPdfDocument::Error::None)
                return false;
            view->setDocument(document);
            view->setPageMode(QPdfView::PageMode::SinglePage);
            view->setZoomMode(QPdfView::ZoomMode::FitInView);
            view->pageNavigator()->jump(initialPage, {});
            column->addWidget(view);
            views.append(view);
            split->addWidget(widget);
            return true;
        };
        if ((compare && !pane(tr("Original · %1").arg(formatSize(variants[0].bytes)), variants[0].path)) ||
            !pane(tr("%1 · %2").arg(variant.profile.name, formatSize(variant.bytes)), variant.path)) {
            message(tr("Could not load the generated PDF in the preview."), true);
            return;
        }
        const int pages = views.first()->document()->pageCount();
        int currentPage = qMin(initialPage, pages - 1);
        for (auto *view : views)
            view->pageNavigator()->jump(currentPage, {});
        pageText->setText(tr("%1 / %2").arg(currentPage + 1).arg(pages));
        const auto navigate = [&](int delta) {
            currentPage = qBound(0, currentPage + delta, pages - 1);
            for (auto *view : views)
                view->pageNavigator()->jump(currentPage, {}, view->zoomFactor());
            pageText->setText(tr("%1 / %2").arg(currentPage + 1).arg(pages));
        };
        connect(previous, &QPushButton::clicked, &dialog, [&] { navigate(-1); });
        connect(next, &QPushButton::clicked, &dialog, [&] { navigate(1); });
        connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
        connect(fit, &QPushButton::clicked, &dialog, [views] {
            for (auto *view : views) view->setZoomMode(QPdfView::ZoomMode::FitToWidth);
        });
        const auto changeZoom = [views](double factor) {
            const double level = qBound(.2, views.first()->zoomFactor() * factor, 8.0);
            for (auto *view : views) {
                view->setZoomMode(QPdfView::ZoomMode::Custom);
                view->setZoomFactor(level);
            }
        };
        connect(zoomOut, &QPushButton::clicked, &dialog, [=] { changeZoom(.8); });
        connect(zoomIn, &QPushButton::clicked, &dialog, [=] { changeZoom(1.25); });
        if (views.size() == 2) {
            const auto link = [&dialog](QScrollBar *a, QScrollBar *b) {
                const auto oneWay = [&dialog](QScrollBar *from, QScrollBar *to) {
                    connect(from, &QScrollBar::valueChanged, &dialog, [=](int position) {
                        const QSignalBlocker guard(to);
                        if (from->maximum() > 0)
                            to->setValue(qRound(qreal(position) * to->maximum() / from->maximum()));
                    });
                };
                oneWay(a, b);
                oneWay(b, a);
            };
            link(views[0]->verticalScrollBar(), views[1]->verticalScrollBar());
            link(views[0]->horizontalScrollBar(), views[1]->horizontalScrollBar());
        }
        dialog.exec();
    });
}

void Window::savePdf(int index)
{
    ensureVariant(index, [this, index](const Variant &variant) {
        if (variant.target && !variant.achieved &&
            QMessageBox::question(this, tr("Target size exceeded"),
                tr("This PDF is %1. The requested limit was %2. Save this result anyway?")
                    .arg(formatSize(variant.bytes), formatSize(variant.target))) != QMessageBox::Yes)
            return;
        const QString base = outputBase(session->title);
        const QString proposal = QDir(QSettings().value("export/directory", QDir::homePath()).toString())
            .filePath(base + (index == 0 ? tr(" - Original") : QString{}) + ".pdf");
        auto path = QFileDialog::getSaveFileName(this, tr("Save PDF"), proposal, tr("PDF documents (*.pdf)"));
        if (path.isEmpty())
            return;
        const QString final = pdfSuffix(path);
        if (final != path && QFileInfo::exists(final) && QMessageBox::question(this, tr("Replace PDF"),
            tr("Replace the existing file %1?").arg(QFileInfo(final).fileName())) != QMessageBox::Yes)
            return;
        QString error;
        if (!copyPdf(variant.path, final, &error)) {
            message(tr("Could not save the PDF. %1").arg(error), true);
            return;
        }
        lastExport = final;
        QSettings().setValue("export/directory", QFileInfo(final).absolutePath());
        session->completed = true;
        saveSession();
        message(tr("Saved %1 · %2").arg(QFileInfo(final).fileName(), formatSize(variant.bytes)));
    });
}

void Window::saveAll()
{
    if (!canWork() || session->pages.isEmpty())
        return;
    const QString folder = QFileDialog::getExistingDirectory(this, tr("Save all PDF variants"),
        QSettings().value("export/directory", QDir::homePath()).toString());
    if (folder.isEmpty())
        return;
    const auto &attempt = variants[targetIndex];
    if (attempt.bytes && !attempt.achieved && QMessageBox::question(this, tr("Target size exceeded"),
        tr("The target variant is %1 and exceeded the requested limit of %2. Save all variants including this attempt?")
            .arg(formatSize(attempt.bytes), formatSize(attempt.target))) != QMessageBox::Yes)
        return;
    const QString base = outputBase(session->title);
    QStringList destinations;
    bool overwrite = false;
    for (const auto &suffix : variantSuffixes) {
        const QString path = QDir(folder).filePath(base + " - " + suffix + ".pdf");
        destinations << path;
        overwrite |= QFileInfo::exists(path);
    }
    if (overwrite && QMessageBox::question(this, tr("Replace existing PDFs"),
        tr("Replace existing variants with matching filenames in this folder?")) != QMessageBox::Yes)
        return;
    if (!begin(tr("Generating and saving PDF variants…")))
        return;
    const auto job = pdfJob(*session);
    const auto existing = variants;
    const auto flag = cancel;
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
                if (!copyPdf(output[i].path, destinations[i], &error))
                    break;
                ++saved;
            }
        }
        return std::make_tuple(output, error, saved);
    }, [this, flag, folder, destinations](const std::tuple<QList<Variant>, QString, int> &result) {
        const auto &[savedVariants, error, saved] = result;
        variants = savedVariants;
        if (saved > 0) {
            lastExport = destinations.first();
            QSettings().setValue("export/directory", folder);
            session->completed = !*flag && error.isEmpty();
            saveSession();
        }
        updateVariants();
        variantDetails();
        end();
        message(!error.isEmpty() ? tr("Saved %1 PDFs before an error. %2").arg(saved).arg(error) :
                *flag ? tr("Cancelled after saving %1 PDFs.").arg(saved) : tr("Saved %1 PDF variants.").arg(saved),
                !error.isEmpty() && !closing);
    });
}

void Window::openFolder()
{
    QString path;
    if (!lastExport.isEmpty())
        path = QFileInfo(lastExport).absolutePath();
    else if (const int row = currentVariant(); row < variants.size() && !variants[row].path.isEmpty())
        path = QFileInfo(variants[row].path).absolutePath();
    else
        path = session ? session->directory : QDir::homePath();
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path)))
        message(tr("Could not open the folder."), true);
}

void Window::useVariant(int action)
{
    ensureVariant(currentVariant(), [this, action](const Variant &variant) {
        if (action == 0) {
            const QString folder = QDir(session->directory).filePath("shared");
            const QString clipboardDir = QDir(folder).filePath(uniqueName({}));
            const QString path = QDir(clipboardDir).filePath(outputBase(session->title) + ".pdf");
            QString error;
            if (!privateDirectory(folder) || !privateDirectory(clipboardDir) || !copyPdf(variant.path, path, &error)) {
                message(tr("Could not prepare the PDF for the clipboard. %1").arg(error), true);
                return;
            }
            auto *data = new QMimeData;
            data->setUrls({QUrl::fromLocalFile(path)});
            data->setData("application/x-kde-cutselection", "0");
            QApplication::clipboard()->setMimeData(data);
            message(tr("PDF copied to the clipboard as a file."));
        } else if (action == 1) {
            if (!QDesktopServices::openUrl(QUrl::fromLocalFile(variant.path)))
                message(tr("Could not open the default PDF viewer."), true);
        } else {
            const QString proposal = QDir(QSettings().value("export/directory", QDir::homePath()).toString())
                .filePath(outputBase(session->title) + ".pdf");
            const auto save = QFileDialog::getSaveFileName(this, tr("Save attachment for your email client"), proposal,
                tr("PDF documents (*.pdf)"));
            if (save.isEmpty())
                return;
            const QString path = pdfSuffix(save);
            if (path != save && QFileInfo::exists(path) && QMessageBox::question(this, tr("Replace PDF"),
                tr("Replace the existing file %1?").arg(QFileInfo(path).fileName())) != QMessageBox::Yes)
                return;
            QString error;
            if (!copyPdf(variant.path, path, &error)) {
                message(tr("Could not save the attachment. %1").arg(error), true);
                return;
            }
            lastExport = path;
            QSettings().setValue("export/directory", QFileInfo(path).absolutePath());
            session->completed = true;
            saveSession();
            composeAttachment(path);
        }
    });
}

void Window::composeAttachment(const QString &path)
{
    const auto launch = [this, path](const QString &handler) {
        const auto command = mailCommand(handler, path, QStandardPaths::findExecutable("thunderbird"));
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
        launch({});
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

}
