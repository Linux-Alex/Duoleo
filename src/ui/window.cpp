#include "ui/window.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QCoreApplication>
#include <QDir>
#include <QDropEvent>
#include <QFileInfo>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QMenuBar>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QSignalBlocker>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSettings>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStorageInfo>
#include <QTableWidget>
#include <QTimer>
#include <QToolBar>
#include <QVBoxLayout>
#include <algorithm>

namespace dupleo {
namespace {
class PageList : public QListWidget {
public:
    std::function<void()> moved;

protected:
    void dropEvent(QDropEvent *event) override
    {
        QListWidget::dropEvent(event);
        if (event->isAccepted() && event->source() == this && moved)
            moved();
    }
};

class FlipDrawing : public QWidget {
    Q_DECLARE_TR_FUNCTIONS(FlipDrawing)
public:
    explicit FlipDrawing(QWidget *parent = nullptr) : QWidget(parent)
    {
        setMinimumHeight(155);
        setMaximumHeight(210);
        setAccessibleName(tr("Turn the entire stack over together and reload it without changing the order of the sheets."));
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const qreal factor = qMin(width() / 430.0, height() / 170.0);
        p.translate((width() - 430 * factor) / 2, (height() - 170 * factor) / 2);
        p.scale(factor, factor);
        const QColor ink = palette().color(QPalette::Text);
        const QColor paper = palette().color(QPalette::Base);
        const QColor accent = palette().color(QPalette::Highlight);
        for (const int x : {46, 291}) {
            for (int layer = 2; layer >= 0; --layer) {
                p.setPen(QPen(ink, 1.6));
                p.setBrush(paper);
                p.drawRoundedRect(QRectF(x + layer * 5, 39 + layer * 6, 90, 67), 4, 4);
            }
            p.setPen(QPen(accent, 3));
            const int mark = x == 46 ? 54 : 86;
            p.drawLine(x + 13, mark, x + 53, mark);
            p.drawLine(x + 13, mark + 7, x + 40, mark + 7);
            p.setPen(ink);
            p.drawText(QRect(x - 25, 122, 140, 25), Qt::AlignCenter, x == 46 ? tr("Fronts scanned") : tr("Reload flipped stack"));
        }
        p.setPen(QPen(accent, 3, Qt::SolidLine, Qt::RoundCap));
        p.setBrush(Qt::NoBrush);
        QPainterPath arrow(QPointF(161, 88));
        arrow.cubicTo(180, 39, 239, 31, 267, 80);
        p.drawPath(arrow);
        p.drawLine(QPointF(267, 80), QPointF(251, 72));
        p.drawLine(QPointF(267, 80), QPointF(269, 62));
    }
};

QString pageLabel(const Page &page, int index)
{
    QString label = QString::number(index + 1);
    if (page.side == "Front")
        label += QStringLiteral(" · ") + Window::tr("Front");
    if (page.side == "Back")
        label += QStringLiteral(" · ") + Window::tr("Back");
    if (page.file.isEmpty())
        label += QStringLiteral(" · ") + Window::tr("Blank");
    else if (page.confirmed)
        label += QStringLiteral(" · ") + Window::tr("Confirmed blank");
    else if (page.suspected)
        label += QStringLiteral(" · ") + Window::tr("Review blank");
    return label;
}
}

Window::Window(bool demo)
{
    previews.setMaxThreadCount(2);
    const QSettings settings;
    custom = {settings.value("compression/customName", tr("Custom")).toString(),
              settings.value("compression/customDpi", 180).toInt(),
              settings.value("compression/customQuality", 72).toInt(),
              Colour(settings.value("compression/customColour", 0).toInt()),
              Codec(settings.value("compression/customCodec", 1).toInt())};
    target = {settings.value("compression/targetBytes", 5000000).toLongLong(),
              settings.value("compression/targetDpi", 120).toInt(),
              settings.value("compression/targetQuality", 45).toInt(),
              settings.value("compression/targetGray", false).toBool(),
              settings.value("compression/targetMono", false).toBool()};
    createUi();
    menus();
    restoreGeometry(QSettings().value("window/geometry").toByteArray());
    QTimer::singleShot(0, this, [this, demo] {
        Session::cleanCompleted(QSettings().value("sessions/cleanupDays", 0).toInt());
        if (demo)
            newScan(true, true);
        else
            recovery(true);
    });
    refresh();
}

Window::~Window()
{
    if (cancel)
        *cancel = true;
    previews.clear();
    previews.waitForDone();
}

void Window::createUi()
{
    setWindowTitle(tr("Dupleo"));
    resize(1330, 850);
    setMinimumSize(780, 555);
    auto *split = new QSplitter;
    split->setChildrenCollapsible(false);
    setCentralWidget(split);

    auto *left = new QWidget;
    auto *leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(8, 8, 4, 8);
    leftLayout->addWidget(new QLabel(tr("Pages")));
    auto *pageList = new PageList;
    list = pageList;
    list->setMinimumWidth(150);
    list->setIconSize(QSize(110, 82));
    list->setUniformItemSizes(true);
    list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    list->setAccessibleName(tr("Page thumbnails"));
    leftLayout->addWidget(list, 1);
    split->addWidget(left);

    auto *centre = new QWidget;
    auto *centreLayout = new QVBoxLayout(centre);
    centreLayout->setContentsMargins(8, 8, 8, 8);
    workflow = new QWidget;
    auto *head = new QVBoxLayout(workflow);
    head->setContentsMargins(2, 0, 2, 4);
    step = new QLabel;
    QFont heading = step->font();
    heading.setPointSize(heading.pointSize() + 5);
    heading.setBold(true);
    step->setFont(heading);
    details = new QLabel;
    details->setWordWrap(true);
    head->addWidget(step);
    head->addWidget(details);
    auto *flowButtons = new QHBoxLayout;
    primary = new QPushButton;
    secondary = new QPushButton;
    assign = new QPushButton(tr("Assign pages…"));
    cancelButton = new QPushButton(tr("Cancel"));
    flowButtons->addWidget(primary);
    flowButtons->addWidget(secondary);
    flowButtons->addWidget(assign);
    flowButtons->addWidget(cancelButton);
    flowButtons->addStretch();
    head->addLayout(flowButtons);
    centreLayout->addWidget(workflow);

    middle = new QStackedWidget;
    centreLayout->addWidget(middle, 1);
    landing = new QWidget;
    auto *welcome = new QVBoxLayout(landing);
    welcome->setAlignment(Qt::AlignCenter);
    auto *brand = new QLabel(tr("Dupleo"));
    QFont brandFont = heading;
    brandFont.setPointSize(32);
    brand->setFont(brandFont);
    brand->setAlignment(Qt::AlignCenter);
    welcome->addWidget(brand);
    auto *tagline = new QLabel(tr("Scan. Flip. Combine. Compress."));
    tagline->setAlignment(Qt::AlignCenter);
    welcome->addWidget(tagline);
    welcome->addSpacing(22);
    auto *duplex = new QPushButton(tr("New manual duplex scan"));
    auto *simplex = new QPushButton(tr("New single-sided scan"));
    auto *import = new QPushButton(tr("Import PDF or images"));
    auto *demo = new QPushButton(tr("Try a sample scan"));
    for (auto *button : {duplex, simplex, import, demo})
        welcome->addWidget(button);
    middle->addWidget(landing);

    flip = new QWidget;
    auto *flipLayout = new QVBoxLayout(flip);
    flipLayout->setAlignment(Qt::AlignCenter);
    auto *instructions = new QLabel(tr("Remove the scanned documents, flip the entire stack and place it back into the document feeder."));
    instructions->setWordWrap(true);
    instructions->setAlignment(Qt::AlignCenter);
    instructions->setMaximumWidth(560);
    flipLayout->addWidget(instructions);
    flipLayout->addWidget(new FlipDrawing);
    middle->addWidget(flip);

    review = new QWidget;
    auto *reviewLayout = new QVBoxLayout(review);
    reviewLayout->setContentsMargins(0, 0, 0, 0);
    scroll = new QScrollArea;
    scroll->setAlignment(Qt::AlignCenter);
    scroll->setWidgetResizable(false);
    scroll->setBackgroundRole(QPalette::Mid);
    preview = new QLabel;
    preview->setAlignment(Qt::AlignCenter);
    preview->setAccessibleName(tr("Document preview"));
    scroll->setWidget(preview);
    scroll->viewport()->installEventFilter(this);
    reviewLayout->addWidget(scroll);
    middle->addWidget(review);
    split->addWidget(centre);

    auto *right = new QWidget;
    right->setMinimumWidth(270);
    auto *panel = new QVBoxLayout(right);
    panel->setContentsMargins(4, 8, 8, 8);
    panel->addWidget(new QLabel(tr("Document")));
    properties = new QLabel;
    properties->setWordWrap(true);
    properties->setTextInteractionFlags(Qt::TextSelectableByMouse);
    properties->setTextFormat(Qt::PlainText);
    panel->addWidget(properties);
    panel->addSpacing(10);
    panel->addWidget(new QLabel(tr("Compression")));
    table = new QTableWidget(0, 4);
    table->setHorizontalHeaderLabels({tr("Profile"), tr("DPI"), tr("Size"), tr("Reduction")});
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    table->verticalHeader()->hide();
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    panel->addWidget(table, 1);
    auto *generate = new QPushButton(tr("Generate PDF variants"));
    auto *targetButton = new QPushButton(tr("Compress to target size…"));
    panel->addWidget(generate);
    panel->addWidget(targetButton);
    email = new QLabel;
    email->setWordWrap(true);
    panel->addWidget(email);
    auto *save = new QPushButton(tr("Save PDF…"));
    panel->addWidget(save);
    split->addWidget(right);
    split->setStretchFactor(1, 1);
    split->setSizes({175, 810, 345});

    status = new QLabel;
    status->setTextFormat(Qt::PlainText);
    status->setMinimumWidth(80);
    space = new QLabel;
    progress = new QProgressBar;
    progress->setMaximumWidth(160);
    clock = new QLabel;
    statusBar()->addWidget(status, 1);
    statusBar()->addPermanentWidget(clock);
    statusBar()->addPermanentWidget(progress);
    statusBar()->addPermanentWidget(space);
    elapsed = new QTimer(this);
    thumbnailTimer = new QTimer(this);
    thumbnailTimer->setSingleShot(true);
    thumbnailTimer->setInterval(25);

    connect(duplex, &QPushButton::clicked, this, [this] { newScan(true); });
    connect(simplex, &QPushButton::clicked, this, [this] { newScan(false); });
    connect(import, &QPushButton::clicked, this, &Window::importDocuments);
    connect(demo, &QPushButton::clicked, this, [this] { newScan(true, true); });
    connect(primary, &QPushButton::clicked, this, &Window::workflowAction);
    connect(secondary, &QPushButton::clicked, this, [this] {
        if (session->state == "mismatch" || session->state == "back") {
            if (!session->backs.isEmpty() && QMessageBox::question(this, tr("Rescan back sides"),
                tr("Replace the current back-side pass? The front sides are saved.")) != QMessageBox::Yes)
                return;
            scan("Back");
        } else if (session->duplex) {
            session->state = "flip";
            saveSession();
            refresh();
        } else {
            session->pages = session->fronts;
            readyDocument();
        }
    });
    connect(assign, &QPushButton::clicked, this, &Window::manualAssignment);
    connect(cancelButton, &QPushButton::clicked, this, [this] {
        if (cancel) *cancel = true;
        cancelButton->setEnabled(false);
        message(tr("Cancelling…"));
    });
    connect(list, &QListWidget::currentRowChanged, this, [this] { requestPreview(); });
    connect(list->verticalScrollBar(), &QScrollBar::valueChanged, thumbnailTimer, qOverload<>(&QTimer::start));
    connect(thumbnailTimer, &QTimer::timeout, this, &Window::thumbnails);
    pageList->moved = [this] {
        if (!canWork() || session->state != "review" || reorderPending)
            return;
        reorderPending = true;
        QTimer::singleShot(0, this, [this] {
            reorderPending = false;
            if (!canWork() || session->state != "review" || list->count() != session->pages.size())
                return;
            Pages reordered;
            QSet<int> seen;
            for (int row = 0; row < list->count(); ++row) {
                const int index = list->item(row)->data(Qt::UserRole).toInt();
                if (index < 0 || index >= session->pages.size() || seen.contains(index))
                    return;
                seen.insert(index);
                reordered.append(session->pages[index]);
            }
            edit(reordered, list->currentRow());
        });
    };
    connect(list->model(), &QAbstractItemModel::rowsMoved, this, pageList->moved);
    connect(elapsed, &QTimer::timeout, this, [this] {
        ++seconds;
        clock->setText(tr("%1:%2 elapsed").arg(seconds / 60).arg(seconds % 60, 2, 10, QLatin1Char('0')));
        if (seconds % 10 == 0)
            diskSpace();
    });
    connect(generate, &QPushButton::clicked, this, [this] { compression(true); });
    connect(targetButton, &QPushButton::clicked, this, &Window::targetCompression);
    connect(save, &QPushButton::clicked, this, [this] { savePdf(currentVariant()); });
    connect(table, &QTableWidget::itemSelectionChanged, this, &Window::variantDetails);
    connect(table, &QTableWidget::cellDoubleClicked, this, [this] { previewPdf(false); });
}

void Window::menus()
{
    auto *file = menuBar()->addMenu(tr("&File"));
    auto *editor = menuBar()->addMenu(tr("&Edit"));
    auto *view = menuBar()->addMenu(tr("&View"));
    auto *scanner = menuBar()->addMenu(tr("&Scanner"));
    auto *compress = menuBar()->addMenu(tr("&Compression"));
    auto *exportMenu = menuBar()->addMenu(tr("E&xport"));
    auto *help = menuBar()->addMenu(tr("&Help"));
    auto *bar = addToolBar(tr("Document actions"));
    bar->setObjectName("documentToolbar");
    const auto action = [this](QMenu *menu, const QString &label, const QKeySequence &key, auto callback) {
        auto *item = menu->addAction(label, this, callback);
        item->setShortcut(key);
        return item;
    };
    auto *newDuplex = action(file, tr("New manual duplex scan"), QKeySequence::New, [this] { newScan(true); });
    bar->addAction(newDuplex);
    idleActions << newDuplex
        << action(file, tr("New single-sided scan"), {}, [this] { newScan(false); });
    auto *import = action(file, tr("Import PDF or images…"), QKeySequence::Open, [this] { importDocuments(); });
    bar->addAction(import);
    idleActions << import
        << action(file, tr("Try a sample scan"), {}, [this] { newScan(true, true); })
        << action(file, tr("Recover or delete sessions…"), {}, [this] { recovery(); })
        << action(file, tr("Settings…"), {}, [this] { applicationSettings(); });
    file->addSeparator();
    action(file, tr("Quit"), QKeySequence::Quit, [this] { close(); });
    undoAction = action(editor, tr("Undo"), QKeySequence::Undo, [this] { history(false); });
    redoAction = action(editor, tr("Redo"), QKeySequence::Redo, [this] { history(true); });
    editor->addSeparator();
    auto *rotateAction = action(editor, tr("Rotate selected clockwise"), QKeySequence("Ctrl+R"), [this] { rotate(90, false); });
    bar->addAction(rotateAction);
    editActions << rotateAction
        << action(editor, tr("Rotate selected counterclockwise"), QKeySequence("Ctrl+Shift+R"), [this] { rotate(270, false); })
        << action(editor, tr("Rotate all clockwise"), {}, [this] { rotate(90, true); })
        << action(editor, tr("Rotate all counterclockwise"), {}, [this] { rotate(270, true); })
        << action(editor, tr("Delete selected"), QKeySequence::Delete, [this] { deleteSelected(); })
        << action(editor, tr("Duplicate selected"), QKeySequence("Ctrl+D"), [this] { duplicate(); })
        << action(editor, tr("Insert blank page"), QKeySequence("Ctrl+Insert"), [this] { blank(); })
        << action(editor, tr("Reverse document order"), {}, [this] {
            Pages pages = session->pages;
            std::reverse(pages.begin(), pages.end());
            edit(pages);
        });
    rescanAction = action(editor, tr("Rescan selected pages…"), {}, [this] { rescan(); });
    editor->addSeparator();
    editActions << action(editor, tr("Find suspected blank pages"), {}, [this] { detectBlank(); })
        << action(editor, tr("Confirm selected as blank"), {}, [this] { confirmBlank(); })
        << action(editor, tr("Remove confirmed blank pages"), {}, [this] { removeBlank(); })
        << action(editor, tr("Rename document…"), QKeySequence("F2"), [this] { setTitle(); });
    action(view, tr("Zoom in"), QKeySequence::ZoomIn, [this] { zoom = zoom ? qMin(zoom * 1.25, 5.0) : 1.3; drawPreview(); });
    action(view, tr("Zoom out"), QKeySequence::ZoomOut, [this] { zoom = zoom ? qMax(zoom / 1.25, .2) : .8; drawPreview(); });
    action(view, tr("Fit page"), QKeySequence("Ctrl+0"), [this] { zoom = 0; fitWidth = false; drawPreview(); });
    action(view, tr("Fit width"), QKeySequence("Ctrl+1"), [this] { zoom = 0; fitWidth = true; drawPreview(); });
    action(view, tr("Full-screen preview"), QKeySequence("F11"), [this] { fullScreen(); });
    auto *exit = new QAction(this);
    exit->setShortcut(Qt::Key_Escape);
    addAction(exit);
    connect(exit, &QAction::triggered, this, [this] { if (isFullScreen()) fullScreen(); });
    idleActions << action(scanner, tr("Discover and configure…"), {}, [this] { scannerSettings(); })
        << action(scanner, tr("Calibrate manual duplex…"), {}, [this] { calibration(); });
    editActions << action(scanner, tr("Reconstruct with a different order…"), {}, [this] { configureOrder(false); });
    editActions << action(compress, tr("Generate PDF variants"), {}, [this] { compression(true); })
        << action(compress, tr("Custom profile…"), {}, [this] { customCompression(); })
        << action(compress, tr("Compress to target size…"), {}, [this] { targetCompression(); })
        << action(compress, tr("Preview selected PDF…"), {}, [this] { previewPdf(false); })
        << action(compress, tr("Compare original and selected PDF…"), {}, [this] { previewPdf(true); });
    exportAction = action(exportMenu, tr("Save PDF…"), QKeySequence::Save, [this] { savePdf(currentVariant()); });
    bar->addSeparator();
    bar->addAction(exportAction);
    editActions << exportAction
        << action(exportMenu, tr("Save original PDF…"), {}, [this] { savePdf(0); })
        << action(exportMenu, tr("Save compressed PDF…"), {}, [this] { savePdf(currentVariant() > 0 ? currentVariant() : 3); })
        << action(exportMenu, tr("Save all variants…"), {}, [this] { saveAll(); })
        << action(exportMenu, tr("Open containing folder"), {}, [this] { openFolder(); })
        << action(exportMenu, tr("Copy PDF file to clipboard"), {}, [this] { useVariant(0); })
        << action(exportMenu, tr("Open in default PDF viewer"), {}, [this] { useVariant(1); })
        << action(exportMenu, tr("Compose email with attachment…"), {}, [this] { useVariant(2); });
    action(help, tr("About Dupleo"), {}, [this] {
        QMessageBox::about(this, tr("About Dupleo"),
            tr("<h2>Dupleo %1</h2><p>Scan. Flip. Combine. Compress.</p>"
               "<p>Manual duplex scanning and PDF compression for KDE Plasma and other Linux desktops. Documents are processed locally.</p>")
            .arg(QApplication::applicationVersion()));
    });
}

const Pages &Window::visiblePages() const
{
    static const Pages empty;
    if (!session)
        return empty;
    if (session->state == "review")
        return session->pages;
    if (session->state == "back" || session->state == "mismatch")
        return session->backs;
    return session->fronts;
}

void Window::refresh()
{
    const bool loaded = bool(session);
    const bool ready = loaded && session->state == "review";
    const bool back = loaded && (session->state == "back" || session->state == "mismatch");
    const bool front = loaded && session->state == "front";
    const bool flipping = loaded && session->state == "flip";
    const bool mismatch = loaded && session->state == "mismatch";
    workflow->setVisible(loaded);
    primary->setVisible(loaded && !busy && !ready);
    secondary->setVisible(!busy && ((front && !session->fronts.isEmpty()) || (back && !session->backs.isEmpty())));
    assign->setVisible(!busy && back);
    cancelButton->setVisible(busy);
    if (!busy)
        cancelButton->setEnabled(true);
    middle->setCurrentWidget(!loaded ? landing : flipping && !busy ? flip : review);
    progress->setVisible(busy);
    clock->setVisible(busy);
    const QString title = loaded ? session->title + ".pdf" : QString{};
    setWindowTitle(loaded ? tr("%1 — Dupleo").arg(title) : tr("Dupleo"));
    if (ready) {
        step->setText(tr("Review and compress"));
        details->setText(tr("%1 pages").arg(session->pages.size()));
    } else if (flipping) {
        step->setText(tr("Flip the stack"));
        details->setText(tr("%1 front sides scanned").arg(session->fronts.size()));
        primary->setText(tr("Ready to scan backs"));
    } else if (back) {
        step->setText(mismatch ? tr("Resolve page counts") : tr("Scan back sides"));
        details->setText(tr("%1 fronts · %2 backs").arg(session->fronts.size()).arg(session->backs.size()));
        primary->setText(session->backs.isEmpty() ? tr("Scan backs") : tr("Scan additional backs"));
        secondary->setText(tr("Rescan backs…"));
    } else if (front) {
        step->setText(session->duplex ? tr("Scan front sides") : tr("Scan single-sided document"));
        details->setText(tr("%1 pages scanned").arg(session->fronts.size()));
        primary->setText(session->fronts.isEmpty() ? tr("Start scanning") : tr("Scan remaining sheets"));
        secondary->setText(tr("Use scanned pages"));
    }
    if (loaded) {
        const auto &options = session->options;
        const QString scanMode = options.mode == "Color" ? tr("Colour") :
            options.mode == "Gray" ? tr("Grayscale") : options.mode == "Lineart" ? tr("Black and white") : options.mode;
        properties->setText(tr("%1\n%2 pages\nA4 · %3\n%4")
            .arg(title).arg(visiblePages().size())
            .arg(options.landscape ? tr("Landscape · 297 × 210 mm") : tr("Portrait · 210 × 297 mm"))
            .arg(session->fronts.isEmpty() && ready ? tr("Imported or edited pages") : tr("%1 DPI · %2").arg(options.dpi).arg(scanMode)));
    } else {
        properties->setText(tr("Scan or import a document to get started."));
    }
    for (auto *item : idleActions)
        item->setEnabled(!busy);
    for (auto *item : editActions)
        item->setEnabled(!busy && ready);
    undoAction->setEnabled(!busy && ready && !undoHistory.isEmpty());
    redoAction->setEnabled(!busy && ready && !redoHistory.isEmpty());
    rescanAction->setEnabled(!busy && ready);
    list->setDragDropMode(!busy && ready ? QAbstractItemView::InternalMove : QAbstractItemView::NoDragDrop);
    table->setEnabled(ready);
    diskSpace();
}

void Window::addItem(const Page &page, int index)
{
    auto *item = new QListWidgetItem(pageLabel(page, index));
    item->setData(Qt::UserRole, index);
    item->setSizeHint(QSize(140, 90));
    list->addItem(item);
    thumbnailTimer->start();
}

void Window::refreshList(int row)
{
    if (row < 0)
        row = list->currentRow();
    const QSignalBlocker block(list);
    list->clear();
    const auto &pages = visiblePages();
    for (int i = 0; i < pages.size(); ++i)
        addItem(pages[i], i);
    if (!pages.isEmpty())
        list->setCurrentRow(qBound(0, row, int(pages.size()) - 1));
    requestPreview();
}

void Window::thumbnails()
{
    if (!session || list->count() == 0)
        return;
    const int first = qMax(0, list->indexAt(QPoint(2, 2)).row());
    const int last = qMin(list->count() - 1, first + list->viewport()->height() / 90 + 3);
    const auto &pages = visiblePages();
    for (int i = first; i <= last && i < pages.size(); ++i) {
        const Page page = pages.at(i);
        const QString directory = session->sources();
        const bool landscape = session->options.landscape;
        const QString key = directory + "/" + page.file + QStringLiteral(":%1:%2").arg(page.rotation).arg(landscape);
        const auto *icon = thumbnailCache.object(key);
        if (icon)
            list->item(i)->setIcon(*icon);
        else if (!pendingThumbnails.contains(key) && pendingThumbnails.size() < 24) {
            pendingThumbnails.insert(key);
            auto *watcher = new QFutureWatcher<QImage>(this);
            connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher, key] {
                const auto image = watcher->result();
                watcher->deleteLater();
                pendingThumbnails.remove(key);
                thumbnailCache.insert(key, new QPixmap(QPixmap::fromImage(image)));
                thumbnailTimer->start();
            });
            watcher->setFuture(QtConcurrent::run(&previews, [directory, page, landscape] {
                return pageImage(directory, page, landscape, 170);
            }));
        }
    }
}

void Window::requestPreview()
{
    const int row = list->currentRow();
    if (!session || row < 0 || row >= visiblePages().size()) {
        previewKey.clear();
        previewImage = {};
        drawPreview();
        return;
    }
    const Page page = visiblePages().at(row);
    const QString directory = session->sources();
    const bool landscape = session->options.landscape;
    const QString key = directory + "/" + page.file + QStringLiteral(":%1:%2").arg(page.rotation).arg(landscape);
    if (key == previewKey || previewPending)
        return;
    previewPending = true;
    auto *watcher = new QFutureWatcher<QImage>(this);
    connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher, key] {
        const auto image = watcher->result();
        watcher->deleteLater();
        previewPending = false;
        previewKey = key;
        previewImage = QPixmap::fromImage(image);
        drawPreview();
        requestPreview();
    });
    watcher->setFuture(QtConcurrent::run(&previews, [directory, page, landscape] {
        return pageImage(directory, page, landscape, 2600);
    }));
}

void Window::drawPreview()
{
    if (previewImage.isNull()) {
        preview->setText(tr("No page selected"));
        preview->adjustSize();
        return;
    }
    const QSize viewport = scroll->viewport()->size() - QSize(14, 14);
    if (viewport.isEmpty())
        return;
    const QSize paper = session && !session->options.landscape ? QSize(210, 297) : QSize(297, 210);
    const qreal fit = fitWidth ? viewport.width() / qreal(paper.width()) :
        qMin(viewport.width() / qreal(paper.width()), viewport.height() / qreal(paper.height()));
    const qreal scale = qMin(15.0, fit * (zoom ? zoom : 1));
    const QSize dimensions = paper * scale;
    QPixmap sheet(dimensions);
    sheet.fill(Qt::white);
    QPainter painter(&sheet);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawPixmap(fitImage(previewImage.size(), dimensions), previewImage, previewImage.rect());
    painter.end();
    preview->setPixmap(sheet);
    preview->resize(dimensions);
}

bool Window::eventFilter(QObject *object, QEvent *event)
{
    if (object == scroll->viewport() && event->type() == QEvent::Resize)
        QTimer::singleShot(0, this, &Window::drawPreview);
    return QMainWindow::eventFilter(object, event);
}

void Window::fullScreen()
{
    const bool active = isFullScreen();
    menuBar()->setVisible(active);
    statusBar()->setVisible(active);
    for (auto *toolbar : findChildren<QToolBar *>())
        toolbar->setVisible(active);
    if (auto *split = qobject_cast<QSplitter *>(centralWidget())) {
        split->widget(0)->setVisible(active);
        split->widget(2)->setVisible(active);
    }
    if (active) showNormal(); else showFullScreen();
}

void Window::message(const QString &text, bool error)
{
    status->setText(text);
    status->setToolTip(text);
    if (error)
        QMessageBox::warning(this, tr("Dupleo"), text);
}

void Window::diskSpace()
{
    const QString path = session ? session->directory : QDir::homePath();
    const QStorageInfo disk(path);
    space->setText(tr("%1 free").arg(formatSize(qMax<qint64>(0, disk.bytesAvailable()))));
}

bool Window::saveSession()
{
    if (!session)
        return false;
    QString error;
    if (session->save(&error))
        return true;
    status->setText(tr("Session could not be saved: %1").arg(error));
    return false;
}

bool Window::canWork() const { return session && !busy; }

bool Window::begin(const QString &label)
{
    if (!canWork())
        return false;
    if (QStorageInfo(session->directory).bytesAvailable() < 64 * 1024 * 1024) {
        message(tr("Free at least 64 MB in the session workspace before continuing."), true);
        return false;
    }
    busy = true;
    cancel = std::make_shared<std::atomic_bool>(false);
    seconds = 0;
    scanned = 0;
    clock->setText(tr("0:00 elapsed"));
    progress->setRange(0, 0);
    elapsed->start(1000);
    message(label);
    refresh();
    return true;
}

void Window::end()
{
    elapsed->stop();
    busy = false;
    cancel.reset();
    refresh();
    if (closing)
        QTimer::singleShot(0, this, &QWidget::close);
}

void Window::closeEvent(QCloseEvent *event)
{
    if (busy) {
        closing = true;
        if (cancel)
            *cancel = true;
        message(tr("Stopping the current operation and saving the session…"));
        event->ignore();
        return;
    }
    saveSession();
    QSettings().setValue("window/geometry", saveGeometry());
    event->accept();
}
}
