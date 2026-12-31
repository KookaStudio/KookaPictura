#include "save_format_options.h"

#include <QtCore/QHash>
#include <QtCore/QJsonValue>
#include <QtCore/QtGlobal>

namespace pictura {

const QVector<SaveFormatRow>& saveFormatRows()
{
    static const QVector<SaveFormatRow> rows = [] {
        const QHash<QString, const char*> labels{
            {QStringLiteral("avif"), QT_TRANSLATE_NOOP("PicturaFiles", "AVIF")},
            {QStringLiteral("bmp"), QT_TRANSLATE_NOOP("PicturaFiles", "BMP")},
            {QStringLiteral("cineon"), QT_TRANSLATE_NOOP("PicturaFiles", "Cineon")},
            {QStringLiteral("dcs"), QT_TRANSLATE_NOOP("PicturaFiles", "Photoshop DCS")},
            {QStringLiteral("eps"), QT_TRANSLATE_NOOP("PicturaFiles", "Photoshop EPS")},
            {QStringLiteral("exr"), QT_TRANSLATE_NOOP("PicturaFiles", "OpenEXR")},
            {QStringLiteral("gif"), QT_TRANSLATE_NOOP("PicturaFiles", "CompuServe GIF")},
            {QStringLiteral("iff"), QT_TRANSLATE_NOOP("PicturaFiles", "IFF")},
            {QStringLiteral("j2k"), QT_TRANSLATE_NOOP("PicturaFiles", "JPEG 2000 Codestream")},
            {QStringLiteral("jp2"), QT_TRANSLATE_NOOP("PicturaFiles", "JPEG 2000")},
            {QStringLiteral("jpeg"), QT_TRANSLATE_NOOP("PicturaFiles", "JPEG")},
            {QStringLiteral("pcx"), QT_TRANSLATE_NOOP("PicturaFiles", "PCX")},
            {QStringLiteral("pdf"), QT_TRANSLATE_NOOP("PicturaFiles", "Photoshop PDF")},
            {QStringLiteral("pict"), QT_TRANSLATE_NOOP("PicturaFiles", "PICT File")},
            {QStringLiteral("png"), QT_TRANSLATE_NOOP("PicturaFiles", "PNG")},
            {QStringLiteral("psb"), QT_TRANSLATE_NOOP("PicturaFiles", "Photoshop Large Format")},
            {QStringLiteral("psd"), QT_TRANSLATE_NOOP("PicturaFiles", "Photoshop")},
            {QStringLiteral("raw"), QT_TRANSLATE_NOOP("PicturaFiles", "Photoshop Raw")},
            {QStringLiteral("tga"), QT_TRANSLATE_NOOP("PicturaFiles", "Targa")},
            {QStringLiteral("tiff"), QT_TRANSLATE_NOOP("PicturaFiles", "TIFF")},
            {QStringLiteral("webp"), QT_TRANSLATE_NOOP("PicturaFiles", "WebP")},
        };
        QVector<SaveFormatRow> result;
        const int count = save_format_count();
        result.reserve(count);
        for (int id = 0; id < count; ++id) {
            const QString name = save_format_name(id);
            const QString suffix = save_format_canonical(id);
            QString aliases = save_format_aliases(id);
            // DCS shares the EPS filter pattern but has no suffix alias of its own.
            if (aliases.isEmpty()) {
                aliases = suffix.mid(1);
            }
            const QString pattern = QStringLiteral(" (*.%1)").arg(
                aliases.toUpper().replace(QLatin1Char(' '), QStringLiteral(" *.")));
            result.append(SaveFormatRow{id, static_cast<SaveFormatKind>(save_format_code(id)),
                                        name, labels.value(name, ""), pattern, suffix});
        }
        return result;
    }();
    return rows;
}

int saveFormatIdForSuffix(const QString& suffix)
{
    const QByteArray utf8 = suffix.toUtf8();
    return pictura::save_format_id_for_suffix(
        ::rust::Str(utf8.constData(), static_cast<size_t>(utf8.size())));
}

int saveFormatIdForSourceName(const QString& name)
{
    const QByteArray utf8 = name.toUtf8();
    return pictura::save_format_id_for_source_name(
        ::rust::Str(utf8.constData(), static_cast<size_t>(utf8.size())));
}

int saveFormatIdForKind(SaveFormatKind kind)
{
    if (kind == SaveFormatKind::None) {
        return -1;
    }
    for (const SaveFormatRow& row : saveFormatRows()) {
        if (row.kind == kind) {
            return row.id;
        }
    }
    return -1;
}

int saveFormatFilterIndexForId(int id)
{
    const QVector<SaveFormatRow>& rows = saveFormatRows();
    for (int i = 0; i < rows.size(); ++i) {
        if (rows.at(i).id == id) {
            return i;
        }
    }
    return -1;
}

quint32 saveFormatFlags(int id) { return pictura::save_format_flags(id); }

bool saveFormatHasFlag(int id, quint32 flag)
{
    return id >= 0 && (saveFormatFlags(id) & flag) != 0;
}

bool saveFormatIsNativeSuffix(const QString& suffix)
{
    return saveFormatHasFlag(saveFormatIdForSuffix(suffix), kSaveFormatNative);
}

bool saveFormatKeepsLayers(const QString& suffix)
{
    return saveFormatHasFlag(saveFormatIdForSuffix(suffix), kSaveFormatKeepsLayers);
}

bool saveFormatOffersProfile(const QString& suffix)
{
    return saveFormatHasFlag(saveFormatIdForSuffix(suffix), kSaveFormatOffersProfile);
}

bool saveFormatIsRasterSuffix(const QString& suffix)
{
    return saveFormatHasFlag(saveFormatIdForSuffix(suffix), kSaveFormatRaster);
}

bool saveFormatIsPdfSuffix(const QString& suffix)
{
    return saveFormatHasFlag(saveFormatIdForSuffix(suffix), kSaveFormatPdf);
}

SaveFormatKind saveFormatKindForSuffix(const QString& suffix)
{
    const int index = saveFormatFilterIndexForId(saveFormatIdForSuffix(suffix));
    return index < 0 ? SaveFormatKind::None : saveFormatRows().at(index).kind;
}

SaveFormatKind saveFormatKindForFilter(int filterIndex)
{
    const QVector<SaveFormatRow>& rows = saveFormatRows();
    return filterIndex >= 0 && filterIndex < rows.size() ? rows.at(filterIndex).kind
                                                         : SaveFormatKind::None;
}

QString saveFormatKey(SaveFormatKind kind)
{
    if (kind == SaveFormatKind::None) {
        return QString();
    }
    for (const SaveFormatRow& row : saveFormatRows()) {
        if (row.kind == kind) {
            return row.name;
        }
    }
    return QString();
}

QJsonObject saveFormatOptionsToJson(const SaveFormatOptions& fields)
{
    const auto options = normalize_save_options(fields);
    QJsonObject jpeg;
    jpeg.insert(QStringLiteral("quality"), options.jpegQuality);
    jpeg.insert(QStringLiteral("format"), options.jpegFormat);
    jpeg.insert(QStringLiteral("scans"), options.jpegScans);
    jpeg.insert(QStringLiteral("matte"), options.jpegMatte);
    jpeg.insert(QStringLiteral("preview"), options.jpegPreview);

    QJsonObject png;
    png.insert(QStringLiteral("compression"), options.pngCompression);
    png.insert(QStringLiteral("interlace"), options.pngInterlace);

    QJsonObject bmp;
    bmp.insert(QStringLiteral("format"), options.bmpFormat);
    bmp.insert(QStringLiteral("depth"), options.bmpDepth);
    bmp.insert(QStringLiteral("rle"), options.bmpRle);
    bmp.insert(QStringLiteral("flip"), options.bmpFlip);
    bmp.insert(QStringLiteral("advanced"), options.bmpAdvanced);

    QJsonObject tiff;
    // Version 2 uses the engine codes (0 None, 1 RLE, 2 LZW, 3 ZIP, 4 JPEG).
    // Version 1 was Qt's enum (0 None, 1 LZW, 5 JPEG).
    tiff.insert(QStringLiteral("version"), 2);
    tiff.insert(QStringLiteral("compression"), options.tiffCompression);
    tiff.insert(QStringLiteral("jpegQuality"), options.tiffJpegQuality);
    tiff.insert(QStringLiteral("pixelOrder"), options.tiffPixelOrder);
    tiff.insert(QStringLiteral("byteOrder"), options.tiffByteOrder);
    tiff.insert(QStringLiteral("layerCompression"), options.tiffLayerCompression);
    tiff.insert(QStringLiteral("pyramid"), options.tiffPyramid);
    tiff.insert(QStringLiteral("transparency"), options.tiffTransparency);

    QJsonObject gif;
    gif.insert(QStringLiteral("rowOrder"), options.gifRowOrder);
    gif.insert(QStringLiteral("palette"), options.gifPalette);
    gif.insert(QStringLiteral("colors"), options.gifColors);
    gif.insert(QStringLiteral("dither"), options.gifDither);
    gif.insert(QStringLiteral("amount"), options.gifAmount);

    QJsonObject eps;
    eps.insert(QStringLiteral("preview"), options.epsPreview);
    eps.insert(QStringLiteral("encoding"), options.epsEncoding);
    eps.insert(QStringLiteral("jpegQuality"), options.epsJpegQuality);
    eps.insert(QStringLiteral("halftone"), options.epsHalftone);
    eps.insert(QStringLiteral("transfer"), options.epsTransfer);
    eps.insert(QStringLiteral("transparentWhites"), options.epsTransparentWhites);
    eps.insert(QStringLiteral("psColorManagement"), options.epsPsColorManagement);
    eps.insert(QStringLiteral("vectorData"), options.epsVectorData);
    eps.insert(QStringLiteral("interpolation"), options.epsInterpolation);

    QJsonObject dcs;
    dcs.insert(QStringLiteral("version"), options.dcsVersion);
    dcs.insert(QStringLiteral("preview"), options.dcsPreview);

    QJsonObject raw;
    raw.insert(QStringLiteral("header"), options.rawHeader);
    raw.insert(QStringLiteral("interleave"), options.rawInterleave);

    QJsonObject tga;
    tga.insert(QStringLiteral("depth"), options.tgaDepth);
    tga.insert(QStringLiteral("rle"), options.tgaRle);

    QJsonObject cineon;
    cineon.insert(QStringLiteral("bits"), options.cineonBits);

    QJsonObject pict;
    pict.insert(QStringLiteral("resolution"), options.pictResolution);
    pict.insert(QStringLiteral("compression"), options.pictCompression);

    const auto& j2k = options.jpeg2000;
    const QJsonObject jpeg2000{
        {QStringLiteral("lossless"), j2k.lossless},
        {QStringLiteral("quality"), j2k.quality},
        {QStringLiteral("targetKiB"), j2k.targetKiB},
        {QStringLiteral("wavelet"), j2k.wavelet},
        {QStringLiteral("tileSize"), j2k.tileSize},
        {QStringLiteral("progression"), j2k.progression},
        {QStringLiteral("xmp"), j2k.xmp},
        {QStringLiteral("exif"), j2k.exif},
        {QStringLiteral("transparency"), j2k.transparency},
    };
    QJsonObject root;
    root.insert(QStringLiteral("jpeg"), jpeg);
    root.insert(QStringLiteral("jpeg2000"), jpeg2000);
    root.insert(QStringLiteral("png"), png);
    root.insert(QStringLiteral("bmp"), bmp);
    root.insert(QStringLiteral("tiff"), tiff);
    root.insert(QStringLiteral("gif"), gif);
    root.insert(QStringLiteral("eps"), eps);
    root.insert(QStringLiteral("dcs"), dcs);
    root.insert(QStringLiteral("raw"), raw);
    root.insert(QStringLiteral("tga"), tga);
    root.insert(QStringLiteral("cineon"), cineon);
    root.insert(QStringLiteral("pict"), pict);
    root.insert(QStringLiteral("avif"), QJsonObject{
                                            {QStringLiteral("quality"), options.avifQuality},
                                            {QStringLiteral("speed"), options.avifSpeed},
                                            {QStringLiteral("lossless"), options.avifLossless},
                                            {QStringLiteral("chroma444"), options.avifChroma444},
                                        });
    root.insert(QStringLiteral("exr"), QJsonObject{
                                           {QStringLiteral("half"), options.exrHalf},
                                           {QStringLiteral("compression"), options.exrCompression},
                                       });
    return root;
}

SaveFormatOptions saveFormatOptionsFromJson(const QJsonObject& root)
{
    auto options = default_save_options();
    const QJsonObject jpeg = root.value(QStringLiteral("jpeg")).toObject();
    options.jpegQuality = jpeg.value(QStringLiteral("quality")).toInt(options.jpegQuality);
    options.jpegFormat = jpeg.value(QStringLiteral("format")).toInt(options.jpegFormat);
    options.jpegScans = jpeg.value(QStringLiteral("scans")).toInt(options.jpegScans);
    options.jpegMatte = jpeg.value(QStringLiteral("matte")).toInt(options.jpegMatte);
    options.jpegPreview = jpeg.value(QStringLiteral("preview")).toBool(options.jpegPreview);

    const QJsonObject j2k = root.value(QStringLiteral("jpeg2000")).toObject();
    auto& j = options.jpeg2000;
    j.lossless = j2k.value(QStringLiteral("lossless")).toBool(j.lossless);
    j.quality = j2k.value(QStringLiteral("quality")).toInt(j.quality);
    j.targetKiB = j2k.value(QStringLiteral("targetKiB")).toInt(j.targetKiB);
    j.wavelet = j2k.value(QStringLiteral("wavelet")).toInt(j.wavelet);
    j.tileSize = j2k.value(QStringLiteral("tileSize")).toInt(j.tileSize);
    j.progression = j2k.value(QStringLiteral("progression")).toInt(j.progression);
    j.xmp = j2k.value(QStringLiteral("xmp")).toBool(j.xmp);
    j.exif = j2k.value(QStringLiteral("exif")).toBool(j.exif);
    j.transparency = j2k.value(QStringLiteral("transparency")).toBool(j.transparency);

    const QJsonObject png = root.value(QStringLiteral("png")).toObject();
    options.pngCompression = png.value(QStringLiteral("compression")).toInt(options.pngCompression);
    options.pngInterlace = png.value(QStringLiteral("interlace")).toInt(options.pngInterlace);

    const QJsonObject bmp = root.value(QStringLiteral("bmp")).toObject();
    options.bmpFormat = bmp.value(QStringLiteral("format")).toInt(options.bmpFormat);
    options.bmpDepth = bmp.value(QStringLiteral("depth")).toInt(options.bmpDepth);
    options.bmpRle = bmp.value(QStringLiteral("rle")).toBool(options.bmpRle);
    options.bmpFlip = bmp.value(QStringLiteral("flip")).toBool(options.bmpFlip);
    options.bmpAdvanced = bmp.value(QStringLiteral("advanced")).toInt(options.bmpAdvanced);

    const QJsonObject tiff = root.value(QStringLiteral("tiff")).toObject();
    int tiffCompression = tiff.value(QStringLiteral("compression")).toInt(options.tiffCompression);
    if (tiff.value(QStringLiteral("version")).toInt(1) < 2) {
        // An older session stored Qt's compression ids. 1 was LZW and 5 JPEG;
        // map them before the engine ids took over. 0 was and is None.
        tiffCompression = tiffCompression == 1 ? 2 : (tiffCompression == 5 ? 4 : tiffCompression);
    }
    options.tiffCompression = tiffCompression;
    options.tiffJpegQuality = tiff.value(QStringLiteral("jpegQuality")).toInt(options.tiffJpegQuality);
    options.tiffPixelOrder = tiff.value(QStringLiteral("pixelOrder")).toInt(options.tiffPixelOrder);
    options.tiffByteOrder = tiff.value(QStringLiteral("byteOrder")).toInt(options.tiffByteOrder);
    options.tiffLayerCompression = tiff.value(QStringLiteral("layerCompression")).toInt(options.tiffLayerCompression);
    options.tiffPyramid = tiff.value(QStringLiteral("pyramid")).toBool(options.tiffPyramid);
    options.tiffTransparency = tiff.value(QStringLiteral("transparency")).toBool(options.tiffTransparency);

    const QJsonObject gif = root.value(QStringLiteral("gif")).toObject();
    options.gifRowOrder = gif.value(QStringLiteral("rowOrder")).toInt(options.gifRowOrder);
    options.gifPalette = gif.value(QStringLiteral("palette")).toInt(options.gifPalette);
    options.gifColors = gif.value(QStringLiteral("colors")).toInt(options.gifColors);
    options.gifDither = gif.value(QStringLiteral("dither")).toInt(options.gifDither);
    options.gifAmount = gif.value(QStringLiteral("amount")).toInt(options.gifAmount);

    const QJsonObject eps = root.value(QStringLiteral("eps")).toObject();
    options.epsPreview = eps.value(QStringLiteral("preview")).toInt(options.epsPreview);
    options.epsEncoding = eps.value(QStringLiteral("encoding")).toInt(options.epsEncoding);
    options.epsJpegQuality = eps.value(QStringLiteral("jpegQuality")).toInt(options.epsJpegQuality);
    options.epsHalftone = eps.value(QStringLiteral("halftone")).toBool(options.epsHalftone);
    options.epsTransfer = eps.value(QStringLiteral("transfer")).toBool(options.epsTransfer);
    options.epsTransparentWhites = eps.value(QStringLiteral("transparentWhites")).toBool(options.epsTransparentWhites);
    options.epsPsColorManagement = eps.value(QStringLiteral("psColorManagement")).toBool(options.epsPsColorManagement);
    options.epsVectorData = eps.value(QStringLiteral("vectorData")).toBool(options.epsVectorData);
    options.epsInterpolation = eps.value(QStringLiteral("interpolation")).toBool(options.epsInterpolation);

    const QJsonObject dcs = root.value(QStringLiteral("dcs")).toObject();
    options.dcsVersion = dcs.value(QStringLiteral("version")).toInt(options.dcsVersion);
    options.dcsPreview = dcs.value(QStringLiteral("preview")).toInt(options.dcsPreview);

    const QJsonObject raw = root.value(QStringLiteral("raw")).toObject();
    options.rawHeader = raw.value(QStringLiteral("header")).toInt(options.rawHeader);
    options.rawInterleave = raw.value(QStringLiteral("interleave")).toInt(options.rawInterleave);

    const QJsonObject tga = root.value(QStringLiteral("tga")).toObject();
    options.tgaDepth = tga.value(QStringLiteral("depth")).toInt(options.tgaDepth);
    options.tgaRle = tga.value(QStringLiteral("rle")).toBool(options.tgaRle);

    const QJsonObject cineon = root.value(QStringLiteral("cineon")).toObject();
    options.cineonBits = cineon.value(QStringLiteral("bits")).toInt(options.cineonBits);

    const QJsonObject pict = root.value(QStringLiteral("pict")).toObject();
    options.pictResolution = pict.value(QStringLiteral("resolution")).toInt(options.pictResolution);
    options.pictCompression = pict.value(QStringLiteral("compression")).toInt(options.pictCompression);

    const QJsonObject avif = root.value(QStringLiteral("avif")).toObject();
    options.avifQuality = avif.value(QStringLiteral("quality")).toInt(options.avifQuality);
    options.avifSpeed = avif.value(QStringLiteral("speed")).toInt(options.avifSpeed);
    options.avifLossless = avif.value(QStringLiteral("lossless")).toBool(options.avifLossless);
    options.avifChroma444 = avif.value(QStringLiteral("chroma444")).toBool(options.avifChroma444);

    const QJsonObject exr = root.value(QStringLiteral("exr")).toObject();
    options.exrHalf = exr.value(QStringLiteral("half")).toBool(options.exrHalf);
    options.exrCompression = exr.value(QStringLiteral("compression")).toInt(options.exrCompression);
    return normalize_save_options(options);
}

int jpegQualityPercent(int quality)
{
    return save_jpeg_quality_percent(quality);
}

} // namespace pictura
