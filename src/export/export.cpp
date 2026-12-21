#include "export/export.h"

#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QUrl>

namespace dupleo {

qint64 estimatedMimeSize(qint64 bytes)
{
    if (bytes <= 0)
        return 0;
    const qint64 base64 = 4 * ((bytes + 2) / 3);
    return base64 + 2 * ((base64 + 75) / 76);
}

bool copyPdf(const QString &source, const QString &destination, QString *error)
{
    if (QFileInfo(source).absoluteFilePath() == QFileInfo(destination).absoluteFilePath())
        return true;
    QFile original(source);
    QSaveFile result(destination);
    if (!original.open(QIODevice::ReadOnly)) {
        *error = original.errorString();
        return false;
    }
    if (!result.open(QIODevice::WriteOnly)) {
        *error = result.errorString();
        return false;
    }
    QByteArray data(256 * 1024, Qt::Uninitialized);
    for (;;) {
        const auto count = original.read(data.data(), data.size());
        if (!count)
            break;
        if (count < 0 || result.write(data.constData(), count) != count) {
            *error = count < 0 ? original.errorString() : result.errorString();
            return false;
        }
    }
    if (result.commit())
        return true;
    *error = result.errorString();
    return false;
}

MailCommand mailCommand(const QString &desktop, const QString &attachment, const QString &thunderbirdExecutable)
{
    const QString handler = desktop.trimmed().toLower();
    if (!thunderbirdExecutable.isEmpty() &&
        (handler.startsWith("thunderbird") || handler.startsWith("org.mozilla.thunderbird"))) {
        const QString path = QFileInfo(attachment).absoluteFilePath();
        const QString uri = QStringLiteral("file://") + QString::fromLatin1(QUrl::toPercentEncoding(path, "/"));
        return {thunderbirdExecutable, {"-compose", QStringLiteral("attachment='%1'").arg(uri)}, true};
    }
    return {QStringLiteral("xdg-email"), {QStringLiteral("--attach"), attachment}, false};
}
}
