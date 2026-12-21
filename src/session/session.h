#pragma once
#include "document/document.h"
#include <QLockFile>
#include <memory>

namespace dupleo {

QString xdgPath(const char *variable, const QString &fallback);
QString sessionRoot();
bool privateDirectory(const QString &path);
QString uniqueName(const QString &suffix);

struct Session {
    QString directory;
    QString title = QStringLiteral("Untitled");
    QString state = QStringLiteral("front");
    bool duplex = true;
    bool completed = false;
    bool calibration = false;
    QString acquisition;
    ScanOptions options;
    Pages fronts, backs, pages;
    std::unique_ptr<QLockFile> lock;

    QString sources() const;
    QString variants() const;
    QString signature() const;
    bool save(QString *error = nullptr) const;
    bool remove();
    bool finishAcquisition();
    static bool recordPage(const QString &directory, const QString &batch, int index,
                           const Page &page, int replacement = -1);
    void replayAcquisition();
    static std::unique_ptr<Session> create(const ScanOptions &options, bool duplex, QString *error);
    static std::unique_ptr<Session> open(const QString &directory, QString *error);
    static QStringList available();
    static void cleanCompleted(int days);
};
}
