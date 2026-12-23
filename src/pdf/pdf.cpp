#include "pdf/pdf.h"
#include "session/session.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QImageReader>
#include <QJsonDocument>
#include <QPainter>
#include <QPdfDocument>
#include <QSaveFile>
#include <QStorageInfo>
#include <QTemporaryFile>
#include <tiffio.h>
#include <zlib.h>

namespace dupleo {
namespace {

QByteArray real(qreal value) { return QByteArray::number(value, 'f', 4); }
QByteArray integer(qint64 value) { return QByteArray::number(value); }

class PdfWriter {
public:
    PdfWriter(QIODevice &device, qsizetype pages) : file(device), offsets(3 + 3 * pages) {}
    void object(int id, const QByteArray &value)
    {
        offsets[id] = file.pos();
        write(integer(id) + " 0 obj\n" + value + "\nendobj\n");
    }
    void stream(int id, const QByteArray &dict, const QByteArray &data)
    {
        offsets[id] = file.pos();
        write(integer(id) + " 0 obj\n<< " + dict + " /Length " + integer(data.size()) + " >>\nstream\n");
        write(data);
        write("\nendstream\nendobj\n");
    }
    void write(const QByteArray &data)
    {
        if (ok)
            ok = file.write(data) == data.size();
    }
    bool finish()
    {
        const qint64 start = file.pos();
        if (start >= 10000000000LL)
            return false;
        write("xref\n0 " + integer(offsets.size()) + "\n0000000000 65535 f \n");
        for (qsizetype i = 1; i < offsets.size(); ++i)
            write(integer(offsets[i]).rightJustified(10, '0') + " 00000 n \n");
        write("trailer\n<< /Size " + integer(offsets.size()) + " /Root 1 0 R >>\nstartxref\n" +
              integer(start) + "\n%%EOF\n");
        return ok;
    }
    bool ok = true;

private:
    QIODevice &file;
    QList<qint64> offsets;
};

QByteArray group4(const QImage &mono, const QString &directory)
{
    QTemporaryFile file(QDir(directory).filePath(".fax-XXXXXX"));
    if (!file.open())
        return {};
    const QByteArray encodedPath = QFile::encodeName(file.fileName());
    file.close();
    const auto close = [](TIFF *tiff) { TIFFClose(tiff); };
    std::unique_ptr<TIFF, decltype(close)> tiff(TIFFOpen(encodedPath, "w"), close);
    if (!tiff)
        return {};
    TIFFSetField(tiff.get(), TIFFTAG_IMAGEWIDTH, mono.width());
    TIFFSetField(tiff.get(), TIFFTAG_IMAGELENGTH, mono.height());
    TIFFSetField(tiff.get(), TIFFTAG_SAMPLESPERPIXEL, 1);
    TIFFSetField(tiff.get(), TIFFTAG_BITSPERSAMPLE, 1);
    TIFFSetField(tiff.get(), TIFFTAG_ROWSPERSTRIP, mono.height());
    TIFFSetField(tiff.get(), TIFFTAG_PHOTOMETRIC, PHOTOMETRIC_MINISWHITE);
    TIFFSetField(tiff.get(), TIFFTAG_COMPRESSION, COMPRESSION_CCITTFAX4);
    QByteArray scanline((mono.width() + 7) / 8, char(0));
    const bool whiteAtZero = qGray(mono.color(0)) > qGray(mono.color(1));
    for (int y = 0; y < mono.height(); ++y) {
        const uchar *input = mono.constScanLine(y);
        for (qsizetype b = 0; b < scanline.size(); ++b)
            scanline[b] = whiteAtZero ? char(input[b]) : char(~input[b]);
        if (TIFFWriteScanline(tiff.get(), scanline.data(), y, 0) < 0)
            return {};
    }
    tiff.reset();
    tiff.reset(TIFFOpen(encodedPath, "r"));
    if (!tiff)
        return {};
    const auto size = TIFFRawStripSize(tiff.get(), 0);
    if (size <= 0)
        return {};
    QByteArray data(size, Qt::Uninitialized);
    const auto actual = TIFFReadRawStrip(tiff.get(), 0, data.data(), data.size());
    if (actual <= 0)
        return {};
    data.resize(actual);
    return data;
}

QByteArray deflateRows(const QImage &image, int components, int bits, const Cancel &cancel)
{
    z_stream stream{};
    if (deflateInit(&stream, Z_BEST_SPEED) != Z_OK)
        return {};
    const qsizetype stride = (qsizetype(image.width()) * components * bits + 7) / 8;
    QByteArray row(stride + 1, Qt::Uninitialized);
    QByteArray output;
    unsigned char chunk[65536];
    for (int y = 0; y <= image.height(); ++y) {
        if (*cancel) {
            deflateEnd(&stream);
            return {};
        }
        const bool last = y == image.height();
        if (!last) {
            const uchar *line = image.constScanLine(y);
            const uchar *above = y ? image.constScanLine(y - 1) : nullptr;
            row[0] = 2;  // PNG Up
            for (qsizetype i = 0; i < stride; ++i)
                row[i + 1] = char(line[i] - (above ? above[i] : 0));
        }
        stream.next_in = reinterpret_cast<Bytef *>(row.data());
        stream.avail_in = last ? 0 : row.size();
        do {
            stream.next_out = chunk;
            stream.avail_out = sizeof chunk;
            if (deflate(&stream, last ? Z_FINISH : Z_NO_FLUSH) == Z_STREAM_ERROR) {
                deflateEnd(&stream);
                return {};
            }
            output.append(reinterpret_cast<const char *>(chunk), sizeof chunk - stream.avail_out);
        } while (stream.avail_out == 0);
    }
    deflateEnd(&stream);
    return output;
}

struct EmbeddedImage {
    QByteArray dictionary, data;
};

EmbeddedImage encode(QImage image, const Profile &profile, const QString &directory, const Cancel &cancel)
{
    if (image.hasAlphaChannel() && image.depth() > 1) {
        QImage opaque(image.size(), QImage::Format_RGB32);
        opaque.fill(Qt::white);
        QPainter painter(&opaque);
        painter.drawImage(0, 0, image);
        painter.end();
        image = opaque;
    }
    const bool mono = profile.colour == Colour::Mono || profile.codec == Codec::Group4 ||
        (image.depth() == 1 && image.isGrayscale() && profile.colour == Colour::Preserve &&
         profile.codec == Codec::Lossless);
    const bool gray = mono || profile.colour == Colour::Gray || image.format() == QImage::Format_Grayscale8 ||
        image.format() == QImage::Format_Grayscale16;
    const int bits = mono ? 1 : 8;
    image = image.convertToFormat(mono ? QImage::Format_Mono : gray ? QImage::Format_Grayscale8 : QImage::Format_RGB888,
                                  Qt::ThresholdDither);
    if (image.isNull())
        return {};
    const int components = gray ? 1 : 3;
    QByteArray dictionary = "/Type /XObject /Subtype /Image /Width " + integer(image.width()) +
        " /Height " + integer(image.height()) + " /BitsPerComponent " + integer(bits) +
        (gray ? " /ColorSpace /DeviceGray" : " /ColorSpace /DeviceRGB");
    QByteArray bytes;
    if (profile.codec == Codec::Group4) {
        dictionary += " /Filter /CCITTFaxDecode /DecodeParms << /K -1 /BlackIs1 true /Columns " +
            integer(image.width()) + " /Rows " + integer(image.height()) + " >> /Decode [1 0]";
        bytes = group4(image, directory);
    } else if (profile.codec == Codec::Jpeg && !mono) {
        dictionary += " /Filter /DCTDecode";
        QBuffer buffer(&bytes);
        if (!buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, "JPEG", profile.quality))
            bytes.clear();
    } else {
        dictionary += " /Filter /FlateDecode /DecodeParms << /Predictor 12 /Columns " + integer(image.width()) +
            " /Colors " + integer(components) + " /BitsPerComponent " + integer(bits) + " >>";
        if (mono && qGray(image.color(0)) > qGray(image.color(1)))
            dictionary += " /Decode [1 0]";
        bytes = deflateRows(image, components, bits, cancel);
    }
    return {dictionary, bytes};
}

Variant generate(const PdfJob &job, const Profile &profile, const QString &path,
                 const Cancel &cancel, const Progress &progress)
{
    Variant result;
    result.profile = profile;
    const auto fail = [&](const QString &message) {
        result.error = *cancel ? QString{} : message;
        return result;
    };
    if (job.pages.isEmpty())
        return fail(QCoreApplication::translate("Pdf", "Add pages before creating a PDF."));
    QSaveFile output(path);
    if (!output.open(QIODevice::WriteOnly))
        return fail(output.errorString());
    const QSizeF paper = job.landscape ? QSizeF(297, 210) : QSizeF(210, 297);
    const QSizeF points = paper * (72.0 / 25.4);
    const QByteArray box = "[0 0 " + real(points.width()) + " " + real(points.height()) + "]";
    PdfWriter pdf(output, job.pages.size());
    pdf.write("%PDF-1.4\n%\xE2\xE3\xCF\xD3\n");
    pdf.object(1, "<< /Type /Catalog /Pages 2 0 R >>");
    QByteArray kids;
    for (int i = 0; i < job.pages.size(); ++i)
        kids += integer(i * 3 + 3) + " 0 R ";
    pdf.object(2, "<< /Type /Pages /Count " + integer(job.pages.size()) + " /Kids [" + kids + "] >>");

    for (int i = 0; i < job.pages.size(); ++i) {
        if (*cancel)
            return result;
        const int base = i * 3 + 3;
        const Page &page = job.pages[i];
        QByteArray resources = "<< >>";
        QByteArray command;
        if (!page.file.isEmpty()) {
            QImage image = pageImage(job.sources, page, job.landscape);
            if (image.isNull())
                return fail(QCoreApplication::translate("Pdf", "Page %1 could not be read from the session.").arg(i + 1));
            const QRectF fit = fitImage(image.size(), points);
            if (profile.dpi > 0) {
                const QSize limit(qMax(1, int(fit.width() * profile.dpi / 72)),
                                  qMax(1, int(fit.height() * profile.dpi / 72)));
                if (image.width() > limit.width() || image.height() > limit.height())
                    image = image.scaled(limit, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            }
            result.effectiveDpi = qMax(result.effectiveDpi, qRound(qMin(image.width() * 72 / fit.width(),
                                                                    image.height() * 72 / fit.height())));
            const auto payload = encode(image, profile, job.cache, cancel);
            if (payload.data.isEmpty())
                return fail(QCoreApplication::translate("Pdf", "Could not encode page %1. Check available disk space.").arg(i + 1));
            pdf.stream(base + 2, payload.dictionary, payload.data);
            resources = "<< /XObject << /Im " + integer(base + 2) + " 0 R >> >>";
            command = "q " + real(fit.width()) + " 0 0 " + real(fit.height()) + " " + real(fit.x()) + " " +
                real(points.height() - fit.bottom()) + " cm /Im Do Q\n";
        } else {
            pdf.object(base + 2, "null");
        }
        pdf.stream(base + 1, {}, command);
        pdf.object(base, "<< /Type /Page /Parent 2 0 R /MediaBox " + box + " /Resources " + resources +
                         " /Contents " + integer(base + 1) + " 0 R >>");
        if (!pdf.ok)
            return fail(output.errorString());
        if (progress)
            progress(i + 1, job.pages.size());
    }
    if (*cancel)
        return result;
    if (!pdf.finish() || !output.commit())
        return fail(QCoreApplication::translate("Pdf", "Cannot finish writing the PDF. Check available disk space."));
    result.path = path;
    result.bytes = QFileInfo(path).size();
    return result;
}

void storeDpi(const QString &path, int dpi)
{
    QSaveFile file(path + ".dpi");
    if (file.open(QIODevice::WriteOnly) && file.write(integer(dpi)) > 0)
        file.commit();
}
}

QString Profile::key() const
{
    return QStringLiteral("%1-%2-%3-%4").arg(dpi).arg(quality).arg(int(colour)).arg(int(codec));
}

QList<Profile> profiles()
{
    return {{QStringLiteral("Original"), 0, 100, Colour::Preserve, Codec::Lossless},
            {QStringLiteral("High quality"), 250, 90, Colour::Preserve, Codec::Jpeg},
            {QStringLiteral("Balanced"), 200, 78, Colour::Preserve, Codec::Jpeg},
            {QStringLiteral("Email"), 150, 66, Colour::Preserve, Codec::Jpeg},
            {QStringLiteral("Small file"), 120, 53, Colour::Preserve, Codec::Jpeg},
            {QStringLiteral("Maximum compression"), 96, 38, Colour::Preserve, Codec::Jpeg}};
}

Variant generatePdf(const PdfJob &job, const Profile &profile, const Cancel &cancel, const Progress &progress)
{
    const QString path = QDir(job.cache).filePath(profile.key() + ".pdf");
    if (!*cancel && QFileInfo(path).size() > 0) {
        QFile metadata(path + ".dpi");
        const int dpi = metadata.open(QIODevice::ReadOnly) ? metadata.readAll().toInt() : 0;
        return {path, QFileInfo(path).size(), dpi, profile};
    }
    if (!privateDirectory(job.cache))
        return {{}, 0, 0, profile, 0, false, QCoreApplication::translate("Pdf", "Cannot create the compression workspace.")};
    auto result = generate(job, profile, path, cancel, progress);
    if (!result.path.isEmpty())
        storeDpi(path, result.effectiveDpi);
    return result;
}

namespace {
QString targetPath(const PdfJob &job, const Target &target)
{
    const QString key = QStringLiteral("target-%1-%2-%3-%4-%5")
        .arg(target.bytes).arg(target.minimumDpi).arg(target.minimumQuality).arg(target.gray).arg(target.mono);
    return QDir(job.cache).filePath(key + ".pdf");
}
}

Variant cachedTargetPdf(const PdfJob &job, const Target &target)
{
    const QString targetPdf = targetPath(job, target);
    QFile meta(targetPdf + ".json");
    if (meta.open(QIODevice::ReadOnly)) {
        const auto data = QJsonDocument::fromJson(meta.readAll()).object();
        const QString path = data["original"].toBool()
            ? QDir(job.cache).filePath(profiles().first().key() + ".pdf") : targetPdf;
        const qint64 size = QFileInfo(path).size();
        if (size > 0 && data.contains("quality")) {
            return {path, size, data["actualDpi"].toInt(),
                {QStringLiteral("Target size"), data["dpi"].toInt(), data["quality"].toInt(),
                 Colour(data["colour"].toInt()), Codec(data["codec"].toInt())}, target.bytes, size < target.bytes};
        }
    }
    const auto original = profiles().first();
    const QString originalPath = QDir(job.cache).filePath(original.key() + ".pdf");
    const qint64 size = QFileInfo(originalPath).size();
    QFile originalDpi(originalPath + ".dpi");
    if (size > 0 && size < target.bytes)
        return {originalPath, size, originalDpi.open(QIODevice::ReadOnly) ? originalDpi.readAll().toInt() : 0,
            original, target.bytes, true};
    return {};
}

Variant optimizePdf(const PdfJob &job, const Target &target, const Cancel &cancel, const Progress &progress)
{
    if (*cancel)
        return {};
    if (const auto cached = cachedTargetPdf(job, target); cached.bytes > 0)
        return cached;
    auto original = generatePdf(job, profiles().first(), cancel);
    original.target = target.bytes;
    original.achieved = original.bytes > 0 && original.bytes < target.bytes;
    if (*cancel || original.achieved || !original.error.isEmpty())
        return original;
    const QString targetPdf = targetPath(job, target);

    const int highest = qMax(target.minimumDpi, qMin(original.effectiveDpi, 300));
    const int middle = (highest + target.minimumDpi) / 2;
    QList<Profile> candidates;
    for (const int dpi : {highest, middle, target.minimumDpi}) {
        for (const int quality : {88, 65, target.minimumQuality}) {
            if (quality < target.minimumQuality || (dpi < highest && quality == 88))
                continue;
            const Profile p{QStringLiteral("Target size"), dpi, quality, Colour::Preserve, Codec::Jpeg};
            if (std::none_of(candidates.begin(), candidates.end(), [&](const Profile &c) { return c.key() == p.key(); }))
                candidates.append(p);
        }
    }
    if (target.gray)
        candidates << Profile{QStringLiteral("Target size"), middle, qMax(65, target.minimumQuality), Colour::Gray, Codec::Jpeg}
                   << Profile{QStringLiteral("Target size"), target.minimumDpi, target.minimumQuality, Colour::Gray, Codec::Jpeg};
    if (target.mono)
        candidates << Profile{QStringLiteral("Target size"), middle, 100, Colour::Mono, Codec::Group4}
                   << Profile{QStringLiteral("Target size"), target.minimumDpi, 100, Colour::Mono, Codec::Group4};

    QTemporaryFile scratch(QDir(job.cache).filePath(".target-XXXXXX"));
    if (!scratch.open()) {
        original.error = scratch.errorString();
        return original;
    }
    scratch.close();
    Variant best = original;
    for (int attempt = 0; attempt < candidates.size() && !*cancel; ++attempt) {
        auto trial = generate(job, candidates[attempt], scratch.fileName(), cancel, [&](int done, int total) {
            if (progress)
                progress(attempt * total + done, int(candidates.size()) * total);
        });
        if (!trial.error.isEmpty())
            return trial;
        if (trial.bytes > 0 && trial.bytes < best.bytes) {
            QFile::remove(targetPdf);
            if (!QFile::rename(scratch.fileName(), targetPdf)) {
                trial.error = QCoreApplication::translate("Pdf", "Could not keep the target-size PDF.");
                return trial;
            }
            best = trial;
            best.path = targetPdf;
        }
        if (best.bytes < target.bytes)
            break;
    }
    if (*cancel)
        return {};
    best.target = target.bytes;
    best.achieved = best.bytes < target.bytes;
    const QJsonObject data{{"actualDpi", best.effectiveDpi}, {"dpi", best.profile.dpi},
        {"quality", best.profile.quality}, {"colour", int(best.profile.colour)}, {"codec", int(best.profile.codec)},
        {"original", best.path == original.path}};
    QSaveFile file(targetPdf + ".json");
    const auto serialized = QJsonDocument(data).toJson();
    if (file.open(QIODevice::WriteOnly) && file.write(serialized) == serialized.size())
        file.commit();
    return best;
}
}
