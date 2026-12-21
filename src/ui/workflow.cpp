#include "ui/window.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QInputDialog>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QStorageInfo>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>

namespace dupleo {

void Window::scannerSettings()
{
    if (busy)
        return;
    auto options = loadScanOptions();
    if (chooseScanner(this, options))
        message(tr("Scanner settings saved for the next scan."));
}

void Window::newScan(bool duplex, bool mock, bool calibrationRun)
{
    if (busy)
        return;
    auto options = loadScanOptions();
    if (mock) {
        options = {};
        options.mock = true;
        options.source = "ADF";
        options.dpi = 300;
    } else if (options.device.isEmpty() && !chooseScanner(this, options)) {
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
    session = std::move(created);
    session->title = mock ? tr("Sample manual duplex") : calibrationRun ? tr("Scanner calibration") : tr("Untitled scan");
    if (calibrationRun)
        session->options.order = {};
    calibrating = calibrationRun;
    session->calibration = calibrationRun;
    mockSheets = 5;
    undoHistory.clear();
    redoHistory.clear();
    lastExport.clear();
    saveSession();
    resetVariants();
    refreshList();
    refresh();
    message(mock ? tr("The sample uses a virtual feeder. Select Start scanning to begin.") :
                   tr("Load the sheets into the selected scanner, then start scanning."));
}

void Window::recovery(bool startup)
{
    if (busy)
        return;
    const auto paths = Session::available();
    if (paths.isEmpty()) {
        if (!startup)
            message(tr("There are no saved sessions."));
        return;
    }
    QDialog picker(this);
    picker.setWindowTitle(tr("Saved scan sessions"));
    picker.resize(535, 380);
    auto *layout = new QVBoxLayout(&picker);
    auto *items = new QListWidget;
    items->setSelectionMode(QAbstractItemView::SingleSelection);
    layout->addWidget(items);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel);
    auto *restore = buttons->addButton(tr("Restore"), QDialogButtonBox::AcceptRole);
    auto *remove = buttons->addButton(tr("Delete session…"), QDialogButtonBox::DestructiveRole);
    layout->addWidget(buttons);
    for (const auto &path : paths) {
        QFile file(QDir(path).filePath("session.json"));
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QJsonObject data = QJsonDocument::fromJson(file.readAll()).object();
        if (startup && data["completed"].toBool())
            continue;
        QString title = data["title"].toString(tr("Untitled"));
        if (session && path == session->directory)
            title = tr("%1 (current)").arg(title);
        auto *item = new QListWidgetItem(tr("%1 · %2")
            .arg(title, QLocale().toString(QFileInfo(file).lastModified(), QLocale::ShortFormat)));
        item->setData(Qt::UserRole, path);
        items->addItem(item);
    }
    if (!items->count())
        return;
    items->setCurrentRow(0);
    connect(buttons, &QDialogButtonBox::rejected, &picker, &QDialog::reject);
    connect(restore, &QPushButton::clicked, &picker, &QDialog::accept);
    connect(items, &QListWidget::itemDoubleClicked, &picker, &QDialog::accept);
    connect(remove, &QPushButton::clicked, &picker, [&, this] {
        auto *item = items->currentItem();
        if (!item || QMessageBox::question(&picker, tr("Delete session"),
            tr("Permanently delete the scanned images and cached PDFs for this session?")) != QMessageBox::Yes)
            return;
        QString error;
        const QString path = item->data(Qt::UserRole).toString();
        const bool current = session && path == session->directory;
        auto stored = current ? nullptr : Session::open(path, &error);
        auto *entry = current ? session.get() : stored.get();
        if (!entry || !entry->remove()) {
            message(error.isEmpty() ? tr("Could not delete the session.") : error, true);
            return;
        }
        if (current) {
            session.reset();
            undoHistory.clear();
            redoHistory.clear();
            lastExport.clear();
            resetVariants();
            refreshList();
            refresh();
        }
        delete items->takeItem(items->row(item));
        if (!items->count())
            picker.reject();
    });
    if (picker.exec() != QDialog::Accepted || !items->currentItem())
        return;
    const QString selectedPath = items->currentItem()->data(Qt::UserRole).toString();
    if (session && selectedPath == session->directory)
        return;
    QString error;
    auto restored = Session::open(selectedPath, &error);
    if (!restored) {
        message(error, true);
        return;
    }
    session = std::move(restored);
    calibrating = session->calibration;
    mockSheets = 5;
    undoHistory.clear();
    redoHistory.clear();
    lastExport.clear();
    resetVariants();
    refreshList(0);
    refresh();
    message(tr("Restored %1.").arg(session->title));
}

void Window::applicationSettings()
{
    QSettings settings;
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Dupleo Settings"));
    auto *form = new QFormLayout(&dialog);
    auto *limit = new QDoubleSpinBox;
    limit->setRange(0, 1000);
    limit->setSuffix(tr(" MB"));
    limit->setSpecialValueText(tr("No total message limit"));
    limit->setValue(settings.value("email/messageMB", 25).toDouble());
    auto *reserve = new QDoubleSpinBox;
    reserve->setRange(0, 1000);
    reserve->setSuffix(tr(" MB"));
    reserve->setValue(settings.value("email/reserveMB", 1).toDouble());
    auto *attachment = new QDoubleSpinBox;
    attachment->setRange(0, 1000);
    attachment->setSuffix(tr(" MB"));
    attachment->setSpecialValueText(tr("No separate limit"));
    attachment->setValue(settings.value("email/attachmentMB", 0).toDouble());
    auto *detect = new QCheckBox(tr("Mark suspected blank pages after scanning"));
    detect->setChecked(settings.value("blank/automatic", false).toBool());
    auto *contrast = new QSpinBox;
    contrast->setRange(5, 120);
    contrast->setValue(settings.value("blank/contrast", 27).toInt());
    auto *ink = new QDoubleSpinBox;
    ink->setRange(0, 5);
    ink->setDecimals(2);
    ink->setSingleStep(.05);
    ink->setSuffix("%");
    ink->setValue(settings.value("blank/ink", .13).toDouble());
    auto *days = new QSpinBox;
    days->setRange(0, 3650);
    days->setSpecialValueText(tr("Keep completed sessions"));
    days->setSuffix(tr(" days"));
    days->setValue(settings.value("sessions/cleanupDays", 0).toInt());
    form->addRow(tr("Maximum total email message"), limit);
    form->addRow(tr("Space reserved for message and other files"), reserve);
    form->addRow(tr("Separate PDF attachment limit"), attachment);
    form->addRow(detect);
    form->addRow(tr("Blank detection contrast threshold"), contrast);
    form->addRow(tr("Maximum ink for a suspected blank page"), ink);
    form->addRow(tr("Clean up completed sessions after"), days);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted)
        return;
    settings.setValue("email/messageMB", limit->value());
    settings.setValue("email/reserveMB", reserve->value());
    settings.setValue("email/attachmentMB", attachment->value());
    settings.setValue("blank/automatic", detect->isChecked());
    settings.setValue("blank/contrast", contrast->value());
    settings.setValue("blank/ink", ink->value());
    settings.setValue("sessions/cleanupDays", days->value());
    variantDetails();
}

void Window::workflowAction()
{
    if (!canWork())
        return;
    if (session->state == "front")
        scan(session->duplex ? "Front" : "Scan", !session->fronts.isEmpty());
    else if (session->state == "flip" || session->state == "back" || session->state == "mismatch")
        scan("Back", !session->backs.isEmpty());
}

void Window::scan(const QString &side, bool append, QList<int> replace)
{
    if (!begin(side == "Back" ? tr("Scanning back sides…") :
               side == "Front" ? tr("Scanning front sides…") : tr("Scanning pages…")))
        return;
    auto &pass = side == "Back" ? session->backs : session->fronts;
    if (replace.isEmpty()) {
        if (!append)
            pass.clear();
        session->state = side == "Back" ? "back" : "front";
    } else {
        undoHistory.append(session->pages);
        redoHistory.clear();
        session->completed = false;
    }
    session->acquisition = uniqueName({});
    if (!saveSession()) {
        end();
        message(tr("Could not save the acquisition state. Free space or check session permissions."), true);
        return;
    }
    refreshList();
    refresh();
    const int limit = replace.isEmpty() ? 0 : replace.size();
    ScanRequest request{session->options, session->sources(), side, limit, mockSheets,
                        append && replace.isEmpty() ? int(pass.size()) : 0, {}};
    const Cancel flag = cancel;
    run([this, request, replace, flag, directory = session->directory, batch = session->acquisition] {
        std::unique_ptr<ScannerBackend> scanner;
        if (request.options.mock)
            scanner = std::make_unique<MockScanner>();
        else
            scanner = std::make_unique<SaneScanner>();
        return scanner->scan(request, flag, [this, request, replace, flag, directory, batch, index = 0](const Page &p) mutable {
            const int position = index++;
            const bool journaled = Session::recordPage(directory, batch, position, p,
                position < replace.size() ? replace[position] : -1);
            QMetaObject::invokeMethod(this, [this, p, request, replace, flag, position, journaled] {
                if (position < replace.size()) {
                    auto &old = session->pages[replace[position]];
                    Page replacement = p;
                    replacement.side = old.side == "Front" || old.side == "Back" ? old.side : QStringLiteral("Scan");
                    replacement.rotation = old.rotation;
                    old = replacement;
                } else if (replace.isEmpty()) {
                    auto &current = request.side == "Back" ? session->backs : session->fronts;
                    current.append(p);
                    addItem(p, current.size() - 1);
                    if (list->currentRow() < 0)
                        list->setCurrentRow(0);
                }
                ++scanned;
                const bool saved = saveSession();
                if (!saved || !journaled) {
                    *flag = true;
                    message(tr("Session storage failed. Check free disk space and permissions."));
                } else {
                    message(tr("%1 pages scanned in this pass").arg(scanned));
                }
                refresh();
            }, Qt::QueuedConnection);
        });
    }, [this, side, replace](const ScanResult &result) { finishPass(side, result, replace); });
}

void Window::finishPass(const QString &side, const ScanResult &result, const QList<int> &replace)
{
    end();
    session->finishAcquisition();
    if (!replace.isEmpty()) {
        if (!result.count && !undoHistory.isEmpty())
            undoHistory.removeLast();
        if (result.count)
            resetVariants(true);
        refreshList(replace.first());
        refresh();
        if (result.count < replace.size() && result.error.isEmpty() && !result.cancelled)
            message(tr("Rescanned %1 of %2 selected pages. The remaining originals are still in the document.")
                .arg(result.count).arg(replace.size()), true);
    } else if (side == "Back") {
        if (result.cancelled || !result.error.isEmpty()) {
            session->state = "back";
        } else {
            reconstructDocument();
            return;
        }
    } else if (!result.cancelled && result.error.isEmpty() && !session->fronts.isEmpty()) {
        if (session->duplex) {
            session->state = "flip";
        } else {
            session->pages = session->fronts;
            readyDocument();
            return;
        }
    }
    saveSession();
    refresh();
    if (result.cancelled)
        message(tr("Scan cancelled. Successfully scanned pages were saved."));
    else if (!result.error.isEmpty())
        message(result.error, !closing);
    else if (!replace.isEmpty())
        message(tr("%1 selected pages rescanned.").arg(result.count));
    else
        message(tr("Front sides saved. Flip the stack when ready."));
}

void Window::reconstructDocument()
{
    bool matched;
    const auto pages = reconstruct(session->fronts, session->backs, session->options.order, &matched);
    if (!matched || pages.isEmpty()) {
        session->state = "mismatch";
        saveSession();
        refreshList();
        refresh();
        message(tr("The counts differ. Scan more backs, rescan or assign pages and insert blanks."));
        return;
    }
    session->pages = pages;
    readyDocument();
    if (calibrating && !closing)
        configureOrder(true);
}

void Window::readyDocument()
{
    session->state = "review";
    session->completed = false;
    saveSession();
    resetVariants();
    refreshList(0);
    refresh();
    message(tr("Review the reconstructed pages and select a compression profile."));
    if (closing || calibrating || session->pages.isEmpty())
        return;
    if (QSettings().value("blank/automatic", false).toBool())
        detectBlank();
    else
        compression(false);
}

void Window::manualAssignment()
{
    if (!canWork())
        return;
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Assign front and back pages"));
    dialog.resize(780, 500);
    auto *layout = new QVBoxLayout(&dialog);
    auto *text = new QLabel(tr("Drag pages into reading order in each column. Each row makes one pair. Insert a blank at a missing position, then verify both sides before combining."));
    text->setWordWrap(true);
    layout->addWidget(text);
    auto *columns = new QHBoxLayout;
    layout->addLayout(columns, 1);
    auto *image = new QLabel(tr("Select a page to inspect it"));
    image->setMinimumSize(250, 190);
    image->setAlignment(Qt::AlignCenter);
    image->setWordWrap(true);
    Pages fronts = session->fronts;
    Pages backs = session->backs;
    if (session->options.order.reverseFront) std::reverse(fronts.begin(), fronts.end());
    if (session->options.order.reverseBack) std::reverse(backs.begin(), backs.end());
    const auto column = [&](const QString &heading, const Pages &pages, const QString &side, int rotation) {
        auto *layout = new QVBoxLayout;
        columns->addLayout(layout);
        layout->addWidget(new QLabel(heading));
        auto *items = new QListWidget;
        items->setDragDropMode(QAbstractItemView::InternalMove);
        items->setDefaultDropAction(Qt::MoveAction);
        layout->addWidget(items);
        for (int i = 0; i < pages.size(); ++i) {
            Page page = pages[i];
            page.rotation = (page.rotation + rotation) % 360;
            auto *item = new QListWidgetItem(page.file.isEmpty() ? tr("Blank") : tr("%1 %2").arg(heading).arg(i + 1));
            item->setData(Qt::UserRole, page.json().toVariantMap());
            items->addItem(item);
        }
        auto *add = new QPushButton(tr("Insert blank here"));
        auto *remove = new QPushButton(tr("Exclude selected page…"));
        layout->addWidget(add);
        layout->addWidget(remove);
        connect(add, &QPushButton::clicked, &dialog, [this, items, side] {
            auto *item = new QListWidgetItem(tr("Blank"));
            item->setData(Qt::UserRole, Page{{}, side, 0, session->options.dpi, true, true}.json().toVariantMap());
            items->insertItem(items->currentRow() < 0 ? items->count() : items->currentRow(), item);
            items->setCurrentItem(item);
        });
        connect(remove, &QPushButton::clicked, &dialog, [items, &dialog] {
            auto *item = items->currentItem();
            if (!item)
                return;
            if (item->data(Qt::UserRole).toMap().value("file").toString().isEmpty() ||
                QMessageBox::question(&dialog, tr("Exclude page from pairing"),
                    tr("Exclude this page from the combined document? The original is kept in the scan session.")) ==
                    QMessageBox::Yes)
                delete items->takeItem(items->currentRow());
        });
        connect(items, &QListWidget::currentItemChanged, &dialog, [this, &dialog, image](QListWidgetItem *item) {
            if (!item)
                return;
            const auto page = Page::fromJson(QJsonObject::fromVariantMap(item->data(Qt::UserRole).toMap()));
            static const char *request = "request";
            const int serial = image->property(request).toInt() + 1;
            image->setProperty(request, serial);
            auto *watch = new QFutureWatcher<QImage>(&dialog);
            connect(watch, &QFutureWatcherBase::finished, &dialog, [watch, image, serial] {
                const auto pic = watch->result();
                watch->deleteLater();
                if (image->property("request").toInt() == serial)
                    image->setPixmap(QPixmap::fromImage(pic));
            });
            watch->setFuture(QtConcurrent::run(&previews, [directory = session->sources(), page, land = session->options.landscape] {
                return pageImage(directory, page, land, 250);
            }));
        });
        return items;
    };
    auto *left = column(tr("Front"), fronts, "Front", session->options.order.frontRotation);
    auto *right = column(tr("Back"), backs, "Back", session->options.order.backRotation);
    columns->addWidget(image, 1);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Combine pages"));
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        if (left->count() == 0 || left->count() != right->count()) {
            QMessageBox::information(&dialog, tr("Check page counts"),
                tr("Each front must have a back. Insert explicit blanks at missing positions before combining."));
            return;
        }
        dialog.accept();
    });
    if (dialog.exec() != QDialog::Accepted)
        return;
    session->pages.clear();
    for (int row = 0; row < left->count(); ++row)
        for (auto *items : {left, right})
            session->pages.append(Page::fromJson(QJsonObject::fromVariantMap(items->item(row)->data(Qt::UserRole).toMap())));
    readyDocument();
}

void Window::calibration()
{
    if (busy)
        return;
    if (QMessageBox::information(this, tr("Manual duplex calibration"),
        tr("Use two or three A4 sheets. Write a large page number and an arrow pointing to the top of each side. "
           "Put 1 and 2 on the first sheet, 3 and 4 on the second, and 5 and 6 on the third if used. "
           "Load the odd sides for the first pass, then flip the stack as shown. After scanning, choose the order "
           "and rotations that make the preview read 1, 2, 3, 4 and optionally 5, 6 upright."),
        QMessageBox::Ok | QMessageBox::Cancel) == QMessageBox::Ok)
        newScan(true, false, true);
}

void Window::configureOrder(bool saveProfile)
{
    if (!canWork() || session->fronts.isEmpty() || session->fronts.size() != session->backs.size()) {
        message(tr("Reconstruction requires two saved passes with equal page counts."), true);
        return;
    }
    if (!saveProfile && QMessageBox::question(this, tr("Reconstruct scanned passes"),
        tr("Rebuild the document from the scanned passes? Use Undo to restore the current edited pages.")) != QMessageBox::Yes)
        return;
    QDialog dialog(this);
    dialog.setWindowTitle(saveProfile ? tr("Finish duplex calibration") : tr("Duplex reconstruction order"));
    dialog.resize(780, 390);
    auto *layout = new QVBoxLayout(&dialog);
    if (saveProfile)
        layout->addWidget(new QLabel(tr("Choose settings so the numbered pages read in ascending order and all arrows point up.")));
    auto *form = new QFormLayout;
    auto *order = new QComboBox;
    order->addItems({tr("Front normal, back reversed"), tr("Front normal, back normal"),
                     tr("Front reversed, back reversed"), tr("Front reversed, back normal")});
    const auto initial = session->options.order;
    order->setCurrentIndex((initial.reverseFront ? 2 : 0) + (initial.reverseBack ? 0 : 1));
    auto *front = new QComboBox;
    auto *back = new QComboBox;
    for (int angle : {0, 90, 180, 270}) {
        front->addItem(tr("%1°").arg(angle), angle);
        back->addItem(tr("%1°").arg(angle), angle);
    }
    front->setCurrentIndex(front->findData(initial.frontRotation));
    back->setCurrentIndex(back->findData(initial.backRotation));
    form->addRow(tr("Page order"), order);
    form->addRow(tr("Front rotation"), front);
    form->addRow(tr("Back rotation"), back);
    layout->addLayout(form);
    auto *pictures = new QHBoxLayout;
    layout->addLayout(pictures, 1);
    QList<QLabel *> illustrations;
    for (int i = 0; i < qMin<qsizetype>(6, session->fronts.size() * 2); ++i) {
        auto *picture = new QLabel;
        picture->setAlignment(Qt::AlignCenter);
        picture->setMinimumWidth(85);
        pictures->addWidget(picture);
        illustrations.append(picture);
    }
    const auto selectedOrder = [=] {
        return Order{order->currentIndex() >= 2, order->currentIndex() % 2 == 0,
                     front->currentData().toInt(), back->currentData().toInt()};
    };
    const auto refreshPictures = [&, this] {
        const auto pages = reconstruct(session->fronts, session->backs, selectedOrder());
        const int generation = dialog.property("previewRevision").toInt() + 1;
        dialog.setProperty("previewRevision", generation);
        auto *watch = new QFutureWatcher<QList<QImage>>(&dialog);
        connect(watch, &QFutureWatcherBase::finished, &dialog, [&dialog, watch, generation, illustrations] {
            const auto images = watch->result();
            watch->deleteLater();
            if (dialog.property("previewRevision").toInt() == generation)
                for (int i = 0; i < images.size(); ++i)
                    illustrations[i]->setPixmap(QPixmap::fromImage(images[i]));
        });
        watch->setFuture(QtConcurrent::run(&previews, [pages, count = illustrations.size(),
                                                       directory = session->sources(), land = session->options.landscape] {
            QList<QImage> images;
            for (int i = 0; i < count; ++i)
                images.append(pageImage(directory, pages[i], land, 145));
            return images;
        }));
    };
    for (auto *box : {order, front, back})
        connect(box, &QComboBox::currentIndexChanged, &dialog, refreshPictures);
    refreshPictures();
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText(saveProfile ? tr("Save scanner profile") : tr("Apply"));
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted)
        return;
    session->options.order = selectedOrder();
    if (saveProfile) {
        QSettings settings;
        auto stored = settings.value("scanner/profiles").toMap();
        stored.insert(session->options.device, session->options.order.json().toVariantMap());
        settings.setValue("scanner/profiles", stored);
        auto options = loadScanOptions();
        if (options.device == session->options.device) {
            options.order = session->options.order;
            storeScanOptions(options);
        }
        calibrating = false;
        session->calibration = false;
    }
    edit(reconstruct(session->fronts, session->backs, session->options.order), 0);
    saveSession();
    if (saveProfile)
        message(tr("Calibration saved for this scanner and backend."));
}

void Window::importDocuments()
{
    if (busy)
        return;
    const auto paths = QFileDialog::getOpenFileNames(this, tr("Import PDF or image files"), {},
        tr("Documents and images (*.pdf *.png *.jpg *.jpeg *.tif *.tiff *.bmp *.webp *.gif *.pnm *.ppm *.pgm *.pbm);;All files (*)"));
    if (paths.isEmpty())
        return;
    if (!session || session->state != "review") {
        auto options = loadScanOptions();
        QString error;
        auto created = Session::create(options, false, &error);
        if (!created) {
            message(error, true);
            return;
        }
        session = std::move(created);
        session->state = "review";
        session->title = QFileInfo(paths.first()).completeBaseName();
        undoHistory.clear();
        redoHistory.clear();
        lastExport.clear();
        calibrating = false;
        saveSession();
        resetVariants();
        refreshList();
    }
    if (!begin(tr("Importing pages…")))
        return;
    const Pages before = session->pages;
    const QString directory = session->sources();
    const Cancel flag = cancel;
    session->acquisition = uniqueName({});
    if (!saveSession()) {
        end();
        message(tr("Could not save the import state. Check session storage."), true);
        return;
    }
    run([this, paths, directory, flag, root = session->directory, batch = session->acquisition] {
        return importFiles(paths, directory, flag, [this, flag, root, batch, position = 0](const Page &page) mutable {
            const bool journaled = Session::recordPage(root, batch, position++, page);
            QMetaObject::invokeMethod(this, [this, page, flag, journaled] {
                session->pages.append(page);
                session->completed = false;
                addItem(page, session->pages.size() - 1);
                if (list->currentRow() < 0)
                    list->setCurrentRow(0);
                const bool saved = saveSession();
                if (!saved || !journaled)
                    *flag = true;
                refresh();
                message(tr("%1 pages imported").arg(++scanned));
            }, Qt::QueuedConnection);
        });
    }, [this, before, flag](const QString &error) {
        end();
        session->finishAcquisition();
        if (session->pages != before) {
            undoHistory.append(before);
            redoHistory.clear();
            resetVariants(true);
            refreshList();
        }
        refresh();
        if (!error.isEmpty())
            message(error, !closing);
        else if (*flag)
            message(tr("Import cancelled. Imported pages were saved."));
        else if (!closing)
            compression(false);
    });
}

QList<int> Window::selected() const
{
    QList<int> rows;
    for (const auto *item : list->selectedItems())
        rows.append(list->row(item));
    std::sort(rows.begin(), rows.end());
    return rows;
}

void Window::edit(const Pages &pages, int row)
{
    if (!canWork() || session->state != "review" || pages == session->pages)
        return;
    undoHistory.append(session->pages);
    if (undoHistory.size() > 40)
        undoHistory.removeFirst();
    redoHistory.clear();
    session->pages = pages;
    session->completed = false;
    saveSession();
    resetVariants(true);
    refreshList(row);
    refresh();
}

void Window::history(bool redo)
{
    if (!canWork())
        return;
    auto &from = redo ? redoHistory : undoHistory;
    auto &to = redo ? undoHistory : redoHistory;
    if (from.isEmpty())
        return;
    to.append(session->pages);
    session->pages = from.takeLast();
    session->completed = false;
    saveSession();
    resetVariants(true);
    refreshList();
    refresh();
}

void Window::rotate(int angle, bool all)
{
    auto pages = session->pages;
    const auto rows = selected();
    for (int i = 0; i < pages.size(); ++i)
        if (all || rows.contains(i))
            pages[i].rotation = (pages[i].rotation + angle) % 360;
    edit(pages);
}

void Window::deleteSelected()
{
    auto pages = session->pages;
    auto rows = selected();
    for (auto i = rows.rbegin(); i != rows.rend(); ++i)
        pages.removeAt(*i);
    edit(pages);
}

void Window::duplicate()
{
    auto pages = session->pages;
    auto rows = selected();
    for (auto i = rows.rbegin(); i != rows.rend(); ++i)
        pages.insert(*i + 1, pages[*i]);
    edit(pages);
}

void Window::blank()
{
    auto pages = session->pages;
    const int index = list->currentRow() + 1;
    pages.insert(index, Page{{}, {}, 0, session->options.dpi, true, true});
    edit(pages, index);
}

void Window::confirmBlank()
{
    auto pages = session->pages;
    for (const int row : selected())
        pages[row].confirmed = true;
    edit(pages);
}

void Window::removeBlank()
{
    Pages pages;
    for (const auto &page : session->pages)
        if (!page.confirmed)
            pages.append(page);
    edit(pages);
}

void Window::detectBlank()
{
    if (!canWork() || session->pages.isEmpty() || !begin(tr("Checking pages for blank content…")))
        return;
    const auto pages = session->pages;
    const auto options = session->options;
    const auto directory = session->sources();
    const auto flag = cancel;
    QSettings settings;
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
        edit(pages);
        const auto count = std::count_if(pages.begin(), pages.end(), [](const Page &p) { return p.suspected; });
        message(tr("%1 suspected blank pages. Review the marked pages before removing them.").arg(count));
        if (!closing)
            compression(false);
    });
}

void Window::rescan()
{
    const auto rows = selected();
    if (rows.isEmpty())
        return;
    if (!session->options.mock && session->options.device.isEmpty()) {
        auto setup = loadScanOptions();
        if (setup.device.isEmpty() && !chooseScanner(this, setup))
            return;
        setup.landscape = session->options.landscape;
        session->options = setup;
        saveSession();
    }
    if (QMessageBox::question(this, tr("Rescan selected pages"),
        tr("Load %1 replacement sides facing the scanner, in the same order as the selected page numbers. "
           "The scanner will replace those pages in order.").arg(rows.size())) == QMessageBox::Yes)
        scan("Scan", false, rows);
}

void Window::setTitle()
{
    bool ok;
    const QString title = QInputDialog::getText(this, tr("Rename document"), tr("Filename without .pdf"),
        QLineEdit::Normal, session->title, &ok).trimmed();
    if (ok && !title.isEmpty()) {
        session->title = title;
        saveSession();
        refresh();
    }
}
}
