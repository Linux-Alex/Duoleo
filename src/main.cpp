#include "backend/controller.h"
#include "backend/documentmodel.h"
#include "backend/imageprovider.h"
#include "backend/scannersetup.h"
#include "capture.h"

#include <QCommandLineParser>
#include <QFileInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QLibraryInfo>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QQuickWindow>
#include <QQuickStyle>
#include <QSettings>
#include <QTextStream>
#include <QTimer>
#include <sys/stat.h>

namespace {
void chooseDesktopStyle()
{
    const QString imports = QLibraryInfo::path(QLibraryInfo::QmlImportsPath);
    for (const QString &candidate : {QStringLiteral("org.kde.desktop"), QStringLiteral("org.kde.breeze")}) {
        QString relative = candidate;
        relative.replace(u'.', u'/');
        if (QFileInfo::exists(imports + u'/' + relative + QStringLiteral("/qmldir"))) {
            QQuickStyle::setStyle(candidate);
            return;
        }
    }
}
}

int main(int argc, char **argv)
{
    ::umask(0077);
    QGuiApplication app(argc, argv);
    app.setApplicationName("Dupleo");
    app.setOrganizationName("dupleo");
    app.setApplicationVersion(DUPLEO_VERSION);
    app.setDesktopFileName(QStringLiteral("dupleo"));
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/dupleo.svg")));
    QSettings::setDefaultFormat(QSettings::NativeFormat);

    QCommandLineParser parser;
    parser.setApplicationDescription(QCoreApplication::translate("main", "Scan. Flip. Combine. Compress."));
    const auto help = parser.addHelpOption();
    const auto version = parser.addVersionOption();
    parser.addOption({QStringLiteral("demo"),
                      QCoreApplication::translate("main", "Open a sample manual duplex scan.")});
    parser.addOption({QStringLiteral("capture"),
                      QCoreApplication::translate("main", "Render one screen to a PNG file and exit."),
                      QStringLiteral("file")});
    parser.addOption({QStringLiteral("capture-stage"),
                      QCoreApplication::translate("main", "Screen to render for --capture."),
                      QStringLiteral("stage"), QStringLiteral("review")});
    if (!parser.parse(app.arguments())) {
        QTextStream(stderr) << parser.errorText() << Qt::endl;
        return 2;
    }
    if (parser.isSet(help) || parser.isSet(QStringLiteral("help-all"))) {
        QTextStream(stdout) << parser.helpText();
        return 0;
    }
    if (parser.isSet(version)) {
        QTextStream(stdout) << app.applicationName() << ' ' << app.applicationVersion() << Qt::endl;
        return 0;
    }

    chooseDesktopStyle();

    dupleo::Controller controller;

    qmlRegisterUncreatableType<dupleo::Controller>("Dupleo", 1, 0, "Controller",
                                                   QStringLiteral("Provided by the application."));
    qmlRegisterUncreatableType<dupleo::PageModel>("Dupleo", 1, 0, "PageModel",
                                                  QStringLiteral("Provided by the application."));
    qmlRegisterUncreatableType<dupleo::VariantModel>("Dupleo", 1, 0, "VariantModel",
                                                     QStringLiteral("Provided by the application."));
    qmlRegisterUncreatableType<dupleo::ScannerSetup>("Dupleo", 1, 0, "ScannerSetup",
                                                     QStringLiteral("Provided by the application."));
    qmlRegisterSingletonInstance("Dupleo", 1, 0, "App", &controller);

    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("dupleo"), new dupleo::PageImageProvider);
    QObject::connect(&controller, &dupleo::Controller::languageChanged, &engine, [&engine, &controller] {
        engine.retranslate();
        controller.reloadTranslations();
    });
    engine.loadFromModule("Dupleo", "Main");
    if (engine.rootObjects().isEmpty())
        return 1;

    if (parser.isSet(QStringLiteral("capture"))) {
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
        if (!window)
            return 1;
        dupleo::captureScreen(window, &controller, parser.value(QStringLiteral("capture-stage")),
                              parser.value(QStringLiteral("capture")));
        return app.exec();
    }

    QTimer::singleShot(0, &controller, [&controller, demo = parser.isSet(QStringLiteral("demo"))] {
        controller.startup(demo);
    });
    return app.exec();
}
