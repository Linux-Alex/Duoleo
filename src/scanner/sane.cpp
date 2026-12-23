#include "scanner/scanner.h"
#include "session/session.h"

#include <QDir>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QHostAddress>
#include <QImageReader>
#include <QProcess>
#include <QRegularExpression>
#include <QStorageInfo>
#include <QTemporaryDir>
#include <csignal>
#include <sys/prctl.h>
#include <unistd.h>

namespace dupleo {
namespace {

void configure(QProcess &process)
{
    auto environment = QProcessEnvironment::systemEnvironment();
    environment.insert("LC_ALL", "C");
    environment.insert("SANE_DEBUG_DLL", "0");
    process.setProcessEnvironment(environment);
    const pid_t parent = ::getpid();
    process.setChildProcessModifier([parent] {
        ::prctl(PR_SET_PDEATHSIG, SIGTERM);
        if (::getppid() != parent)
            ::_exit(125);
    });
}

void stop(QProcess &process)
{
    if (process.state() == QProcess::NotRunning)
        return;
    if (process.processId() > 0)
        ::kill(static_cast<pid_t>(process.processId()), SIGINT);
    if (!process.waitForFinished(1200)) {
        process.kill();
        process.waitForFinished(1000);
    }
}

QString scanError(const QString &details)
{
    const QString text = details.toLower();
    if (text.contains("jammed"))
        return QCoreApplication::translate("SaneScanner", "Paper jam. Clear the feeder and scan the remaining sheets.");
    if (text.contains("busy"))
        return QCoreApplication::translate("SaneScanner", "The scanner is busy. Wait for the current job to finish and retry.");
    if (text.contains("out of documents") || text.contains("no documents"))
        return QCoreApplication::translate("SaneScanner", "The document feeder is empty. Load the sheets and try again.");
    if (text.contains("cover open"))
        return QCoreApplication::translate("SaneScanner", "Close the scanner cover and try again.");
    if (text.contains("failed to open device") || text.contains("error during device i/o"))
        return QCoreApplication::translate("SaneScanner", "The scanner could not be reached. Check the IP address, power and network connection.");
    if (text.contains("invalid argument") || text.contains("unrecognized option") || text.contains("bad option"))
        return QCoreApplication::translate("SaneScanner", "The scanner rejected the selected source, resolution or colour mode. Refresh its options.");
    return QCoreApplication::translate("SaneScanner", "SANE reported a scanning error. %1").arg(details.trimmed().right(500));
}

struct CommandResult {
    QString out, errors;
    bool ok = false;
};

CommandResult query(const QStringList &args, const Cancel &cancel)
{
    QProcess process;
    configure(process);
    process.start("scanimage", args, QIODevice::ReadOnly);
    if (!process.waitForStarted(2000))
        return {{}, QCoreApplication::translate("SaneScanner", "Cannot start scanimage. Install sane-utils."), false};
    QElapsedTimer timer;
    timer.start();
    while (!process.waitForFinished(100) && process.state() != QProcess::NotRunning) {
        if (*cancel || timer.elapsed() >= 16000) {
            stop(process);
            return {{}, *cancel ? QString{} : QCoreApplication::translate("SaneScanner", "The scanner did not respond within 16 seconds."), false};
        }
    }
    return {QString::fromUtf8(process.readAllStandardOutput()), QString::fromUtf8(process.readAllStandardError()),
            process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0};
}

QString option(const QString &output, const QString &name)
{
    const QRegularExpression expression(QStringLiteral("^\\s*") + QRegularExpression::escape(name) +
        QStringLiteral("[ =]+([^\\r\\n]+?)\\s+\\[[^\\r\\n]*\\]"), QRegularExpression::MultilineOption);
    return expression.match(output).captured(1).trimmed();
}

bool flatbed(const QString &source)
{
    return source.contains("Flatbed", Qt::CaseInsensitive) || source.contains("Platen", Qt::CaseInsensitive);
}
}

QList<Device> SaneScanner::discover(const QString &ip, const Cancel &cancel, QString *error)
{
    const QHostAddress address(ip.trimmed());
    if (address.isNull() || !(address.isPrivateUse() || address.isLinkLocal() || address.isLoopback())) {
        *error = QCoreApplication::translate("SaneScanner", "Enter a valid local scanner IP address, for example 192.168.1.153.");
        return {};
    }
    const auto listed = query({"-f", "%d\t%v\t%m\t%t%n"}, cancel);
    const QRegularExpression ipToken(QStringLiteral("(?<![0-9A-Fa-f.])") + QRegularExpression::escape(ip.trimmed()) +
        QStringLiteral("(?![0-9A-Fa-f.])"));
    QList<Device> devices;
    for (const auto &line : listed.out.split('\n')) {
        const auto fields = line.split('\t');
        if (fields.size() != 4 || !ipToken.match(line).hasMatch())
            continue;
        const QString backend = fields.first().section(':', 0, 0);
        devices.append({fields.first(), QStringLiteral("%1 · %2").arg(fields[2], backend)});
    }
    if (devices.isEmpty() && !*cancel)
        *error = listed.ok ? QCoreApplication::translate("SaneScanner", "No SANE devices were discovered at %1. Check power, IP and local network discovery.").arg(ip)
                           : listed.errors.trimmed();
    return devices;
}

Capabilities SaneScanner::capabilities(const QString &device, const QString &source, const QString &mode, const Cancel &cancel)
{
    QStringList args{"-d", device};
    if (!source.isEmpty())
        args << "--source" << source;
    if (!mode.isEmpty())
        args << "--mode" << mode;
    args << "-A";
    const auto details = query(args, cancel);
    Capabilities caps;
    if (!details.ok) {
        caps.error = details.errors.isEmpty() ? QString{} : scanError(details.errors);
        return caps;
    }
    caps.sources = option(details.out, "--source").split('|', Qt::SkipEmptyParts);
    caps.modes = option(details.out, "--mode").split('|', Qt::SkipEmptyParts);
    QString resolution = option(details.out, "--resolution");
    resolution.remove("dpi");
    const auto range = QRegularExpression("^(\\d+)\\.\\.(\\d+)(?:.*steps of (\\d+))?").match(resolution);
    if (range.hasMatch()) {
        const int low = range.captured(1).toInt();
        const int high = range.captured(2).toInt();
        const int step = qMax(1, range.captured(3).toInt());
        for (const int dpi : {low, 75, 100, 150, 200, 300, 400, 600, 1200, high})
            if (dpi >= low && dpi <= high && (dpi - low) % step == 0 && !caps.resolutions.contains(dpi))
                caps.resolutions.append(dpi);
    } else {
        for (const auto &value : resolution.split('|')) {
            bool valid;
            int dpi = value.trimmed().toInt(&valid);
            if (valid && dpi > 0)
                caps.resolutions.append(dpi);
        }
    }
    const QRegularExpression dimension("\\.\\.([0-9.]+)mm");
    caps.maximumMm = {dimension.match(option(details.out, "-x")).captured(1).toDouble(),
                      dimension.match(option(details.out, "-y")).captured(1).toDouble()};
    return caps;
}

ScanResult SaneScanner::scan(const ScanRequest &request, const Cancel &cancel, const PageReady &ready)
{
    if (*cancel)
        return {0, {}, true};
    if (request.options.device.isEmpty())
        return {0, QCoreApplication::translate("SaneScanner", "Discover and select a scanner in Scanner Settings."), false};
    QTemporaryDir batch(QDir(request.directory).filePath(".scan-XXXXXX"));
    if (!batch.isValid())
        return {0, QCoreApplication::translate("SaneScanner", "Cannot create the scan workspace. Check available disk space."), false};

    const auto &options = request.options;
    QStringList args{"-d", options.device, "--format=pnm"};
    if (!options.source.isEmpty())
        args << "--source" << options.source;
    if (!options.mode.isEmpty())
        args << "--mode" << options.mode;
    args << "--resolution" << QString::number(options.dpi) << "-x" << "210" << "-y" << "297"
         << "--batch=page%06d.pnm";
    const int limit = flatbed(options.source) ? 1 : request.limit;
    if (limit > 0)
        args << QStringLiteral("--batch-count=%1").arg(limit);
    QProcess process;
    configure(process);
    process.setWorkingDirectory(batch.path());
    process.setStandardOutputFile(QProcess::nullDevice());
    process.start("scanimage", args, QIODevice::ReadOnly);
    if (!process.waitForStarted(2000))
        return {0, QCoreApplication::translate("SaneScanner", "Cannot start scanimage. Install sane-utils."), false};

    const QRegularExpression done("Scanned page (\\d+)\\. \\(scanner status = (0|5)\\)");
    QElapsedTimer idle;
    idle.start();
    QByteArray pending;
    QString diagnostics;
    ScanResult result;
    do {
        process.waitForReadyRead(100);
        pending += process.readAllStandardError();
        while (pending.contains('\n')) {
            const qsizetype next = pending.indexOf('\n');
            const QString line = QString::fromUtf8(pending.first(next));
            pending.remove(0, next + 1);
            const auto match = done.match(line);
            if (!match.hasMatch()) {
                diagnostics = (diagnostics + line + '\n').right(3000);
                continue;
            }
            const auto candidate = QDir(batch.path()).filePath(QStringLiteral("page%1.pnm")
                .arg(match.captured(1).toInt(), 6, 10, QLatin1Char('0')));
            QImageReader reader(candidate);
            if (!reader.size().isValid() || !reader.canRead()) {
                result.error = QCoreApplication::translate("SaneScanner", "The scanner returned a damaged page. Scan that sheet again.");
                break;
            }
            Page page{uniqueName(".pnm"), request.side, 0, options.dpi};
            if (!QFile::rename(candidate, QDir(request.directory).filePath(page.file))) {
                result.error = QCoreApplication::translate("SaneScanner", "Cannot store a scanned page. Check available disk space.");
                break;
            }
            ready(page);
            ++result.count;
            idle.restart();
        }

        if (*cancel || !result.error.isEmpty()) {
            result.cancelled = *cancel;
            stop(process);
            break;
        }
        if (idle.elapsed() > 120000 || QStorageInfo(request.directory).bytesAvailable() < 32 * 1024 * 1024) {
            stop(process);
            result.error = idle.elapsed() > 120000
                ? QCoreApplication::translate("SaneScanner", "The scanner stopped returning pages. Check its network connection and feeder.")
                : QCoreApplication::translate("SaneScanner", "Storage is almost full. Free disk space before scanning more pages.");
            break;
        }
    } while (process.state() != QProcess::NotRunning || process.bytesAvailable());

    if (!result.cancelled && result.error.isEmpty()) {
        const bool empty = diagnostics.contains("out of documents", Qt::CaseInsensitive);
        if ((empty && result.count == 0) || (!empty && (process.exitCode() != 0 ||
            process.exitStatus() != QProcess::NormalExit || result.count == 0)))
            result.error = scanError(diagnostics);
    }
    return result;
}
}
