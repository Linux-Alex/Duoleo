#pragma once

#include "backend/documentmodel.h"
#include "backend/scannersetup.h"
#include "pdf/pdf.h"
#include "session/session.h"

#include <QFutureWatcher>
#include <QObject>
#include <QTimer>
#include <QHash>
#include <QtConcurrentRun>
#include <functional>

class QPdfDocument;
class QTranslator;

namespace dupleo {

class Controller : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool hasSession READ hasSession NOTIFY changed)
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(QString windowTitle READ windowTitle NOTIFY changed)
    Q_PROPERTY(QString documentTitle READ documentTitle NOTIFY changed)
    Q_PROPERTY(QString stepTitle READ stepTitle NOTIFY changed)
    Q_PROPERTY(QString stepDescription READ stepDescription NOTIFY changed)
    Q_PROPERTY(QString primaryText READ primaryText NOTIFY changed)
    Q_PROPERTY(bool primaryVisible READ primaryVisible NOTIFY changed)
    Q_PROPERTY(QString secondaryText READ secondaryText NOTIFY changed)
    Q_PROPERTY(bool secondaryVisible READ secondaryVisible NOTIFY changed)
    Q_PROPERTY(bool assignVisible READ assignVisible NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(int progressValue READ progressValue NOTIFY progressChanged)
    Q_PROPERTY(int progressMax READ progressMax NOTIFY progressChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusChanged)
    Q_PROPERTY(bool statusIsError READ statusIsError NOTIFY statusChanged)
    Q_PROPERTY(QString elapsedText READ elapsedText NOTIFY changed)
    Q_PROPERTY(QString freeSpaceText READ freeSpaceText NOTIFY changed)
    Q_PROPERTY(QString documentSummary READ documentSummary NOTIFY changed)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY changed)
    Q_PROPERTY(bool reviewMode READ reviewMode NOTIFY changed)
    Q_PROPERTY(int pageCount READ pageCount NOTIFY changed)
    Q_PROPERTY(QString previewUrl READ previewUrl NOTIFY changed)
    Q_PROPERTY(int currentPage READ currentPage WRITE setCurrentPage NOTIFY currentPageChanged)
    Q_PROPERTY(int variantIndex READ variantIndex WRITE setVariantIndex NOTIFY variantChanged)
    Q_PROPERTY(QString variantDetails READ variantDetails NOTIFY variantChanged)
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY languageChanged)
    Q_PROPERTY(bool landscape READ landscape NOTIFY changed)
    Q_PROPERTY(bool scannerConfigured READ scannerConfigured NOTIFY changed)
    Q_PROPERTY(QString scannerSummary READ scannerSummary NOTIFY changed)
    Q_PROPERTY(QString applicationVersion READ applicationVersion CONSTANT)
    Q_PROPERTY(QString previewImageUrl READ previewImageUrl NOTIFY previewChanged)
    Q_PROPERTY(QString previewOriginalImageUrl READ previewOriginalImageUrl NOTIFY previewChanged)
    Q_PROPERTY(bool previewComparing READ previewComparing NOTIFY previewChanged)
    Q_PROPERTY(int previewPageCount READ previewPageCount NOTIFY previewChanged)
    Q_PROPERTY(int previewPage READ previewPage NOTIFY previewChanged)
    Q_PROPERTY(QString previewName READ previewName NOTIFY previewChanged)
    Q_PROPERTY(QString previewOriginalLabel READ previewOriginalLabel NOTIFY previewChanged)
    Q_PROPERTY(bool askPending READ askPending NOTIFY askChanged)
    Q_PROPERTY(QString askTitle READ askTitle NOTIFY askChanged)
    Q_PROPERTY(QString askText READ askText NOTIFY askChanged)
    Q_PROPERTY(QString askAcceptText READ askAcceptText NOTIFY askChanged)
    Q_PROPERTY(dupleo::PageModel *pages READ pages CONSTANT)
    Q_PROPERTY(dupleo::VariantModel *variants READ variants CONSTANT)
    Q_PROPERTY(dupleo::ScannerSetup *scanner READ scanner CONSTANT)

public:
    explicit Controller(QObject *parent = nullptr);
    ~Controller() override;

    PageModel *pages() { return &m_pages; }
    VariantModel *variants() { return &m_variants; }
    ScannerSetup *scanner() { return &m_scanner; }

    bool hasSession() const { return bool(m_session); }
    QString state() const { return m_session ? m_session->state : QStringLiteral("none"); }
    QString windowTitle() const;
    QString documentTitle() const { return m_session ? m_session->title : QString{}; }
    QString stepTitle() const { return m_stepTitle; }
    QString stepDescription() const { return m_stepDescription; }
    QString primaryText() const { return m_primaryText; }
    bool primaryVisible() const { return m_primaryVisible; }
    QString secondaryText() const { return m_secondaryText; }
    bool secondaryVisible() const { return m_secondaryVisible; }
    bool assignVisible() const { return m_assignVisible; }
    bool busy() const { return m_busy; }
    int progressValue() const { return m_progressValue; }
    int progressMax() const { return m_progressMax; }
    QString statusMessage() const { return m_statusMessage; }
    bool statusIsError() const { return m_statusIsError; }
    QString elapsedText() const;
    QString freeSpaceText() const { return m_freeSpaceText; }
    QString documentSummary() const { return m_documentSummary; }
    bool canUndo() const { return !m_busy && reviewMode() && !m_undo.isEmpty(); }
    bool canRedo() const { return !m_busy && reviewMode() && !m_redo.isEmpty(); }
    bool reviewMode() const { return m_session && m_session->state == "review"; }
    int pageCount() const { return m_pages.count(); }
    QString previewUrl() const { return m_previewUrl; }
    int currentPage() const { return m_currentPage; }
    void setCurrentPage(int row);
    int variantIndex() const { return m_variantIndex; }
    void setVariantIndex(int row);
    QString variantDetails() const { return m_variantDetails; }
    QString language() const { return m_language; }
    void setLanguage(const QString &code);
    bool landscape() const { return m_session ? m_session->options.landscape : true; }
    bool scannerConfigured() const;
    QString scannerSummary() const;
    QString applicationVersion() const;
    QString previewImageUrl() const;
    QString previewOriginalImageUrl() const;
    bool previewComparing() const { return m_previewComparing; }
    int previewPageCount() const { return m_previewPageCount; }
    int previewPage() const { return m_previewPage; }
    QString previewName() const { return m_previewName; }
    QString previewOriginalLabel() const { return m_previewOriginalLabel; }
    bool askPending() const { return bool(m_pending); }
    QString askTitle() const { return m_askTitle; }
    QString askText() const { return m_askText; }
    QString askAcceptText() const { return m_askAcceptText; }

    Q_INVOKABLE void answerConfirmation(bool accepted);
    Q_INVOKABLE void requestClose();
    Q_INVOKABLE void startup(bool demo);

    Q_INVOKABLE void newDuplexScan();
    Q_INVOKABLE void newSimplexScan();
    Q_INVOKABLE void newDemoScan();
    Q_INVOKABLE void startCalibration();
    Q_INVOKABLE void openScannerSetup();
    Q_INVOKABLE void scannerSetupClosed();
    Q_INVOKABLE void scannerApplied();
    Q_INVOKABLE void startScanning();
    Q_INVOKABLE void secondaryAction();
    Q_INVOKABLE void cancelOperation();

    Q_INVOKABLE void importFiles(const QStringList &paths);

    Q_INVOKABLE void selectPage(int row, bool toggle, bool range);
    Q_INVOKABLE void rotateSelected(int angle);
    Q_INVOKABLE void rotateAll(int angle);
    Q_INVOKABLE void moveSelected(int delta);
    Q_INVOKABLE void deleteSelected();
    Q_INVOKABLE void duplicateSelected();
    Q_INVOKABLE void insertBlankPage();
    Q_INVOKABLE void reverseOrder();
    Q_INVOKABLE void detectBlankPages();
    Q_INVOKABLE void confirmBlankSelected();
    Q_INVOKABLE void removeConfirmedBlank();
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE void renameDocument(const QString &title);

    Q_INVOKABLE void generateVariants();
    Q_INVOKABLE void selectVariant(int index);
    Q_INVOKABLE QVariantMap customProfile() const;
    Q_INVOKABLE QVariantMap customProfileNamed(const QString &name) const;
    Q_INVOKABLE QStringList savedCustomProfiles() const;
    Q_INVOKABLE void applyCustomProfile(const QString &name, int dpi, int quality, int colour, int codec);
    Q_INVOKABLE QVariantMap targetProfile() const;
    Q_INVOKABLE void applyTarget(double megabytes, int minimumDpi, int minimumQuality, bool gray, bool mono);

    Q_INVOKABLE QString suggestedSavePath(int index) const;
    Q_INVOKABLE QString suggestedAttachmentPath() const;
    Q_INVOKABLE void savePdfTo(int index, const QString &path, bool force = false);
    Q_INVOKABLE void saveAllTo(const QString &folder, bool force = false);
    Q_INVOKABLE void composeEmailTo(const QString &path, bool force = false);
    Q_INVOKABLE void copySelectedToClipboard();
    Q_INVOKABLE void openSelectedInViewer();
    Q_INVOKABLE void openFolder();
    Q_INVOKABLE void requestPdfPreview(int index, bool compare);
    Q_INVOKABLE void closePreview();
    Q_INVOKABLE void setPreviewPage(int page);
    Q_INVOKABLE void stepPreviewPage(int delta);
    Q_INVOKABLE void stepPreviewZoom(int direction);

    Q_INVOKABLE QVariantMap assignmentData() const;
    Q_INVOKABLE QString pageThumbnail(const QVariantMap &page, int edge) const;
    Q_INVOKABLE void combineAssignment(const QVariantList &fronts, const QVariantList &backs);
    Q_INVOKABLE QVariantList orderPreview(int orderIndex, int frontRotation, int backRotation) const;
    Q_INVOKABLE QVariantMap orderSettings() const;
    Q_INVOKABLE void applyOrder(int orderIndex, int frontRotation, int backRotation, bool saveProfile);

    Q_INVOKABLE void requestSave(int index);
    Q_INVOKABLE void requestSaveAll();
    Q_INVOKABLE void requestAttachment();
    Q_INVOKABLE void requestImport();
    Q_INVOKABLE void requestRescan();
    Q_INVOKABLE void requestRename();
    Q_INVOKABLE void openAssignment();
    Q_INVOKABLE void openOrderEditor();
    Q_INVOKABLE void openCustomProfile();
    Q_INVOKABLE void openTargetProfile();
    Q_INVOKABLE void requestSettings();
    Q_INVOKABLE void requestAbout();
    Q_INVOKABLE void requestSessions();

    Q_INVOKABLE QVariantList savedSessions(bool hideCompleted = false) const;
    Q_INVOKABLE void restoreSession(const QString &path);
    Q_INVOKABLE void deleteSession(const QString &path);

    Q_INVOKABLE QVariant setting(const QString &key, const QVariant &fallback) const;
    Q_INVOKABLE void setSetting(const QString &key, const QVariant &value);
    Q_INVOKABLE void reloadTranslations();

signals:
    void changed();
    void statusChanged();
    void progressChanged();
    void currentPageChanged();
    void variantChanged();
    void askChanged();
    void languageChanged();

    void recoveryOffered();
    void scannerSetupRequested();
    void orderEditorRequested(bool calibrating);
    void assignPagesRequested();
    void targetEditorRequested();
    void customProfileRequested();
    void saveDialogRequested(int index, const QString &proposal);
    void folderDialogRequested(const QString &proposal);
    void importDialogRequested();
    void renameRequested(const QString &current);
    void settingsRequested();
    void aboutRequested();
    void pdfPreviewRequested();
    void previewChanged();
    void closeRequested();

private:
    std::unique_ptr<Session> m_session;
    QList<Pages> m_undo, m_redo;
    QList<Variant> m_variantList;
    PageModel m_pages;
    VariantModel m_variants;
    ScannerSetup m_scanner;
    Profile m_custom;
    Target m_target;
    Cancel m_cancel;
    QString m_lastExport;
    QString m_statusMessage;
    QString m_stepTitle, m_stepDescription, m_primaryText, m_secondaryText;
    QString m_freeSpaceText, m_documentSummary, m_previewUrl, m_variantDetails, m_previewKey;
    QString m_previewOriginalUrl, m_previewName, m_previewOriginalLabel;
    QString m_previewVariantKey, m_previewOriginalKey;
    QHash<QString, QString> m_previewCache;
    std::unique_ptr<QPdfDocument> m_previewVariant, m_previewOriginal;
    int m_previewPageCount = 0;
    int m_previewPage = 0;
    int m_previewWidth = 1400;
    bool m_previewComparing = false;
    QString m_askTitle, m_askText, m_askAcceptText;
    QString m_language;
    QTimer m_elapsed;
    QTranslator *m_translator = nullptr;
    std::function<void()> m_pending;
    std::function<void()> m_afterSetup;
    bool m_busy = false;
    bool m_closing = false;
    bool m_calibrating = false;
    bool m_primaryVisible = false;
    bool m_secondaryVisible = false;
    bool m_assignVisible = false;
    bool m_statusIsError = false;
    int m_progressValue = 0;
    int m_progressMax = 0;
    int m_currentPage = -1;
    int m_variantIndex = 3;
    int m_seconds = 0;
    int m_scanned = 0;
    int m_mockSheets = 5;

    const Pages &visiblePages() const;
    void refresh();
    void syncModel(int row = -1);
    void updatePreview();
    void renderPreview();
    void refreshVariantDetails();
    void message(const QString &text, bool error = false);
    void ask(const QString &title, const QString &text, const QString &accept, std::function<void()> action);
    bool saveSession();
    bool canWork() const;
    bool begin(const QString &label);
    void end();
    void diskSpace();
    void setProgress(int value, int maximum);
    void newScan(bool duplex, bool mock, bool calibrationRun);
    void scan(const QString &side, bool append = false, QList<int> replace = {});
    void finishPass(const QString &side, const ScanResult &result, const QList<int> &replace);
    void reconstructDocument();
    void readyDocument();
    void edit(const Pages &pages, int row = -1);
    void history(bool redo);
    void resetVariants(bool prune = false);
    void updateVariants();
    void ensureVariant(int index, std::function<void(const Variant &)> continuation);
    void compression(bool all, bool optimize = false);
    void composeAttachment(const QString &path, const QString &handler);
    QList<int> selectedRows() const;
    void applyLanguage();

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
}
