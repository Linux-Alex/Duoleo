#include "pdf/pdf.h"
#include "session/session.h"

#include <QDir>
#include <QImageReader>
#include <QPdfDocument>
#include <QSaveFile>
#include <QStorageInfo>

namespace dupleo {

QString importFiles(const QStringList &paths, const QString &sources, const Cancel &cancel, const PageReady &ready)
{
    for (const auto &path : paths) {
        if (*cancel)
            return {};
        if (QFileInfo(path).suffix().compare("pdf", Qt::CaseInsensitive) == 0) {
            QPdfDocument pdf;
            if (pdf.load(path) != QPdfDocument::Error::None || pdf.pageCount() <= 0)
                return QStringLiteral("Cannot open %1. Check that the PDF is valid and does not require a password.").arg(QFileInfo(path).fileName());
            for (int i = 0; i < pdf.pageCount() && !*cancel; ++i) {
                if (QStorageInfo(sources).bytesAvailable() < 32 * 1024 * 1024)
                    return QStringLiteral("Storage is almost full. Free disk space to continue importing.");
                const QSizeF points = pdf.pagePointSize(i);
                if (!points.isValid() || points.width() < 1 || points.height() < 1)
                    return QStringLiteral("Page %1 has invalid dimensions.").arg(i + 1);
                const qreal scale = qMin(300.0 / 72, 6000.0 / qMax(points.width(), points.height()));
                const QImage image = pdf.render(i, (points * scale).toSize());
                Page page{uniqueName(".png"), "Import", 0, qMax(1, qRound(scale * 72))};
                QSaveFile file(QDir(sources).filePath(page.file));
                if (image.isNull() || !file.open(QIODevice::WriteOnly) || !image.save(&file, "PNG") || !file.commit())
                    return QStringLiteral("Could not import PDF page %1. Check the file and available storage.").arg(i + 1);
                ready(page);
            }
        } else {
            QImageReader reader(path);
            reader.setAutoTransform(true);
            const QByteArray format = reader.format().toLower();
            const QImage image = reader.read();
            if (image.isNull())
                return QStringLiteral("Cannot read %1 as an image.").arg(QFileInfo(path).fileName());
            const int dpi = image.dotsPerMeterX() > 0 ? qRound(image.dotsPerMeterX() * 0.0254) : 300;
            const QString suffix = format == "jpeg" ? QStringLiteral(".jpg") :
                format == "tiff" ? QStringLiteral(".tif") : QStringLiteral(".") + QString::fromLatin1(format);
            const bool preserve = QStringList{".png", ".pnm", ".jpg", ".tif", ".bmp", ".webp", ".gif"}.contains(suffix);
            Page page{uniqueName(preserve ? suffix : QStringLiteral(".png")), "Import", 0, qBound(1, dpi, 9600)};
            const QString output = QDir(sources).filePath(page.file);
            if (preserve) {
                if (!QFile::copy(path, output))
                    return QStringLiteral("Cannot copy the source image into the session.");
                QFile::setPermissions(output, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
            } else {
                QSaveFile file(output);
                if (!file.open(QIODevice::WriteOnly) || !image.save(&file, "PNG") || !file.commit())
                    return QStringLiteral("Cannot store the decoded image in the session.");
            }
            ready(page);
        }
    }
    return {};
}
}
