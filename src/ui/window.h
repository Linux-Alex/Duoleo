#pragma once
#include "pdf/pdf.h"
#include "session/session.h"

#include <QCache>
#include <QFutureWatcher>
#include <QMainWindow>
#include <QSet>
#include <QThreadPool>
#include <QtConcurrentRun>

class QAction;
class QCloseEvent;
class QLabel;
class QListWidget;
class QProgressBar;
class QPushButton;
class QScrollArea;
class QStackedWidget;
class QTableWidget;
class QTimer;

namespace dupleo {

class Window : public QMainWindow {
    Q_OBJECT
public:
    explicit Window(bool demo);
    ~Window() override;

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    std::unique_ptr<Session> session;
    QList<Pages> undoHistory, redoHistory;
    QList<Variant> variants;
    Profile custom;
    Target target;
    Cancel cancel;
    QThreadPool previews;
    QCache<QString, QPixmap> thumbnailCache{180};
    QSet<QString> pendingThumbnails;
    QPixmap previewImage;
    QString previewKey;
    QString lastExport;
    QListWidget *list;
    QStackedWidget *middle;
    QWidget *landing, *flip, *review, *workflow;
    QLabel *step, *details, *preview, *properties, *email, *status, *space, *clock;
    QPushButton *primary, *secondary, *assign, *cancelButton;
    QScrollArea *scroll;
    QProgressBar *progress;
    QTableWidget *table;
    QTimer *elapsed, *thumbnailTimer;
    QList<QAction *> editActions, idleActions;
    QAction *undoAction, *redoAction, *rescanAction, *exportAction;
    bool busy = false;
    bool closing = false;
    bool calibrating = false;
    bool fitWidth = false;
    bool previewPending = false;
    bool reorderPending = false;
    double zoom = 0;
    int seconds = 0;
    int scanned = 0;
    int mockSheets = 5;

    void createUi();
    void menus();
    void refresh();
    void refreshList(int row = -1);
    void addItem(const Page &page, int index);
    void thumbnails();
    void requestPreview();
    void drawPreview();
    bool eventFilter(QObject *object, QEvent *event) override;
    const Pages &visiblePages() const;
    QList<int> selected() const;
    void message(const QString &text, bool error = false);
    bool saveSession();
    bool canWork() const;
    bool begin(const QString &label);
    void end();
    void diskSpace();
    void newScan(bool duplex, bool mock = false, bool calibration = false);
    void recovery(bool startup = false);
    void applicationSettings();
    void scannerSettings();
    void calibration();
    void configureOrder(bool saveProfile);
    void workflowAction();
    void scan(const QString &side, bool append = false, QList<int> replace = {});
    void finishPass(const QString &side, const ScanResult &result, const QList<int> &replace);
    void reconstructDocument();
    void manualAssignment();
    void readyDocument();
    void importDocuments();
    void edit(const Pages &pages, int row = -1);
    void history(bool redo);
    void rotate(int angle, bool all);
    void deleteSelected();
    void duplicate();
    void blank();
    void detectBlank();
    void confirmBlank();
    void removeBlank();
    void rescan();
    void setTitle();
    void compression(bool all, bool optimize = false);
    void ensureVariant(int index, std::function<void(const Variant &)> continuation);
    void customCompression();
    void targetCompression();
    void resetVariants(bool prune = false);
    void updateVariants();
    void variantDetails();
    void previewPdf(bool compare);
    int currentVariant() const;
    void savePdf(int which);
    void saveAll();
    void openFolder();
    void useVariant(int action);
    void composeAttachment(const QString &path);
    void fullScreen();

    template<typename Worker, typename Done>
    void run(Worker worker, Done done)
    {
        using Result = std::invoke_result_t<Worker>;
        auto *watcher = new QFutureWatcher<Result>(this);
        connect(watcher, &QFutureWatcher<Result>::finished, this, [this, watcher, done] {
            auto result = watcher->result();
            watcher->deleteLater();
            done(std::move(result));
        });
        watcher->setFuture(QtConcurrent::run(std::move(worker)));
    }
};

ScanOptions loadScanOptions();
void storeScanOptions(const ScanOptions &options);
bool chooseScanner(QWidget *parent, ScanOptions &options);
}
