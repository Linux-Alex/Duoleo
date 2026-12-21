#include "document/document.h"

#include <QCoreApplication>
#include <QColorSpace>
#include <QDir>
#include <QImageReader>
#include <QJsonArray>
#include <QLocale>
#include <QRegularExpression>
#include <algorithm>
#include <array>

namespace dupleo {

QJsonObject Page::json() const
{
    return {{"file", file}, {"side", side}, {"rotation", rotation}, {"dpi", dpi},
            {"suspected", suspected}, {"confirmed", confirmed}};
}

Page Page::fromJson(const QJsonObject &v)
{
    Page p{v["file"].toString(), v["side"].toString(), v["rotation"].toInt(),
           qBound(1, v["dpi"].toInt(300), 9600), v["suspected"].toBool(), v["confirmed"].toBool()};
    static const QRegularExpression filename("^[0-9a-f-]{36}\\.(?:png|pnm|jpg|tif|bmp|webp|gif)$");
    if (!p.file.isEmpty() && !filename.match(p.file).hasMatch())
        p.file = QStringLiteral("invalid-source");
    return p;
}

QJsonObject Order::json() const
{
    return {{"reverseFront", reverseFront}, {"reverseBack", reverseBack},
            {"frontRotation", frontRotation}, {"backRotation", backRotation}};
}

Order Order::fromJson(const QJsonObject &v)
{
    return {v["reverseFront"].toBool(), v["reverseBack"].toBool(true),
            v["frontRotation"].toInt(), v["backRotation"].toInt()};
}

QJsonObject ScanOptions::json() const
{
    return {{"ip", ip}, {"device", device}, {"source", source}, {"mode", mode}, {"dpi", dpi},
            {"landscape", landscape}, {"mock", mock}, {"order", order.json()}};
}

ScanOptions ScanOptions::fromJson(const QJsonObject &v)
{
    ScanOptions options;
    options.ip = v["ip"].toString(options.ip);
    options.device = v["device"].toString();
    options.source = v["source"].toString();
    options.mode = v["mode"].toString(options.mode);
    options.dpi = qBound(1, v["dpi"].toInt(options.dpi), 9600);
    options.landscape = v["landscape"].toBool(true);
    options.mock = v["mock"].toBool();
    options.order = Order::fromJson(v["order"].toObject());
    return options;
}

QJsonArray pagesJson(const Pages &pages)
{
    QJsonArray array;
    for (const auto &page : pages)
        array.append(page.json());
    return array;
}

Pages readPages(const QJsonArray &array)
{
    Pages pages;
    for (const auto &value : array)
        pages.append(Page::fromJson(value.toObject()));
    return pages;
}

Pages reconstruct(Pages fronts, Pages backs, const Order &order, bool *matched)
{
    const bool equal = fronts.size() == backs.size();
    if (matched)
        *matched = equal;
    if (!equal)
        return {};
    if (order.reverseFront)
        std::reverse(fronts.begin(), fronts.end());
    if (order.reverseBack)
        std::reverse(backs.begin(), backs.end());
    Pages result;
    result.reserve(fronts.size() * 2);
    for (qsizetype i = 0; i < fronts.size(); ++i) {
        fronts[i].rotation = (fronts[i].rotation + order.frontRotation) % 360;
        backs[i].rotation = (backs[i].rotation + order.backRotation) % 360;
        result << fronts[i] << backs[i];
    }
    return result;
}

QImage pageImage(const QString &directory, const Page &page, bool landscape, int maxEdge)
{
    if (page.file.isEmpty()) {
        QImage blank(landscape ? QSize(594, 420) : QSize(420, 594), QImage::Format_Grayscale8);
        blank.fill(Qt::white);
        return blank;
    }
    QImageReader reader(QDir(directory).filePath(page.file));
    reader.setAutoTransform(true);
    if (maxEdge > 0) {
        const QSize dimensions = reader.size();
        if (dimensions.isValid() && qMax(dimensions.width(), dimensions.height()) > maxEdge)
            reader.setScaledSize(dimensions.scaled(maxEdge, maxEdge, Qt::KeepAspectRatio));
    }
    QImage image = reader.read();
    if (image.isNull())
        return {};
    if (image.colorSpace().isValid() && image.colorSpace() != QColorSpace::SRgb)
        image.convertToColorSpace(QColorSpace::SRgb);
    const int orient = (page.side == "Front" || page.side == "Back" || page.side == "Scan") &&
        ((image.width() > image.height()) != landscape) ? 90 : 0;
    const int rotation = (page.rotation + orient) % 360;
    return rotation ? image.transformed(QTransform().rotate(rotation)) : image;
}

QRectF fitImage(QSize image, QSizeF page)
{
    const QSizeF fitted = QSizeF(image).scaled(page, Qt::KeepAspectRatio);
    return {(page.width() - fitted.width()) / 2, (page.height() - fitted.height()) / 2,
            fitted.width(), fitted.height()};
}

bool looksBlank(const QImage &image, int contrast, double maxInkPercent)
{
    if (image.isNull())
        return false;
    const QImage gray = image.scaled(720, 720, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                            .convertToFormat(QImage::Format_Grayscale8);
    const int marginX = gray.width() / 20;
    const int marginY = gray.height() / 20;
    qsizetype ink = 0;
    qsizetype area = 0;
    // Use a local light percentile so gently varying shadows and tinted stock
    // do not set a global white point. Ignore isolated one-pixel specks.
    constexpr int tile = 32;
    for (int y = marginY; y < gray.height() - marginY; y += tile) {
        for (int x = marginX; x < gray.width() - marginX; x += tile) {
            const int endX = qMin(x + tile, gray.width() - marginX);
            const int endY = qMin(y + tile, gray.height() - marginY);
            std::array<int, 256> histogram{};
            for (int row = y; row < endY; ++row)
                for (int col = x; col < endX; ++col)
                    ++histogram[gray.constScanLine(row)[col]];
            const int count = (endX - x) * (endY - y);
            int background = 255;
            for (int samples = histogram[background]; samples < qMax(1, count / 5) && background > 0;)
                samples += histogram[--background];
            const int threshold = background - contrast;
            for (int row = y; row < endY; ++row)
                for (int col = x; col < endX; ++col)
                    if (col + 1 < gray.width() && gray.constScanLine(row)[col] < threshold &&
                        gray.constScanLine(row)[col + 1] < threshold)
                        ++ink;
            area += count;
        }
    }
    return area && 100.0 * ink / area <= maxInkPercent;
}

QString formatSize(qint64 bytes)
{
    return QLocale().formattedDataSize(bytes, 2, QLocale::DataSizeSIFormat);
}
}
