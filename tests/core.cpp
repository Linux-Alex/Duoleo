#include "document/document.h"
#include "scanner/scanner.h"
#include "pdf/pdf.h"
#include "export/export.h"
#include <QPdfDocument>
#include <QDir>
#include <QFileInfo>
#include <QPainter>
#include "session/session.h"
#include <QTemporaryDir>
#include <QStandardPaths>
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

        Page unsaved{uniqueName(".png"), "Back"};
        QVERIFY(QFile::copy(QDir(session->sources()).filePath(session->fronts.first().file),
                            QDir(session->sources()).filePath(unsaved.file)));
        session->acquisition = uniqueName({});
        QVERIFY(session->save(&error));
        QVERIFY(Session::recordPage(session->directory, session->acquisition, 0, unsaved));
        session.reset();
        session = Session::open(path, &error);
        QVERIFY2(session, qPrintable(error));
        QCOMPARE(session->backs, Pages{unsaved});
        QVERIFY(session->acquisition.isEmpty());
        QVERIFY(session->remove());
    }
    void saneVirtualAdf()
    {
        if (QStandardPaths::findExecutable("scanimage").isEmpty())
            QSKIP("scanimage is unavailable");
        QTemporaryDir root;
        auto flag = std::make_shared<std::atomic_bool>(false);
        const auto caps = SaneScanner::capabilities("test", "Automatic Document Feeder", "Color", flag);
        if (!caps.error.isEmpty())
            QSKIP(qPrintable(caps.error));
        QVERIFY(caps.modes.contains("Color"));
        QVERIFY(caps.resolutions.contains(75));
        ScanOptions options;
        options.device = "test";
        options.source = "Automatic Document Feeder";
        options.dpi = 25;
        SaneScanner backend;
        Pages pages;
        const auto result = backend.scan({options, root.path(), "Front"}, flag,
            [&](const Page &p) { pages.append(p); });
        QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
        QCOMPARE(result.count, 10);
        QCOMPARE(pages.size(), 10);
        QVERIFY(!pageImage(root.path(), pages.last(), true).isNull());
        auto partial = backend.scan({options, root.path(), "Front"}, flag, [&](const Page &) { *flag = true; });
        QVERIFY(partial.cancelled);
        QVERIFY(partial.count >= 1);
    }

    void scannerDiscovery()
    {
        const QString ip = qEnvironmentVariable("DUPLEO_PROBE_IP");
        if (ip.isEmpty())
            QSKIP("Set DUPLEO_PROBE_IP to run read-only network scanner discovery");
        auto flag = std::make_shared<std::atomic_bool>(false);
        QString error;
        const auto devices = SaneScanner::discover(ip, flag, &error);
        QVERIFY2(!devices.isEmpty(), qPrintable(error));
        for (const auto &device : devices) {
            qInfo() << device.label;
            const auto caps = SaneScanner::capabilities(device.id, "ADF", "Color", flag);
            QVERIFY2(caps.error.isEmpty(), qPrintable(caps.error));
            QVERIFY(caps.sources.contains("ADF"));
            QVERIFY(caps.resolutions.contains(300));
            QVERIFY(caps.maximumMm.width() >= 210 && caps.maximumMm.height() >= 297);
        }
    }

    void pdfAndImport()
    {
        QTemporaryDir root;
        QVERIFY(root.isValid());
        const QString sources = QDir(root.path()).filePath("sources");
        QVERIFY(privateDirectory(sources));
        const QString unicode = QDir(root.path()).filePath(QString::fromUtf8("Življenjepis  črna stran.png"));
        QImage picture(1900, 1343, QImage::Format_RGB32);
        quint32 seed = 25;
        for (int y = 0; y < picture.height(); ++y)
            for (int x = 0; x < picture.width(); ++x) {
                seed = seed * 1664525u + 1013904223u;
                const int tint = 211 + ((seed >> 24) % 40);
                picture.setPixel(x, y, qRgb(tint, tint - 8, tint - 12));
            }
        QPainter painter(&picture);
        painter.fillRect(QRect(200, 200, 130, 120), Qt::black);
        painter.end();
        QVERIFY(picture.save(unicode));
        const auto flag = std::make_shared<std::atomic_bool>(false);
        Pages pages;
        QVERIFY(importFiles({unicode}, sources, flag, [&](const Page &p) { pages.append(p); }).isEmpty());
        QCOMPARE(pages.size(), 1);
        pages << Page{{}, "Back"} << pages.first();
        const PdfJob job{sources, QDir(root.path()).filePath("PDF größe"), pages, true};
        Variant original;
        for (const auto &profile : profiles()) {
            const Variant variant = generatePdf(job, profile, flag);
            QVERIFY2(variant.error.isEmpty(), qPrintable(variant.error));
            QVERIFY(variant.bytes > 0);
            QCOMPARE(variant.bytes, QFileInfo(variant.path).size());
            QPdfDocument pdf;
            QCOMPARE(pdf.load(variant.path), QPdfDocument::Error::None);
            QCOMPARE(pdf.pageCount(), 3);
            QVERIFY(qAbs(pdf.pagePointSize(0).width() - 841.89) < .02);
            QVERIFY(qAbs(pdf.pagePointSize(0).height() - 595.28) < .02);
            const auto rendered = pdf.render(0, {380, 269});
            QVERIFY(!rendered.isNull());
            QVERIFY(qGray(rendered.pixel(50, 50)) < 45);
            if (!profile.dpi)
                original = variant;
            else {
                QVERIFY(variant.bytes < original.bytes);
                QVERIFY(variant.effectiveDpi <= profile.dpi);
            }
        }
        Variant fax = generatePdf(job, {"Fax", 120, 100, Colour::Mono, Codec::Group4}, flag);
        QVERIFY2(fax.error.isEmpty(), qPrintable(fax.error));
        QPdfDocument pdf;
        QCOMPARE(pdf.load(fax.path), QPdfDocument::Error::None);
        auto rendered = pdf.render(0, {380, 269});
        QVERIFY(!rendered.isNull());
        QVERIFY(qGray(rendered.pixel(50, 50)) < 45);
        QVERIFY(qGray(rendered.pixel(90, 90)) > 200);
        Variant mono = generatePdf(job, {"Mono", 120, 100, Colour::Mono, Codec::Lossless}, flag);
        QVERIFY2(mono.error.isEmpty(), qPrintable(mono.error));
        QCOMPARE(pdf.load(mono.path), QPdfDocument::Error::None);
        auto monoRendered = pdf.render(0, {380, 269});
        QVERIFY(qGray(monoRendered.pixel(50, 50)) < 45);
        QVERIFY(qGray(monoRendered.pixel(90, 90)) > 200);
        const auto fitted = optimizePdf(job, {180000, 120, 45, true, false}, flag);
        QVERIFY2(fitted.error.isEmpty(), qPrintable(fitted.error));
        QVERIFY(fitted.achieved);
        QVERIFY(fitted.bytes < 180000);
        QCOMPARE(fitted.bytes, QFileInfo(fitted.path).size());
        QCOMPARE(optimizePdf(job, {180000, 120, 45, true, false}, flag).path, fitted.path);
        const auto impossible = optimizePdf(job, {100, 140, 80, false, false}, flag);
        QVERIFY(!impossible.achieved);
        QVERIFY(impossible.bytes >= 100);
        Pages importedPdf;
        QVERIFY(importFiles({original.path}, sources, flag, [&](const Page &p) { importedPdf.append(p); }).isEmpty());
        QCOMPARE(importedPdf.size(), 3);
        QVERIFY(!pageImage(sources, importedPdf.first(), true).isNull());
        QImage blank(200, 200, QImage::Format_RGB32);
        blank.fill(QColor(241, 238, 204));
        QVERIFY(looksBlank(blank, 27, .13));
        QVERIFY(!looksBlank(picture, 27, .13));
        *flag = true;
        QVERIFY(generatePdf(job, {"Cancelled", 144, 82, Colour::Gray, Codec::Jpeg}, flag).path.isEmpty());
    }


    void emailAttachment()
    {
        QCOMPARE(estimatedMimeSize(0), 0);
        QCOMPARE(estimatedMimeSize(57), 78);
        QCOMPARE(estimatedMimeSize(1000), 1372);
        const QString path = QString::fromUtf8("/tmp/Pošta, paper's.pdf");
        const auto generic = mailCommand("org.kde.kmail2.desktop", path, "/snap/bin/thunderbird");
        QCOMPARE(generic.program, QString("xdg-email"));
        QCOMPARE(generic.arguments, (QStringList{"--attach", path}));
        QVERIFY(!generic.detached);
        const auto thunderbird = mailCommand("thunderbird_thunderbird.desktop", path, "/snap/bin/thunderbird");
        QCOMPARE(thunderbird.program, QString("/snap/bin/thunderbird"));
        QCOMPARE(thunderbird.arguments, (QStringList{"-compose", "attachment='file:///tmp/Po%C5%A1ta%2C%20paper%27s.pdf'"}));
        QVERIFY(thunderbird.detached);
    }
    void largePortraitPdf()
    {
        QTemporaryDir root;
        QVERIFY(root.isValid());
        Pages pages(500, Page{{}, "Back", 90, 300});
        const PdfJob job{root.path(), QDir(root.path()).filePath("variants"), pages, false};
        auto flag = std::make_shared<std::atomic_bool>(false);
        const auto result = generatePdf(job, profiles().first(), flag);
        QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
        QPdfDocument pdf;
        QCOMPARE(pdf.load(result.path), QPdfDocument::Error::None);
        QCOMPARE(pdf.pageCount(), 500);
        QVERIFY(qAbs(pdf.pagePointSize(499).width() - 595.28) < .02);
        QVERIFY(qAbs(pdf.pagePointSize(499).height() - 841.89) < .02);
    }

};
QTEST_MAIN(CoreTest)
#include "core.moc"
