#include "ui/window.h"
#include "session/session.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QLocale>
#include <QIcon>
#include <QSettings>
#include <QTextStream>
#include <QTranslator>
#include <sys/stat.h>

int main(int argc, char **argv)
{
    ::umask(0077);
    QApplication app(argc, argv);
    app.setApplicationName("Dupleo");
    app.setOrganizationName("dupleo");
    app.setApplicationVersion(DUPLEO_VERSION);
    app.setDesktopFileName("dupleo");
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/dupleo.svg")));
    QSettings::setDefaultFormat(QSettings::NativeFormat);
    QTranslator translator;
    if (translator.load(QLocale(), "dupleo", "_", DUPLEO_TRANSLATIONS) ||
        translator.load(QLocale(), "dupleo", "_", app.applicationDirPath()) ||
        translator.load(QLocale(), "dupleo", "_", QDir(app.applicationDirPath()).filePath("../share/dupleo/translations")))
        app.installTranslator(&translator);

    QCommandLineParser parser;
    parser.setApplicationDescription(QApplication::translate("main", "Scan. Flip. Combine. Compress."));
    const auto help = parser.addHelpOption();
    const auto version = parser.addVersionOption();
    parser.addOption({"demo", QApplication::translate("main", "Open a sample manual duplex scan.")});
    if (!parser.parse(app.arguments())) {
        QTextStream(stderr) << parser.errorText() << Qt::endl;
        return 2;
    }
    if (parser.isSet(help) || parser.isSet("help-all")) {
        QTextStream(stdout) << parser.helpText();
        return 0;
    }
    if (parser.isSet(version)) {
        QTextStream(stdout) << app.applicationName() << ' ' << app.applicationVersion() << Qt::endl;
        return 0;
    }
    dupleo::Window window(parser.isSet("demo"));
    window.show();
    return app.exec();
}
