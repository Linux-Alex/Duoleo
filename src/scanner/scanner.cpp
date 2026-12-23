#include "scanner/scanner.h"
#include "session/session.h"

#include <QCoreApplication>
#include <QDir>
#include <QImageReader>
#include <QPainter>
#include <QSaveFile>
#include <QThread>

namespace dupleo {

ScanResult MockScanner::scan(const ScanRequest &request, const Cancel &cancel, const PageReady &ready)
{
    ScanResult result;
    const bool back = request.side == "Back";
    const int available = request.mockImages.isEmpty() ? request.mockSheets : request.mockImages.size();
    const int remaining = qMax(0, available - request.mockOffset);
    const int total = request.limit ? qMin(request.limit, remaining) : remaining;
    for (int i = 0; i < total; ++i) {
        if (*cancel) {
            result.cancelled = true;
            break;
        }
        const int offset = request.mockOffset + i;
        const int number = back ? (available - offset) * 2 : offset * 2 + 1;
        QImage image;
        if (!request.mockImages.isEmpty()) {
            image = QImageReader(request.mockImages.at(offset)).read();
        } else {
            const int dpi = request.options.dpi;
            image = QImage(qRound(297 * dpi / 25.4), qRound(210 * dpi / 25.4), QImage::Format_RGB32);
            image.fill(QColor("#fbfaf6"));
            QPainter painter(&image);
            painter.scale(image.width() / 1200.0, image.height() / 848.0);
            painter.setFont(QFont(QStringLiteral("Sans"), 58, QFont::Bold));
            painter.setPen(QColor("#173750"));
            painter.drawText(70, 145, QStringLiteral("Dupleo   /   %1").arg(number));
            painter.setPen(QColor("#007d79"));
            painter.fillRect(72, 179, 1056, 8, painter.pen().color());
            painter.setFont(QFont(QStringLiteral("Sans"), 22));
            painter.setPen(QColor("#222e39"));
            painter.drawText(72, 255, QStringLiteral("Sample manual duplex document"));
            for (int line = 0; line < 16; ++line)
                painter.drawText(72, 310 + line * 27,
                                 QStringLiteral("Sheet %1  ·  %2  ·  Page %3  ·  A4").arg((number + 1) / 2).arg(request.side).arg(number));
        }
        if (image.isNull()) {
            result.error = QCoreApplication::translate("MockScanner", "The mock source image could not be read.");
            break;
        }
        if (request.options.mode.compare("Gray", Qt::CaseInsensitive) == 0)
            image = image.convertToFormat(QImage::Format_Grayscale8);
        if (request.options.mode == "Lineart") {
            image = image.convertToFormat(QImage::Format_Mono, Qt::ThresholdDither);
        }
        Page page{uniqueName(".png"), request.side, 0, request.options.dpi};
        QSaveFile file(QDir(request.directory).filePath(page.file));
        if (!file.open(QIODevice::WriteOnly) || !image.save(&file, "PNG") || !file.commit()) {
            result.error = QCoreApplication::translate("MockScanner", "Cannot save the scanned image. Check available disk space.");
            break;
        }
        ++result.count;
        ready(page);
        QThread::msleep(100);
    }
    return result;
}
}
