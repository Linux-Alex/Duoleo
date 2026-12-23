#pragma once

#include "document/document.h"

#include <QQuickImageProvider>

namespace dupleo {

/// Builds an image:// URL for a session page. The rotation combines the page's
/// own rotation with the orientation correction that fits the page into the
/// configured A4 orientation. Blank pages have no file and return an empty URL.
QString pageImageUrl(const QString &directory, const Page &page, bool landscape, int maxEdge);

/// Serves page images to Qt Quick. Instances are stateless, so requestImage()
/// is safe to run on the QQuickPixmapReader thread pool.
class PageImageProvider : public QQuickImageProvider {
public:
    PageImageProvider();

    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
};

}
