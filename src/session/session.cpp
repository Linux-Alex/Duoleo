#include "session/session.h"

#include <QCryptographicHash>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QUuid>
#include <sys/stat.h>
#include <algorithm>

namespace dupleo {

QString xdgPath(const char *variable, const QString &fallback)
{
    const QString configured = qEnvironmentVariable(variable);
    return QDir::isAbsolutePath(configured) ? configured : QDir::home().filePath(fallback);
}

QString sessionRoot()
{
    return QDir(xdgPath("XDG_STATE_HOME", ".local/state")).filePath("dupleo/sessions");
}

bool privateDirectory(const QString &path)
{
    return QDir().mkpath(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner) &&
           !QFileInfo(path).isSymLink() && ::chmod(QFile::encodeName(path).constData(), 0700) == 0;
}

QString uniqueName(const QString &suffix)
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces) + suffix;
}

QString Session::sources() const { return QDir(directory).filePath("sources"); }
QString Session::variants() const { return QDir(directory).filePath("variants"); }

QString Session::signature() const
{
    const QJsonObject content{{"landscape", options.landscape}, {"pages", pagesJson(pages)}};
    return QString::fromLatin1(QCryptographicHash::hash(
        QJsonDocument(content).toJson(QJsonDocument::Compact), QCryptographicHash::Sha256).toHex());
}

bool Session::save(QString *error) const
{
    QSaveFile file(QDir(directory).filePath("session.json"));
    const QJsonObject metadata{{"version", 1}, {"id", QFileInfo(directory).fileName()},
        {"title", title}, {"state", state}, {"duplex", duplex}, {"completed", completed},
        {"calibration", calibration}, {"acquisition", acquisition},
        {"options", options.json()}, {"fronts", pagesJson(fronts)}, {"backs", pagesJson(backs)},
        {"pages", pagesJson(pages)}, {"variantKey", signature()}};
    const QByteArray data = QJsonDocument(metadata).toJson();
    if (file.open(QIODevice::WriteOnly) && file.write(data) == data.size() && file.commit())
        return true;
    if (error)
        *error = file.errorString();
    return false;
}

std::unique_ptr<Session> Session::create(const ScanOptions &options, bool duplex, QString *error)
{
    auto session = std::make_unique<Session>();
    session->directory = QDir(sessionRoot()).filePath(uniqueName({}));
    if (!privateDirectory(QFileInfo(sessionRoot()).absolutePath()) || !privateDirectory(sessionRoot()) ||
        !privateDirectory(session->directory) || !privateDirectory(session->sources()) ||
        !privateDirectory(session->variants())) {
        *error = QCoreApplication::translate("Session", "Cannot create the private session directory.");
        return {};
    }
    session->lock = std::make_unique<QLockFile>(QDir(session->directory).filePath("lock"));
    session->lock->setStaleLockTime(0);
    session->options = options;
    session->duplex = duplex;
    if (!session->lock->tryLock()) {
        *error = QCoreApplication::translate("Session", "Cannot lock the session workspace. Another Dupleo window may be using it.");
        return {};
    }
    if (!session->save(error)) {
        if (error->isEmpty())
            *error = QCoreApplication::translate("Session", "Cannot write the session metadata.");
        return {};
    }
    return session;
}

std::unique_ptr<Session> Session::open(const QString &directory, QString *error)
{
    auto session = std::make_unique<Session>();
    session->directory = directory;
    QFile metadata(QDir(directory).filePath("session.json"));
    if (QFileInfo(directory).isSymLink() || !QFileInfo::exists(metadata.fileName())) {
        *error = QCoreApplication::translate("Session", "Cannot open the session metadata.");
        return {};
    }
    session->lock = std::make_unique<QLockFile>(QDir(directory).filePath("lock"));
    session->lock->setStaleLockTime(0);
    if (!session->lock->tryLock()) {
        *error = QCoreApplication::translate("Session", "This session is open in another Dupleo window.");
        return {};
    }
    if (!metadata.open(QIODevice::ReadOnly)) {
        *error = QCoreApplication::translate("Session", "Cannot read the session metadata.");
        return {};
    }
    const QJsonObject data = QJsonDocument::fromJson(metadata.readAll()).object();
    if (data["version"].toInt() != 1 || !privateDirectory(session->sources()) ||
        !privateDirectory(session->variants())) {
        *error = QCoreApplication::translate("Session", "This session is damaged or uses an unsupported format.");
        return {};
    }
    session->title = data["title"].toString();
    session->state = data["state"].toString("front");
    session->duplex = data["duplex"].toBool();
    session->completed = data["completed"].toBool();
    session->calibration = data["calibration"].toBool();
    session->acquisition = data["acquisition"].toString();
    session->options = ScanOptions::fromJson(data["options"].toObject());
    session->fronts = readPages(data["fronts"].toArray());
    session->backs = readPages(data["backs"].toArray());
    session->pages = readPages(data["pages"].toArray());
    session->replayAcquisition();
    return session;
}

bool Session::recordPage(const QString &directory, const QString &batch, int index,
                         const Page &page, int replacement)
{
    const QString journal = QDir(directory).filePath("acquisition");
    if (!privateDirectory(journal))
        return false;
    const QString name = QStringLiteral("%1-%2.json").arg(batch).arg(index, 7, 10, QLatin1Char('0'));
    QSaveFile file(QDir(journal).filePath(name));
    const QByteArray receipt = QJsonDocument(QJsonObject{{"page", page.json()}, {"replace", replacement}}).toJson();
    return file.open(QIODevice::WriteOnly) && file.write(receipt) == receipt.size() && file.commit();
}

bool Session::finishAcquisition()
{
    const QString previous = acquisition;
    acquisition.clear();
    if (!save()) {
        acquisition = previous;
        return false;
    }
    const QDir journal(QDir(directory).filePath("acquisition"));
    for (const auto &name : journal.entryList({previous + "-*.json"}, QDir::Files))
        QFile::remove(journal.filePath(name));
    return true;
}

void Session::replayAcquisition()
{
    if (acquisition.isEmpty())
        return;
    const QDir journal(QDir(directory).filePath("acquisition"));
    for (const auto &name : journal.entryList({acquisition + "-*.json"}, QDir::Files | QDir::NoSymLinks, QDir::Name)) {
        QFile receipt(journal.filePath(name));
        if (!receipt.open(QIODevice::ReadOnly))
            continue;
        const auto data = QJsonDocument::fromJson(receipt.readAll()).object();
        Page page = Page::fromJson(data["page"].toObject());
        if (page.file.isEmpty() || !QFileInfo::exists(QDir(sources()).filePath(page.file)))
            continue;
        const int index = data["replace"].toInt(-1);
        if (index >= 0 && index < pages.size()) {
            const Page old = pages[index];
            if (old.file != page.file) {
                page.side = old.side == "Front" || old.side == "Back" ? old.side : QStringLiteral("Scan");
                page.rotation = old.rotation;
                pages[index] = page;
            }
        } else if (index < 0) {
            Pages &pass = page.side == "Import" ? pages : page.side == "Back" ? backs : fronts;
            const auto existing = std::find_if(pass.cbegin(), pass.cend(), [&](const Page &p) { return p.file == page.file; });
            if (existing == pass.cend())
                pass.append(page);
        }
        completed = false;
    }
    finishAcquisition();
}

bool Session::remove()
{
    const QDir root(directory);
    if (!lock || !lock->isLocked())
        return false;
    bool removed = true;
    for (const auto &entry : root.entryInfoList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot)) {
        if (entry.fileName() == "lock")
            continue;
        const bool ok = entry.isDir() && !entry.isSymLink() ? QDir(entry.absoluteFilePath()).removeRecursively() :
            QFile::remove(entry.absoluteFilePath());
        removed = ok && removed;
    }
    lock->unlock();
    return removed && QDir().rmdir(directory);
}

QStringList Session::available()
{
    QStringList result;
    const QDir root(sessionRoot());
    for (const auto &entry : root.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks, QDir::Time))
        if (QFileInfo::exists(QDir(entry.absoluteFilePath()).filePath("session.json")))
            result.append(entry.absoluteFilePath());
    return result;
}

void Session::cleanCompleted(int days)
{
    if (days <= 0)
        return;
    const auto cutoff = QDateTime::currentDateTime().addDays(-days);
    for (const auto &path : available()) {
        if (QFileInfo(QDir(path).filePath("session.json")).lastModified() >= cutoff)
            continue;
        QString error;
        auto session = open(path, &error);
        if (session && session->completed)
            session->remove();
    }
}
}
