#include "document/document.h"
#include "scanner/scanner.h"
#include "session/session.h"
#include <QTemporaryDir>
#include <QtTest>

using namespace dupleo;

class CoreTest : public QObject {
    Q_OBJECT
private slots:
    void duplex()
    {
        Pages fronts{{"1", "Front"}, {"3", "Front"}, {"5", "Front"}};
        Pages backs{{"6", "Back"}, {"4", "Back"}, {"2", "Back"}};
        bool matched = false;
        auto pages = reconstruct(fronts, backs, {false, true, 90, 270}, &matched);
        QVERIFY(matched);
        for (int i = 0; i < 6; ++i) {
            QCOMPARE(pages.at(i).file, QString::number(i + 1));
            QCOMPARE(pages.at(i).rotation, i % 2 ? 270 : 90);
        }
        QCOMPARE(reconstruct(fronts, backs, {true, false}).first().file, QString("5"));
        QCOMPARE(reconstruct(fronts, backs, {false, false}).at(1).file, QString("6"));
        QCOMPARE(reconstruct(fronts, backs, {true, true}).at(1).file, QString("2"));
        backs.removeLast();
        QVERIFY(reconstruct(fronts, backs, {}, &matched).isEmpty());
        QVERIFY(!matched);
        QCOMPARE(reconstruct({fronts.first()}, {{{}, "Back"}}, {}).size(), 2);
        Pages large(250, fronts.first());
        QCOMPARE(reconstruct(large, large, {}).size(), 500);
    }

    void recoverAndMock()
    {
        QTemporaryDir root;
        QVERIFY(root.isValid());
        qputenv("XDG_STATE_HOME", root.path().toUtf8());
        ScanOptions options;
        options.mock = true;
        options.dpi = 100;
        QString error;
        auto session = Session::create(options, true, &error);
        QVERIFY2(session, qPrintable(error));
        auto cancel = std::make_shared<std::atomic_bool>(false);
        MockScanner scanner;
        auto result = scanner.scan({options, session->sources(), "Front"}, cancel, [&](const Page &p) {
            session->fronts.append(p);
            *cancel = true;
        });
        QVERIFY(result.cancelled);
        QCOMPARE(result.count, 1);
        session->title = "Različni dokumenti";
        session->state = "back";
        QVERIFY(session->save(&error));
        const QString path = session->directory;
        session.reset();
        session = Session::open(path, &error);
        QVERIFY2(session, qPrintable(error));
        QCOMPARE(session->title, QString("Različni dokumenti"));
        QCOMPARE(session->state, QString("back"));
        QCOMPARE(session->fronts.size(), 1);
        QVERIFY(!pageImage(session->sources(), session->fronts.first(), true).isNull());
        QVERIFY(session->remove());
    }
};
QTEST_MAIN(CoreTest)
#include "core.moc"
