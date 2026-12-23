#include "backend/controller.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QPdfDocument>
#include <QSaveFile>
#include <QUrl>

namespace dupleo {
namespace {
constexpr int minimumPreviewWidth = 480;
constexpr int maximumPreviewWidth = 3200;
}

QString Controller::previewImageUrl() const
{
    return m_previewUrl.isEmpty() ? QString{} : QUrl::fromLocalFile(m_previewUrl).toString();
}

QString Controller::previewOriginalImageUrl() const
{
    return m_previewOriginalUrl.isEmpty() ? QString{} : QUrl::fromLocalFile(m_previewOriginalUrl).toString();
}

void Controller::requestPdfPreview(int index, bool compare)
{
    if (!canWork() || m_session->pages.isEmpty()) {
        message(tr("Scan or import pages before exporting a PDF."));
        return;
    }
    const int wantedPage = qMax(0, m_currentPage);
    ensureVariant(index, [this, compare, wantedPage](const Variant &variant) {
        if (!m_session)
            return;
        const Variant original = m_variantList.isEmpty() ? Variant{} : m_variantList.first();
        m_previewVariant.reset();
        m_previewOriginal.reset();
        m_previewVariant = std::make_unique<QPdfDocument>();
        m_previewVariant->load(variant.path);
        m_previewVariantKey = QString::fromLatin1(QCryptographicHash::hash(
            variant.path.toUtf8(), QCryptographicHash::Md5).toHex().left(8));
        m_previewName = variant.profile.name;
        m_previewOriginalLabel = tr("Original · %1").arg(formatSize(original.bytes));
        m_previewComparing = compare && !original.path.isEmpty() && original.path != variant.path;
        if (m_previewComparing) {
            m_previewOriginal = std::make_unique<QPdfDocument>();
            m_previewOriginal->load(original.path);
            m_previewOriginalKey = QString::fromLatin1(QCryptographicHash::hash(
                original.path.toUtf8(), QCryptographicHash::Md5).toHex().left(8));
        }
        m_previewPageCount = qMax(m_previewVariant->pageCount(),
                                  m_previewOriginal ? m_previewOriginal->pageCount() : 0);
        m_previewPage = qBound(0, wantedPage, qMax(0, m_previewPageCount - 1));
        m_previewWidth = 1400;
        m_previewCache.clear();
        renderPreview();
        emit pdfPreviewRequested();
    });
}

void Controller::closePreview()
{
    m_previewVariant.reset();
    m_previewOriginal.reset();
    m_previewCache.clear();
    m_previewUrl.clear();
    m_previewOriginalUrl.clear();
    m_previewPageCount = 0;
    m_previewComparing = false;
    emit previewChanged();
}

void Controller::setPreviewPage(int page)
{
    const int bounded = qBound(0, page, qMax(0, m_previewPageCount - 1));
    if (bounded == m_previewPage)
        return;
    m_previewPage = bounded;
    renderPreview();
}

void Controller::stepPreviewPage(int delta)
{
    setPreviewPage(m_previewPage + delta);
}

void Controller::stepPreviewZoom(int direction)
{
    const int width = qRound(m_previewWidth * (direction > 0 ? 1.25 : 0.8));
    const int clamped = qBound(minimumPreviewWidth, width, maximumPreviewWidth);
    if (clamped == m_previewWidth)
        return;
    m_previewWidth = clamped;
    renderPreview();
}

void Controller::renderPreview()
{
    if (!m_session || !m_previewVariant)
        return;
    const auto render = [this](QPdfDocument &document, const QString &label) -> QString {
        if (document.status() != QPdfDocument::Status::Ready || document.pageCount() <= 0)
            return {};
        const int page = qBound(0, m_previewPage, document.pageCount() - 1);
        const QSizeF points = document.pagePointSize(page);
        if (!points.isValid() || points.width() < 1)
            return {};
        const QString key = label + u'-' + QString::number(page) + u'-' + QString::number(m_previewWidth);
        if (const QString cached = m_previewCache.value(key); !cached.isEmpty())
            return cached;
        const qreal scale = m_previewWidth / points.width();
        const QSize size(qMax(1, qRound(points.width() * scale)), qMax(1, qRound(points.height() * scale)));
        const QImage image = document.render(page, size);
        if (image.isNull())
            return {};
        const QString directory = QDir(m_session->directory).filePath(QStringLiteral("preview"));
        if (!privateDirectory(directory))
            return {};
        const QString path = QDir(directory).filePath(key + QStringLiteral(".png"));
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly) || !image.save(&file, "PNG") || !file.commit())
            return {};
        m_previewCache.insert(key, path);
        return path;
    };

    m_previewUrl = render(*m_previewVariant, m_previewVariantKey);
    if (m_previewOriginal && !m_previewOriginalKey.isEmpty())
        m_previewOriginalUrl = render(*m_previewOriginal, m_previewOriginalKey);
    else
        m_previewOriginalUrl.clear();
    emit previewChanged();
}
}
