#include "ui/window.h"
#include "session/session.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QLocale>
#include <QSettings>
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
    QSettings::setDefaultFormat(QSettings::NativeFormat);
    QTranslator translator;
    if (translator.load(QLocale(), "dupleo", "_", DUPLEO_TRANSLATIONS) ||
        translator.load(QLocale(), "dupleo", "_", app.applicationDirPath()))
        app.installTranslator(&translator);

    QCommandLineParser parser;
    parser.setApplicationDescription(QApplication::translate("main", "Scan. Flip. Combine. Compress."));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOption({"demo", QApplication::translate("main", "Open a sample manual duplex scan.")});
    parser.process(app);
    dupleo::Window window(parser.isSet("demo"));
    window.show();
    return app.exec();
}
