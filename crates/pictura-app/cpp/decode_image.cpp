#include "decode_image.h"

#include "api/engine_bridge.h"

#include <QtCore/QBuffer>
#include <QtCore/QCryptographicHash>
#include <QtCore/QMap>
#include <QtCore/QXmlStreamReader>
#include <QtCore/QtEndian>
#include <cmath>
#include <QtGui/QImage>
#include <QtGui/QImageReader>

namespace {

// pictura_codec::ImageBudget::default(): 30 000 px a side and 2 GiB of RGBA.
// The engine re-checks the decoded size; these keep Qt from allocating past it
// first (#844 H9).
constexpr qint64 kMaxDimension = 30000;
constexpr qint64 kMaxAllocBytes = qint64(2) * 1024 * 1024 * 1024;

bool withinBudget(qint64 width, qint64 height, qint64 pixelBytes)
{
    return width > 0 && height > 0 && width <= kMaxDimension && height <= kMaxDimension
           && width * height * pixelBytes <= kMaxAllocBytes;
}

// No image of any format Qt or its plugins decode fits in fewer bytes; shorter
// input never reaches a plugin, some of which read their magic bytes past the
// end of the device (kimg_exr on an empty file, #1650).
constexpr qsizetype kMinImageBytes = 16;

} // namespace

QByteArray pictura::qtFormatForSignature(const QByteArray& head)
{
    // The same signatures as pictura_codec::probe's sniffer.
    if (head.startsWith("\x89PNG\r\n\x1a\n")) {
        return QByteArrayLiteral("png");
    }
    if (head.startsWith("\xff\xd8")) {
        return QByteArrayLiteral("jpeg");
    }
    if (head.startsWith("GIF87a") || head.startsWith("GIF89a")) {
        return QByteArrayLiteral("gif");
    }
    if (head.startsWith("BM")) {
        return QByteArrayLiteral("bmp");
    }
    if (head.startsWith(QByteArrayView("II\x2a\x00", 4))
        || head.startsWith(QByteArrayView("MM\x00\x2a", 4))) {
        return QByteArrayLiteral("tiff");
    }
    return {};
}

static ::rust::Vec<uint8_t> decodeRgba(::rust::Slice<const uint8_t> data, int32_t& width,
                                       int32_t& height, QImage::Format format)
{
    const int pixelBytes = format == QImage::Format_RGBA64 ? 8 : 4;
    width = 0;
    height = 0;
    if (data.size() < size_t(kMinImageBytes)) {
        return {};
    }
    // Qt's QImageReader refuses any allocation over its 256 MB default, which
    // would reject a 16000²-class raster (a 16507×16196 RGBA decode is ~1020 MB)
    // before the app's own budget sees it, so its limit is the import budget's
    // (in MB). Static and idempotent; read when the reader is constructed below.
    QImageReader::setAllocationLimit(static_cast<int>(kMaxAllocBytes / (1024 * 1024)));
    const QByteArray bytes = QByteArray::fromRawData(reinterpret_cast<const char*>(data.data()),
                                                     static_cast<qsizetype>(data.size()));
    QBuffer buffer;
    buffer.setData(bytes);
    if (!buffer.open(QIODevice::ReadOnly)) {
        return {};
    }
    QImageReader reader(&buffer);
    // A known signature consults only its own handler, never the content scan
    // over every installed plugin.
    const QByteArray pinned = pictura::qtFormatForSignature(bytes);
    if (!pinned.isEmpty()) {
        reader.setFormat(pinned);
        reader.setAutoDetectImageFormat(false);
    }
    // Refuse a declared size over budget before any plugin decodes pixels; a
    // container the engine's probe does not know reaches here unchecked.
    const QSize declared = reader.size();
    if (declared.isValid() && !withinBudget(declared.width(), declared.height(), pixelBytes)) {
        return {};
    }
    const QImage decoded = reader.read();
    // A truncated file can still yield a partial image (missing rows filled
    // transparent); reject the reader's error instead of installing it.
    if (decoded.isNull() || reader.error() != QImageReader::UnknownError
        || !withinBudget(decoded.width(), decoded.height(), pixelBytes)) {
        return {};
    }
    const QImage rgba = decoded.convertToFormat(format);
    if (rgba.isNull()) {
        return {};
    }
    width = rgba.width();
    height = rgba.height();
    const qsizetype stride = qsizetype(width) * pixelBytes;
    // A packed RGBA image is a single contiguous buffer, so hand the whole
    // frame to Rust in one copy instead of pushing a billion bytes one at a time.
    return ::copy_bytes(::rust::Slice<const uint8_t>(
        rgba.constBits(), static_cast<size_t>(stride) * static_cast<size_t>(height)));
}

::rust::Vec<uint8_t> decode_image_rgba(::rust::Slice<const uint8_t> data, int32_t& width,
                                       int32_t& height)
{
    return decodeRgba(data, width, height, QImage::Format_RGBA8888);
}

::rust::Vec<uint8_t> decode_image_rgba64(::rust::Slice<const uint8_t> data, int32_t& width,
                                         int32_t& height)
{
    return decodeRgba(data, width, height, QImage::Format_RGBA64);
}

namespace {

// Google GDepth uses the standard XMP packet for small maps and a linked
// extended packet for larger ones. Limit both the metadata and the decoded map.
constexpr qsizetype kDepthPacketLimit = 16 * 1024 * 1024;
constexpr qint64 kDepthPixelLimit = 32 * 1024 * 1024;

bool depthProperties(const QByteArray& packet, QMap<QString, QString>& properties)
{
    QXmlStreamReader xml(packet);
    const auto depth = QStringLiteral("http://ns.google.com/photos/1.0/depthmap/");
    const auto note = QStringLiteral("http://ns.adobe.com/xmp/note/");
    int nesting = 0;
    qsizetype fields = 0;
    const auto store = [&](QStringView key, QStringView value) {
        if (key.size() > 128)
            return false;
        if (key != u"Data" && key != u"Format" && key != u"Mime" && key != u"Near"
            && key != u"Far" && key != u"HasExtendedXMP")
            return true;
        if (value.size() > (key == u"Data" ? kDepthPacketLimit : 128)
            || properties.contains(key.toString()))
            return false;
        properties.insert(key.toString(), value.toString());
        return true;
    };
    while (!xml.atEnd()) {
        if (xml.readNext() == QXmlStreamReader::DTD)
            return false;
        if (xml.isEndElement())
            --nesting;
        if (!xml.isStartElement())
            continue;
        fields += 1 + xml.attributes().size() + xml.namespaceDeclarations().size();
        if (++nesting > 32 || fields > 4096)
            return false;
        for (const auto& attribute : xml.attributes()) {
            if (attribute.namespaceUri() != depth
                && !(attribute.namespaceUri() == note && attribute.name() == u"HasExtendedXMP"))
                continue;
            if (!store(attribute.name(), attribute.value()))
                return false;
        }
        if (xml.namespaceUri() == depth) {
            if (xml.name().size() > 128)
                return false;
            const auto key = xml.name().toString();
            const auto value = xml.readElementText().trimmed();
            --nesting;
            if (!store(key, value))
                return false;
        }
    }
    return !xml.hasError();
}

bool readDepthXmp(QByteArrayView jpeg, QMap<QString, QString>& properties)
{
    const auto main = QByteArrayLiteral("http://ns.adobe.com/xap/1.0/\0");
    const auto extension = QByteArrayLiteral("http://ns.adobe.com/xmp/extension/\0");
    QMap<quint32, QByteArrayView> pieces;
    QByteArray guid;
    quint32 length = 0;
    bool found = false;
    qsizetype total = 0;
    for (qsizetype i = 2; i + 4 <= jpeg.size() && i < kDepthPacketLimit + 1024 * 1024;) {
        if (quint8(jpeg[i++]) != 0xff)
            return false;
        const auto marker = quint8(jpeg[i]);
        if (marker == 0xff)
            continue;
        if (marker == 0xda || marker == 0xd9)
            break;
        ++i;
        const auto size = qFromBigEndian<quint16>(jpeg.data() + i);
        if (size < 2 || i + size > jpeg.size())
            return false;
        auto data = jpeg.sliced(i + 2, size - 2);
        i += size;
        if (marker != 0xe1)
            continue;
        if (data.startsWith(main)) {
            if (found || !depthProperties(data.sliced(main.size()).toByteArray(), properties))
                return false;
            found = true;
        } else if (data.startsWith(extension)) {
            data = data.sliced(extension.size());
            if (data.size() <= 40 || pieces.size() >= 512)
                return false;
            const auto id = data.first(32).toByteArray();
            const auto full = qFromBigEndian<quint32>(data.data() + 32);
            const auto offset = qFromBigEndian<quint32>(data.data() + 36);
            total += data.size() - 40;
            if (full > kDepthPacketLimit || total > full || pieces.contains(offset)
                || (!pieces.isEmpty() && (guid != id || length != full)))
                return false;
            guid = id;
            length = full;
            pieces.insert(offset, data.sliced(40));
        }
    }
    if (!found)
        return false;
    if (properties.contains("Data"))
        return true;
    if (!length || total != length || properties.value("HasExtendedXMP").toLatin1() != guid)
        return false;
    QByteArray packet;
    packet.reserve(length);
    for (auto it = pieces.cbegin(); it != pieces.cend(); ++it) {
        if (packet.size() != it.key())
            return false;
        packet.append(it.value().data(), it.value().size());
    }
    return QCryptographicHash::hash(packet, QCryptographicHash::Md5).toHex().toUpper() == guid
        && depthProperties(packet, properties);
}

} // namespace

::rust::Vec<uint8_t> decode_jpeg_depth(::rust::Slice<const uint8_t> data, uint32_t width,
                                       uint32_t height, uint8_t orientation)
{
    QMap<QString, QString> properties;
    if (!withinBudget(width, height, 1) || qint64(width) * height > kDepthPixelLimit
        || !readDepthXmp(QByteArrayView(reinterpret_cast<const char*>(data.data()),
                            static_cast<qsizetype>(data.size())), properties))
        return {};
    bool nearValid, farValid;
    const double closest = properties.value("Near").toDouble(&nearValid);
    const double farthest = properties.value("Far").toDouble(&farValid);
    const bool inverse = properties.value("Format") == "RangeInverse";
    if ((!inverse && properties.value("Format") != "RangeLinear")
        || !nearValid || !farValid || !std::isfinite(farthest) || !(closest >= 0)
        || !(farthest > closest) || (inverse && closest == 0))
        return {};
    const auto payload = QByteArray::fromBase64(properties.value("Data").toLatin1(),
                                                QByteArray::AbortOnBase64DecodingErrors);
    const auto format = pictura::qtFormatForSignature(payload);
    if (payload.size() < kMinImageBytes || (format != "png" && format != "jpeg")
        || properties.value("Mime") != QString::fromLatin1("image/" + format))
        return {};
    QBuffer buffer;
    buffer.setData(payload);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer, format);
    reader.setAutoDetectImageFormat(false);
    const auto size = reader.size();
    if (!withinBudget(size.width(), size.height(), 8)
        || qint64(size.width()) * size.height() > kDepthPixelLimit
        || qint64(size.width()) * height != qint64(size.height()) * width)
        return {};
    const auto image = reader.read();
    if (image.isNull() || reader.error() != QImageReader::UnknownError || image.size() != size
        || !image.allGray())
        return {};
    if (image.hasAlphaChannel()) {
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x)
                if (qAlpha(image.pixel(x, y)) != 255)
                    return {};
    }
    const auto gray = image.convertToFormat(QImage::Format_Grayscale8);
    if (gray.isNull())
        return {};
    QByteArray samples(qsizetype(width) * height, Qt::Uninitialized);
    uint8_t levels[256];
    for (int v = 0; v < 256; ++v) {
        const double z = v / 255.0;
        // Normalize the recovered distance (near * far / ((1-z) * far + z * near)).
        const double linear = inverse ? z * closest / ((1-z) * farthest + z * closest) : z;
        levels[v] = uint8_t(std::lround(255 * linear));
    }
    for (uint32_t y = 0; y < height; ++y) {
        const auto* row = gray.constScanLine((2*y+1) * gray.height() / (2*height));
        for (uint32_t x = 0; x < width; ++x) {
            const auto u = orientation == 2 || orientation == 3 || orientation == 7 || orientation == 8
                ? width - 1 - x : x;
            const auto v = orientation == 3 || orientation == 4 || orientation == 6 || orientation == 7
                ? height - 1 - y : y;
            samples[orientation >= 5 ? u * height + v : v * width + u]
                = char(levels[row[(2*x+1) * gray.width() / (2*width)]]);
        }
    }
    return ::copy_bytes(::rust::Slice<const uint8_t>(
        reinterpret_cast<const uint8_t*>(samples.constData()), samples.size()));
}
