#include "backend/controller.h"
#include "backend/support.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QPdfDocument>
#include <QSettings>
#include <QTemporaryDir>
#include <QtTest>

using namespace dupleo;

class WorkflowTest : public QObject {
    Q_OBJECT
private slots:
    void demoDuplexScan()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        qputenv("XDG_STATE_HOME", directory.path().toUtf8());
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, directory.path());
        QCoreApplication::setOrganizationName("dupleo-test");

        Controller controller;
        controller.startup(true);
        QVERIFY(controller.hasSession());
        QCOMPARE(controller.state(), QStringLiteral("front"));

        controller.startScanning();
        QTRY_COMPARE_WITH_TIMEOUT(controller.state(), QStringLiteral("flip"), 20000);
        QCOMPARE(controller.pageCount(), 5);

        controller.startScanning();
        QTRY_COMPARE_WITH_TIMEOUT(controller.state(), QStringLiteral("review"), 20000);
        QCOMPARE(controller.pageCount(), 10);
        QVERIFY(controller.pages()->data(controller.pages()->index(0), PageModel::LabelRole).toString().contains("Front"));
        QVERIFY(controller.pages()->data(controller.pages()->index(1), PageModel::LabelRole).toString().contains("Back"));
        QVERIFY(controller.pages()->data(controller.pages()->index(0), PageModel::ThumbnailRole).toString().startsWith("image://dupleo/"));

        QTRY_VERIFY_WITH_TIMEOUT(
            controller.variants()->data(controller.variants()->index(0), VariantModel::BytesRole).toLongLong() > 0, 30000);

        controller.selectPage(0, false, false);
        controller.duplicateSelected();
        QCOMPARE(controller.pageCount(), 11);
        controller.selectPage(0, false, false);
        controller.deleteSelected();
        QCOMPARE(controller.pageCount(), 10);
        QVERIFY(controller.canUndo());
        controller.undo();
        QCOMPARE(controller.pageCount(), 11);
        controller.redo();
        QCOMPARE(controller.pageCount(), 10);

        controller.reverseOrder();
        QVERIFY(controller.pages()->data(controller.pages()->index(0), PageModel::LabelRole).toString().contains("Back"));
        controller.undo();
        QVERIFY(controller.pages()->data(controller.pages()->index(0), PageModel::LabelRole).toString().contains("Front"));

        controller.selectPage(1, false, false);
        controller.moveSelected(-1);
        QVERIFY(controller.pages()->data(controller.pages()->index(0), PageModel::LabelRole).toString().contains("Back"));
        controller.undo();

        controller.generateVariants();
        QTRY_VERIFY_WITH_TIMEOUT(
            controller.variants()->data(controller.variants()->index(5), VariantModel::BytesRole).toLongLong() > 0, 30000);

        const QString output = QDir(directory.path()).filePath(QString::fromUtf8("Pošta – Größe.pdf"));
        controller.savePdfTo(3, output);
        QTRY_VERIFY_WITH_TIMEOUT(QFileInfo(output).size() > 0, 20000);
        QPdfDocument exported;
        QCOMPARE(exported.load(output), QPdfDocument::Error::None);
        QCOMPARE(exported.pageCount(), 10);

        const auto paths = Session::available();
        QCOMPARE(paths.size(), 1);
        QFile metadata(QDir(paths.first()).filePath("session.json"));
        QVERIFY(metadata.open(QIODevice::ReadOnly));
        QVERIFY(QJsonDocument::fromJson(metadata.readAll()).object()["completed"].toBool());
    }

    void targetSizeSearch()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        qputenv("XDG_STATE_HOME", directory.path().toUtf8());
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, directory.path());
        QCoreApplication::setOrganizationName("dupleo-test");

        Controller controller;
        controller.startup(true);
        controller.startScanning();
        QTRY_COMPARE_WITH_TIMEOUT(controller.state(), QStringLiteral("flip"), 20000);
        controller.startScanning();
        QTRY_COMPARE_WITH_TIMEOUT(controller.state(), QStringLiteral("review"), 20000);
        QTRY_VERIFY_WITH_TIMEOUT(!controller.busy(), 30000);

        controller.applyTarget(0.8, 72, 30, true, false);
        QTRY_VERIFY_WITH_TIMEOUT(!controller.busy() && controller.variantIndex() == targetIndex, 60000);
        const qint64 bytes = controller.variants()->data(controller.variants()->index(targetIndex), VariantModel::BytesRole).toLongLong();
        QVERIFY2(bytes > 0, "the target variant must produce a readable PDF");
        QVERIFY2(bytes < 800000, "the target variant must respect the requested limit");
    }

    void importedPdfRoundTrip()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        qputenv("XDG_STATE_HOME", directory.path().toUtf8());
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, directory.path());
        QCoreApplication::setOrganizationName("dupleo-test");

        Controller controller;
        controller.importFiles({QStringLiteral(DUPLEO_SAMPLE_IMAGE)});
        QTRY_COMPARE_WITH_TIMEOUT(controller.pageCount(), 1, 20000);
        QTRY_VERIFY_WITH_TIMEOUT(!controller.busy(), 30000);
        QCOMPARE(controller.state(), QStringLiteral("review"));
        controller.renameDocument(QStringLiteral("Imported test"));
        QCOMPARE(controller.documentTitle(), QStringLiteral("Imported test"));
    }
};

QTEST_MAIN(WorkflowTest)
#include "workflow.moc"
