#include "backend/imageprovider.h"

#include <QColorSpace>
#include <QDir>
#include <QImageReader>
#include <QUrl>

namespace dupleo {

QString pageImageUrl(const QString &directory, const Page &page, bool landscape, int maxEdge)
{
    if (page.file.isEmpty())
        return {};
    const QString path = QDir(directory).filePath(page.file);
    int rotation = page.rotation;
    const QSize dimensions = QImageReader(path).size();
    const bool scanned = page.side == "Front" || page.side == "Back" || page.side == "Scan";
    if (dimensions.isValid() && scanned && ((dimensions.width() > dimensions.height()) != landscape))
        rotation = (rotation + 90) % 360;
    return QStringLiteral("image://dupleo/%1?r=%2&e=%3")
        .arg(QString::fromLatin1(QUrl::toPercentEncoding(path, "/")),
             QString::number(rotation), QString::number(maxEdge));
}

PageImageProvider::PageImageProvider()
    : QQuickImageProvider(QQuickImageProvider::Image)
{
}

QImage PageImageProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    const qsizetype separator = id.indexOf(u'?');
    const QString encoded = separator < 0 ? id : id.left(separator);
    const QString query = separator < 0 ? QString{} : id.mid(separator + 1);
    const QString path = QUrl::fromPercentEncoding(encoded.toLatin1());

    int rotation = 0;
    int edge = 0;
    for (const QString &token : query.split(u'&', Qt::SkipEmptyParts)) {
        const QString key = token.section(u'=', 0, 0);
        const QString value = token.section(u'=', 1);
        if (key == "r")
            rotation = value.toInt();
        else if (key == "e")
            edge = value.toInt();
    }

    QImageReader reader(path);
    reader.setAutoTransform(true);
    if (edge > 0) {
        const QSize dimensions = reader.size();
        if (dimensions.isValid() && qMax(dimensions.width(), dimensions.height()) > edge)
            reader.setScaledSize(dimensions.scaled(edge, edge, Qt::KeepAspectRatio));
    }
    QImage image = reader.read();
    if (image.isNull())
        return {};
    if (requestedSize.isValid() && !requestedSize.isEmpty()) {
        // Qt can only request a bounded size; keep the aspect ratio of the source.
        image = image.scaled(requestedSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    if (image.colorSpace().isValid() && image.colorSpace() != QColorSpace::SRgb)
        image.convertToColorSpace(QColorSpace::SRgb);
    rotation %= 360;
    if (rotation != 0)
        image = image.transformed(QTransform().rotate(rotation));
    if (size)
        *size = image.size();
    return image;
}

}
