#include "svg_icon_engine.h"

#include <QtCore/QByteArray>
#include <QtCore/QCryptographicHash>
#include <QtCore/QDataStream>
#include <QtCore/QHash>
#include <QtCore/QIODevice>
#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtGui/QPalette>
#include <QtGui/QPixmap>
#include <QtGui/QPixmapCache>
#include <QtSvg/QSvgRenderer>
#include <QtWidgets/QApplication>

#include <utility>

#include "accessibility.h"
#include "theme.h"
#include "visual_assets.h"

namespace pictura {

SvgIconEngine::SvgIconEngine(QString svgPath, QString lightPath, const QColor& color)
    : svgPath_(std::move(svgPath))
    , lightPath_(std::move(lightPath))
    , color_(color)
{
}

QColor SvgIconEngine::colorFor(QIcon::Mode mode) const
{
    if (color_.isValid()) {
        return color_;
    }
    if (mode == QIcon::Disabled) {
        const QPalette pal = QApplication::palette();
        return pal.color(QPalette::Disabled, QPalette::ButtonText);
    }
    return Theme::tokenColor(QStringLiteral("icon"));
}

QPixmap SvgIconEngine::render(const QSize& pixelSize, QIcon::Mode mode, qreal scale) const
{
    const bool light = !lightPath_.isEmpty() && !accessibility::highContrast()
        && Theme::isLightFamily(Theme::currentFamily());
    const auto source = visual_assets::svgSource(light ? lightPath_ : svgPath_);
    if (source.bytes.isEmpty()) {
        return {};
    }
    const QColor tint = colorFor(mode);
    const bool preservePaint = !color_.isValid() && !accessibility::highContrast()
        && ((light && mode != QIcon::Disabled) || source.bytes.contains("data-pictura-preserve-paint=\"true\""));
    const qreal opacity = (light || accessibility::highContrast()) ? 1.0 : 0.8;
    QByteArray variant;
    QDataStream key(&variant, QIODevice::WriteOnly);
    key.setVersion(QDataStream::Qt_6_0);
    key << QByteArrayLiteral("icon") << pixelSize << scale << tint << int(mode) << preservePaint << opacity;

    const QString memoryKey = QStringLiteral("pictura-icon:")
        + QString::fromLatin1(QCryptographicHash::hash(source.digest + variant,
                                                       QCryptographicHash::Sha256).toHex());
    QPixmap pixmap;
    if (QPixmapCache::find(memoryKey, &pixmap)) {
        return pixmap;
    }

    const QImage image = visual_assets::cachedImage(source, pixelSize, variant, [&] {
        QByteArray svg = source.bytes;
        if (preservePaint) {
            svg.replace("currentColor", tint.name(QColor::HexRgb).toUtf8());
        }
        QSvgRenderer renderer(svg);
        if (!renderer.isValid()) {
            return QImage();
        }

        QImage result(pixelSize, QImage::Format_ARGB32_Premultiplied);
        result.fill(Qt::transparent);
        QPainter painter(&result);
        const QSizeF canvas(pixelSize);
        QSizeF fitted = QSizeF(renderer.defaultSize()).scaled(canvas, Qt::KeepAspectRatio);
        if (fitted.isEmpty()) {
            fitted = canvas;
        }
        const QRectF target((canvas.width() - fitted.width()) / 2.0,
                            (canvas.height() - fitted.height()) / 2.0,
                            fitted.width(), fitted.height());
        renderer.render(&painter, target);
        // Keep authored paints or transfer the source alpha to the resolved tint.
        if (preservePaint) {
            painter.setCompositionMode(QPainter::CompositionMode_DestinationIn);
            painter.fillRect(result.rect(), QColor::fromRgbF(0, 0, 0, opacity));
        } else {
            painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
            painter.setOpacity(opacity);
            painter.fillRect(result.rect(), tint);
        }
        painter.end();
        return result;
    });
    if (!image.isNull()) {
        pixmap = QPixmap::fromImage(image);
        pixmap.setDevicePixelRatio(scale);
        QPixmapCache::insert(memoryKey, pixmap);
    }
    return pixmap;
}

void SvgIconEngine::paint(QPainter* painter, const QRect& rect, QIcon::Mode mode,
                          QIcon::State /*state*/)
{
    const qreal scale = painter->device() ? painter->device()->devicePixelRatioF() : 1.0;
    const QSize pixel(qMax(1, qRound(rect.width() * scale)),
                      qMax(1, qRound(rect.height() * scale)));
    painter->drawPixmap(rect, render(pixel, mode, scale));
}

QPixmap SvgIconEngine::scaledPixmap(const QSize& size, QIcon::Mode mode,
                                    QIcon::State /*state*/, qreal scale)
{
    const QSize pixel(qMax(1, qRound(size.width() * scale)),
                      qMax(1, qRound(size.height() * scale)));
    return render(pixel, mode, scale);
}

QPixmap SvgIconEngine::pixmap(const QSize& size, QIcon::Mode mode, QIcon::State state)
{
    return scaledPixmap(size, mode, state, 1.0);
}

QString SvgIconEngine::key() const
{
    return svgPath_ + QLatin1Char('|') + color_.name(QColor::HexArgb)
           + QLatin1Char('|') + QString::number(Theme::paletteGeneration());
}

bool SvgIconEngine::isNull()
{
    const auto source = visual_assets::svgSource(svgPath_);
    if (source.bytes.isEmpty()) {
        return true;
    }

    static QHash<QByteArray, bool> validity;
    if (const auto found = validity.constFind(source.digest); found != validity.constEnd()) {
        return !found.value();
    }
    const bool valid = QSvgRenderer(source.bytes).isValid();
    validity.insert(source.digest, valid);
    return !valid;
}

QIconEngine* SvgIconEngine::clone() const
{
    return new SvgIconEngine(svgPath_, lightPath_, color_);
}

} // namespace pictura
