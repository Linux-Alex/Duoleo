#pragma once

#include "document/document.h"
#include "pdf/pdf.h"

#include <QAbstractListModel>
#include <QSet>

namespace dupleo {

class PageModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum Role {
        LabelRole = Qt::UserRole + 1,
        SideRole,
        BlankRole,
        SuspectedRole,
        ConfirmedRole,
        SelectedRole,
        ThumbnailRole,
        PreviewRole,
    };

    explicit PageModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return int(m_pages.size()); }
    const Pages &pages() const { return m_pages; }
    const QString &directory() const { return m_directory; }
    bool landscape() const { return m_landscape; }

    void setDocument(const QString &directory, bool landscape);
    void setPages(const Pages &pages);
    void append(const Page &page);
    void replaceRow(int row, const Page &page);

    void setSelected(int row, bool selected);
    void clearSelection();
    void selectRange(int first, int last);
    void selectAll();
    QList<int> selected() const;

signals:
    void countChanged();

private:
    QString m_directory;
    bool m_landscape = true;
    Pages m_pages;
    QSet<int> m_selected;
};

class VariantModel : public QAbstractListModel {
    Q_OBJECT

public:
    enum Role {
        NameRole = Qt::UserRole + 1,
        ResolutionRole,
        SizeRole,
        ReductionRole,
        BytesRole,
        TargetRole,
        AchievedRole,
        ErrorRole,
    };

    explicit VariantModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    const QList<Variant> &variants() const { return m_variants; }
    void setVariants(const QList<Variant> &variants);
    void replace(int row, const Variant &variant);

signals:
    void variantsChanged();

private:
    QList<Variant> m_variants;
};

QString pageLabel(const Page &page, int index);
}
