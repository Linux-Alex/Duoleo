#include "session/session.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QUuid>
#include <sys/stat.h>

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
        *error = QStringLiteral("Cannot create the private session directory.");
        return {};
    }
    session->lock = std::make_unique<QLockFile>(QDir(session->directory).filePath("lock"));
    session->lock->setStaleLockTime(0);
    session->options = options;
    session->duplex = duplex;
    if (!session->lock->tryLock() || !session->save(error))
        return {};
    return session;
}

std::unique_ptr<Session> Session::open(const QString &directory, QString *error)
{
    auto session = std::make_unique<Session>();
    session->directory = directory;
    QFile metadata(QDir(directory).filePath("session.json"));
    if (QFileInfo(directory).isSymLink() || !metadata.open(QIODevice::ReadOnly)) {
        *error = QStringLiteral("Cannot open the session metadata.");
        return {};
    }
    session->lock = std::make_unique<QLockFile>(QDir(directory).filePath("lock"));
    session->lock->setStaleLockTime(0);
    if (!session->lock->tryLock()) {
        *error = QStringLiteral("This session is open in another Dupleo window.");
        return {};
    }
    const QJsonObject data = QJsonDocument::fromJson(metadata.readAll()).object();
    if (data["version"].toInt() != 1 || !privateDirectory(session->sources()) ||
        !privateDirectory(session->variants())) {
        *error = QStringLiteral("This session is damaged or uses an unsupported format.");
        return {};
    }
    session->title = data["title"].toString();
    session->state = data["state"].toString("front");
    session->duplex = data["duplex"].toBool();
    session->completed = data["completed"].toBool();
    session->options = ScanOptions::fromJson(data["options"].toObject());
    session->fronts = readPages(data["fronts"].toArray());
    session->backs = readPages(data["backs"].toArray());
    session->pages = readPages(data["pages"].toArray());
    return session;
}

bool Session::remove()
{
    return QDir(directory).removeRecursively();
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
