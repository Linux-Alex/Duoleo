#pragma once
#include "scanner/scanner.h"

namespace dupleo {

enum class Colour { Preserve, Gray, Mono };
enum class Codec { Lossless, Jpeg, Group4 };

struct Profile {
    QString name;
    int dpi = 0;
    int quality = 100;
    Colour colour = Colour::Preserve;
    Codec codec = Codec::Lossless;
    QString key() const;
};

struct Variant {
    QString path;
    qint64 bytes = 0;
    int effectiveDpi = 0;
    Profile profile;
    qint64 target = 0;
    bool achieved = false;
    QString error;
};

struct PdfJob {
    QString sources;
    QString cache;
    Pages pages;
    bool landscape = true;
};

struct Target {
    qint64 bytes = 5000000;
    int minimumDpi = 120;
    int minimumQuality = 45;
    bool gray = false;
    bool mono = false;
};

using Progress = std::function<void(int, int)>;
QList<Profile> profiles();
Variant generatePdf(const PdfJob &job, const Profile &profile, const Cancel &cancel, const Progress &progress = {});
Variant cachedTargetPdf(const PdfJob &job, const Target &target);
Variant optimizePdf(const PdfJob &job, const Target &target, const Cancel &cancel, const Progress &progress = {});
QString importFiles(const QStringList &paths, const QString &sources, const Cancel &cancel, const PageReady &ready);
}
