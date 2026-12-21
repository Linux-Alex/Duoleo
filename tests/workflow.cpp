#include "ui/window.h"

#include <QAction>
#include <QDir>
#include <QFileDialog>
#include <QJsonDocument>
#include <QTimer>
#include <QListWidget>
#include <QPdfDocument>
#include <QPushButton>
#include <QSettings>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QtTest>

using namespace dupleo;

class WorkflowTest : public QObject {
    Q_OBJECT
private slots:
    void demo()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        qputenv("XDG_STATE_HOME", directory.path().toUtf8());
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, directory.path());
        QCoreApplication::setOrganizationName("dupleo-test");
        Window window(true);
        window.show();
        auto *pages = window.findChild<QListWidget *>();
        auto *table = window.findChild<QTableWidget *>();
        QVERIFY(pages);
        QVERIFY(table);
        const auto button = [&](const QString &text) -> QPushButton * {
            for (auto *candidate : window.findChildren<QPushButton *>())
                if (candidate->isVisible() && candidate->text() == text)
                    return candidate;
            return nullptr;
        };
        const auto action = [&](const QString &text) -> QAction * {
            for (auto *candidate : window.findChildren<QAction *>())
                if (candidate->text() == text)
                    return candidate;
            return nullptr;
        };

        QTRY_VERIFY_WITH_TIMEOUT(button("Start scanning"), 2000);
        button("Start scanning")->click();
        QTRY_VERIFY_WITH_TIMEOUT(button("Ready to scan backs"), 18000);
        QCOMPARE(pages->count(), 5);
        button("Ready to scan backs")->click();
        QTRY_COMPARE_WITH_TIMEOUT(pages->count(), 10, 18000);
        QVERIFY(pages->item(0)->text().contains("Front"));
        QVERIFY(pages->item(1)->text().contains("Back"));
        QTRY_VERIFY_WITH_TIMEOUT(table->item(0, 2)->text() != "—", 20000);

        QVERIFY(action("Duplicate selected"));
        QVERIFY(action("Delete selected"));
        pages->setCurrentRow(0);
        action("Duplicate selected")->trigger();
        QCOMPARE(pages->count(), 11);
        pages->setCurrentRow(0);
        action("Delete selected")->trigger();
        QCOMPARE(pages->count(), 10);
        action("Undo")->trigger();
        QCOMPARE(pages->count(), 11);
        action("Redo")->trigger();
        QCOMPARE(pages->count(), 10);
        action("Reverse document order")->trigger();
        QVERIFY(pages->item(0)->text().contains("Back"));
        action("Undo")->trigger();
        QVERIFY(pages->item(0)->text().contains("Front"));
        QVERIFY(pages->model()->moveRow({}, 1, {}, 0));
        QTRY_VERIFY(pages->item(0)->text().contains("Back"));
        QTRY_VERIFY(action("Undo")->isEnabled());
        QTest::qWait(50);
        action("Undo")->trigger();
        QVERIFY(pages->item(0)->text().contains("Front"));
        QVERIFY(button("Generate PDF variants"));
        button("Generate PDF variants")->click();
        QTRY_VERIFY_WITH_TIMEOUT(table->item(5, 2)->text() != "—", 35000);
        const QString output = QDir(directory.path()).filePath(QString::fromUtf8("Pošta – Größe.pdf"));
        QTimer chooser;
        chooser.setInterval(30);
        QObject::connect(&chooser, &QTimer::timeout, &window, [&] {
            auto *dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            chooser.stop();
            dialog->setDirectory(directory.path());
            dialog->selectFile(QFileInfo(output).fileName());
            QMetaObject::invokeMethod(dialog, "accept");
        });
        chooser.start();
        QVERIFY(button("Save PDF…"));
        button("Save PDF…")->click();
        QVERIFY2(QFileInfo(output).size() > 0, qPrintable(output));
        QPdfDocument exported;
        QCOMPARE(exported.load(output), QPdfDocument::Error::None);
        QCOMPARE(exported.pageCount(), 10);
        const auto paths = Session::available();
        QCOMPARE(paths.size(), 1);
        QVERIFY(window.close());
        QFile metadata(QDir(paths.first()).filePath("session.json"));
        QVERIFY(metadata.open(QIODevice::ReadOnly));
        QVERIFY(QJsonDocument::fromJson(metadata.readAll()).object()["completed"].toBool());
    }
};

QTEST_MAIN(WorkflowTest)
#include "workflow.moc"
