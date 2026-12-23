#include "backend/documentmodel.h"

#include "backend/imageprovider.h"

#include <QCoreApplication>
#include <QLocale>

namespace dupleo {

namespace {
constexpr int thumbnailEdge = 220;
constexpr int previewEdge = 2600;
}

QString pageLabel(const Page &page, int index)
{
    const auto tr = [](const char *text) {
        return QCoreApplication::translate("PageModel", text);
    };
    QString label = QString::number(index + 1);
    if (page.side == "Front")
        label += QStringLiteral(" · ") + tr("Front");
    else if (page.side == "Back")
        label += QStringLiteral(" · ") + tr("Back");
    if (page.file.isEmpty())
        label += QStringLiteral(" · ") + tr("Blank");
    else if (page.confirmed)
        label += QStringLiteral(" · ") + tr("Confirmed blank");
    else if (page.suspected)
        label += QStringLiteral(" · ") + tr("Review blank");
    return label;
}

PageModel::PageModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

void PageModel::setDocument(const QString &directory, bool landscape)
{
    m_directory = directory;
    m_landscape = landscape;
}

void PageModel::setPages(const Pages &pages)
{
    beginResetModel();
    m_pages = pages;
    m_selected.clear();
    endResetModel();
    emit countChanged();
}

void PageModel::append(const Page &page)
{
    const int row = int(m_pages.size());
    beginInsertRows(QModelIndex(), row, row);
    m_pages.append(page);
    endInsertRows();
    emit countChanged();
}

void PageModel::replaceRow(int row, const Page &page)
{
    if (row < 0 || row >= m_pages.size())
        return;
    m_pages[row] = page;
    const QModelIndex changed = index(row);
    emit dataChanged(changed, changed);
}

int PageModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_pages.size());
}

QVariant PageModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_pages.size())
        return {};
    const Page &page = m_pages.at(index.row());
    switch (role) {
    case LabelRole:
        return pageLabel(page, index.row());
    case SideRole:
        return page.side;
    case BlankRole:
        return page.file.isEmpty();
    case SuspectedRole:
        return page.suspected;
    case ConfirmedRole:
        return page.confirmed;
    case SelectedRole:
        return m_selected.contains(index.row());
    case ThumbnailRole:
        return pageImageUrl(m_directory, page, m_landscape, thumbnailEdge);
    case PreviewRole:
        return pageImageUrl(m_directory, page, m_landscape, previewEdge);
    default:
        return {};
    }
}

QHash<int, QByteArray> PageModel::roleNames() const
{
    return {{LabelRole, "label"},
            {SideRole, "side"},
            {BlankRole, "blank"},
            {SuspectedRole, "suspected"},
            {ConfirmedRole, "confirmed"},
            {SelectedRole, "selected"},
            {ThumbnailRole, "thumbnail"},
            {PreviewRole, "preview"}};
}

void PageModel::setSelected(int row, bool selected)
{
    if (row < 0 || row >= m_pages.size())
        return;
    const bool changed = selected ? !m_selected.contains(row) : m_selected.contains(row);
    if (!changed)
        return;
    if (selected)
        m_selected.insert(row);
    else
        m_selected.remove(row);
    const QModelIndex entry = index(row);
    emit dataChanged(entry, entry, {SelectedRole});
}

void PageModel::clearSelection()
{
    if (m_selected.isEmpty())
        return;
    m_selected.clear();
    if (!m_pages.isEmpty())
        emit dataChanged(index(0), index(int(m_pages.size()) - 1), {SelectedRole});
}

void PageModel::selectRange(int first, int last)
{
    m_selected.clear();
    const int low = qMin(first, last);
    const int high = qMax(first, last);
    for (int row = low; row <= high; ++row)
        if (row >= 0 && row < m_pages.size())
            m_selected.insert(row);
    if (!m_pages.isEmpty())
        emit dataChanged(index(0), index(int(m_pages.size()) - 1), {SelectedRole});
}

void PageModel::selectAll()
{
    m_selected.clear();
    for (int row = 0; row < m_pages.size(); ++row)
        m_selected.insert(row);
    if (!m_pages.isEmpty())
        emit dataChanged(index(0), index(int(m_pages.size()) - 1), {SelectedRole});
}

QList<int> PageModel::selected() const
{
    QList<int> rows = m_selected.values();
    std::sort(rows.begin(), rows.end());
    return rows;
}

VariantModel::VariantModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

void VariantModel::setVariants(const QList<Variant> &variants)
{
    beginResetModel();
    m_variants = variants;
    endResetModel();
    emit variantsChanged();
}

void VariantModel::replace(int row, const Variant &variant)
{
    if (row < 0 || row >= m_variants.size())
        return;
    m_variants[row] = variant;
    const QModelIndex changed = index(row);
    emit dataChanged(changed, changed);
    // The reduction column of every row depends on the original size.
    if (row == 0 && m_variants.size() > 1)
        emit dataChanged(index(1), index(int(m_variants.size()) - 1), {ReductionRole});
    emit variantsChanged();
}

int VariantModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_variants.size());
}

QVariant VariantModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_variants.size())
        return {};
    const Variant &variant = m_variants.at(index.row());
    const qint64 original = m_variants.isEmpty() ? 0 : m_variants.first().bytes;
    switch (role) {
    case NameRole:
        return variant.profile.name;
    case ResolutionRole:
        if (variant.effectiveDpi)
            return QString::number(variant.effectiveDpi);
        if (variant.profile.dpi)
            return QCoreApplication::translate("VariantModel", "≤%1").arg(variant.profile.dpi);
        return QStringLiteral("—");
    case SizeRole:
        return variant.bytes > 0 ? formatSize(variant.bytes) : QStringLiteral("—");
    case ReductionRole:
        if (variant.bytes > 0 && original > 0)
            return QLocale().toString(100.0 - 100.0 * variant.bytes / original, 'f', 1) + u'%';
        return QStringLiteral("—");
    case BytesRole:
        return variant.bytes;
    case TargetRole:
        return variant.target;
    case AchievedRole:
        return variant.achieved;
    case ErrorRole:
        return variant.error;
    default:
        return {};
    }
}

QHash<int, QByteArray> VariantModel::roleNames() const
{
    return {{NameRole, "name"},
            {ResolutionRole, "resolution"},
            {SizeRole, "sizeText"},
            {ReductionRole, "reduction"},
            {BytesRole, "bytes"},
            {TargetRole, "target"}};
}
}
