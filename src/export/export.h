#pragma once
#include <QStringList>

namespace dupleo {

struct MailCommand {
    QString program;
    QStringList arguments;
    bool detached = false;
};

qint64 estimatedMimeSize(qint64 bytes);
bool copyPdf(const QString &source, const QString &destination, QString *error);
MailCommand mailCommand(const QString &desktop, const QString &attachment, const QString &thunderbirdExecutable);
}
