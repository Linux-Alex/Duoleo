#pragma once

#include "pdf/pdf.h"

#include <QCoreApplication>
#include <QStringList>

namespace dupleo {

inline constexpr int customIndex = 6;
inline constexpr int targetIndex = 7;

inline const QStringList &variantSuffixes()
{
    static const QStringList suffixes{"original", "high", "balanced", "email",
                                      "small", "maximum", "custom", "target"};
    return suffixes;
}

inline QString outputBase(QString name)
{
    name.replace(u'/', u'_').replace(u'\\', u'_');
    if (name.endsWith(".pdf", Qt::CaseInsensitive))
        name.chop(4);
    return name.isEmpty() ? QStringLiteral("Dupleo") : name;
}

inline QString pdfSuffix(QString path)
{
    if (!path.endsWith(".pdf", Qt::CaseInsensitive))
        path += ".pdf";
    return path;
}

inline QString colorName(Colour value)
{
    switch (value) {
    case Colour::Preserve: return QCoreApplication::translate("Controller", "Source colours");
    case Colour::Gray: return QCoreApplication::translate("Controller", "Grayscale");
    case Colour::Mono: return QCoreApplication::translate("Controller", "Black and white");
    }
    return {};
}

inline QString codecName(Codec value)
{
    switch (value) {
    case Codec::Lossless: return QCoreApplication::translate("Controller", "Lossless Flate");
    case Codec::Jpeg: return QCoreApplication::translate("Controller", "JPEG");
    case Codec::Group4: return QCoreApplication::translate("Controller", "CCITT Group 4");
    }
    return {};
}
}
