#pragma once
#include <QImage>
#include <QJsonObject>
#include <QList>
#include <QString>

namespace dupleo {

struct Page {
    QString file;
    QString side;
    int rotation = 0;
    int dpi = 300;
    bool suspected = false;
    bool confirmed = false;
    QJsonObject json() const;
    static Page fromJson(const QJsonObject &value);
    bool operator==(const Page &) const = default;
};
using Pages = QList<Page>;

struct Order {
    bool reverseFront = false;
    bool reverseBack = true;
    int frontRotation = 0;
    int backRotation = 0;
    QJsonObject json() const;
    static Order fromJson(const QJsonObject &value);
};

struct ScanOptions {
    QString ip = QStringLiteral("192.168.1.153");
    QString device;
    QString source;
    QString mode = QStringLiteral("Color");
    int dpi = 300;
    bool landscape = true;
    bool mock = false;
    Order order;
    QJsonObject json() const;
    static ScanOptions fromJson(const QJsonObject &value);
};

QJsonArray pagesJson(const Pages &pages);
Pages readPages(const QJsonArray &array);
Pages reconstruct(Pages fronts, Pages backs, const Order &order, bool *matched = nullptr);
QImage pageImage(const QString &directory, const Page &page, bool landscape, int maxEdge = 0);
QRectF fitImage(QSize image, QSizeF page);
bool looksBlank(const QImage &image, int contrast, double maxInkPercent);
QString formatSize(qint64 bytes);
}
