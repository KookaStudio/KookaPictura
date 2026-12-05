#include <QtTest/QtTest>

#include <QtCore/QDir>
#include <QtCore/QStringList>
#include <QtGui/QColor>
#include <QtGui/QCursor>
#include <QtGui/QIcon>
#include <QtGui/QImage>
#include <QtGui/QPixmap>

#include "icons.h"
#include "theme.h"

namespace {

const QStringList kFillAndStrokeIds = {
    QStringLiteral("file.save"),
    QStringLiteral("tool.lasso"),
};

QRgb strongestPixel(const QImage& image)
{
    int maxAlpha = 0;
    QRgb strongest = 0;
    for (int y = 0; y < image.height(); ++y) {
        const QRgb* line = reinterpret_cast<const QRgb*>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            if (qAlpha(line[x]) > maxAlpha) {
                maxAlpha = qAlpha(line[x]);
                strongest = line[x];
            }
        }
    }
    return strongest;
}

} // namespace

class IconAssetsTest : public QObject {
    Q_OBJECT

private slots:
    void panelGlyphsResolve();
    void layerCompsGlyphsResolve();
    void pathGlyphsResolve();
    void infoGlyphsResolve();
    void adjustmentsGlyphsResolve();
    void lightIconResolves();
    void actionsGlyphsResolve();
    void optionsGlyphsResolve();
    void characterStylesGlyphResolves();
    void allBundledSvgIconsRender();
    void unknownIdIsNull();
    void cursorIsBuiltOnce();
    void explicitColour();
    void defaultTintIsWhite();
    void disabledTintStaysDimmed();
    void lightFamilyTintIsDark();
    void disabledDiffers();
    void hidpiRenders();
    void themeChangeRerenders();
};

void IconAssetsTest::panelGlyphsResolve()
{
    const QStringList ids = {
        QStringLiteral("layers.search"),
        QStringLiteral("layers.kindShape"),
        QStringLiteral("layers.kindSmartObject"),
        QStringLiteral("layers.reset"),
    };
    for (const QString& id : ids) {
        const QIcon icon = pictura::icon(id);
        QVERIFY2(!icon.isNull(), qPrintable(id + QStringLiteral(" resolves")));
        QVERIFY2(!icon.pixmap(16, 16).isNull(),
                 qPrintable(id + QStringLiteral(" renders at 16px")));
    }
}

void IconAssetsTest::layerCompsGlyphsResolve()
{
    const QStringList ids = {
        QStringLiteral("window.panels.layer.comps"),
        QStringLiteral("file.scripts.layer.comps.to.files"),
        QStringLiteral("file.scripts.layer.comps.to.pdf"),
        QStringLiteral("layercomps.warning"),
    };
    for (const QString& id : ids) {
        const QIcon icon = pictura::icon(id);
        QVERIFY2(!icon.isNull(), qPrintable(id + QStringLiteral(" resolves")));
        QVERIFY2(!icon.pixmap(16, 16).isNull(),
                 qPrintable(id + QStringLiteral(" renders at 16px")));
    }
}

void IconAssetsTest::pathGlyphsResolve()
{
    const QStringList ids = {
        QStringLiteral("path.thumbnail"),
        QStringLiteral("path.fill"),
        QStringLiteral("path.stroke"),
        QStringLiteral("path.loadSelection"),
        QStringLiteral("path.makeWorkPath"),
        QStringLiteral("path.newPath"),
        QStringLiteral("path.delete"),
    };
    for (const QString& id : ids) {
        const QIcon icon = pictura::icon(id);
        QVERIFY2(!icon.isNull(), qPrintable(id + QStringLiteral(" resolves")));
        QVERIFY2(!icon.pixmap(16, 16).isNull(),
                 qPrintable(id + QStringLiteral(" renders at 16px")));
    }
}

void IconAssetsTest::actionsGlyphsResolve()
{
    const QStringList ids = {
        QStringLiteral("actions.record"),      QStringLiteral("actions.play"),
        QStringLiteral("actions.stop"),        QStringLiteral("actions.newSet"),
        QStringLiteral("actions.newAction"),   QStringLiteral("actions.delete"),
        QStringLiteral("actions.modalOn"),     QStringLiteral("actions.modalOff"),
        QStringLiteral("actions.modalPartial"),
    };
    for (const QString& id : ids) {
        const QIcon icon = pictura::icon(id);
        QVERIFY2(!icon.isNull(), qPrintable(id + QStringLiteral(" resolves")));
        QVERIFY2(!icon.pixmap(16, 16).isNull(),
                 qPrintable(id + QStringLiteral(" renders at 16px")));
    }
}

void IconAssetsTest::infoGlyphsResolve()
{
    const QStringList ids = {
        QStringLiteral("info.crosshair"),
        QStringLiteral("info.bounds"),
        QStringLiteral("info.protractor"),
    };
    for (const QString& id : ids) {
        const QIcon icon = pictura::icon(id);
        QVERIFY2(!icon.isNull(), qPrintable(id + QStringLiteral(" resolves")));
        QVERIFY2(!icon.pixmap(16, 16).isNull(),
                 qPrintable(id + QStringLiteral(" renders at 16px")));
    }
}

void IconAssetsTest::adjustmentsGlyphsResolve()
{
    const QStringList ids = {
        QStringLiteral("adjustments.solid-color"),
        QStringLiteral("adjustments.gradient"),
        QStringLiteral("adjustments.pattern"),
        QStringLiteral("adjustments.brightness-contrast"),
        QStringLiteral("adjustments.levels"),
        QStringLiteral("adjustments.curves"),
        QStringLiteral("adjustments.exposure"),
        QStringLiteral("adjustments.vibrance"),
        QStringLiteral("adjustments.hue-saturation"),
        QStringLiteral("adjustments.color-balance"),
        QStringLiteral("adjustments.black-white"),
        QStringLiteral("adjustments.photo-filter"),
        QStringLiteral("adjustments.channel-mixer"),
        QStringLiteral("adjustments.color-lookup"),
        QStringLiteral("adjustments.invert"),
        QStringLiteral("adjustments.posterize"),
        QStringLiteral("adjustments.threshold"),
        QStringLiteral("adjustments.gradient-map"),
        QStringLiteral("adjustments.selective-color"),
        QStringLiteral("adjustments.light"),
    };
    for (const QString& id : ids) {
        const QIcon icon = pictura::icon(id);
        QVERIFY2(!icon.isNull(), qPrintable(id + QStringLiteral(" resolves")));
        QVERIFY2(!icon.pixmap(16, 16).isNull(),
                 qPrintable(id + QStringLiteral(" renders at 16px")));
    }
}

// The Light tile shares the theme's sun glyph (#1517); the map entry
// itself is guarded by scripts/check-icon-provenance.py.
void IconAssetsTest::lightIconResolves()
{
    pictura::Theme::apply(pictura::Theme::kDefaultLevel);
    const QIcon light = pictura::icon(QStringLiteral("adjustments.light"));
    QVERIFY(!light.isNull());
    const QImage rendered = light.pixmap(24, 24).toImage();
    QVERIFY(!rendered.isNull());
    QVERIFY(qAlpha(strongestPixel(rendered)) > 0);
    QCOMPARE(rendered, pictura::icon(QStringLiteral("theme.sun")).pixmap(24, 24).toImage());
}

void IconAssetsTest::optionsGlyphsResolve()
{
    pictura::Theme::apply(pictura::Theme::kDefaultLevel);
    const QStringList ids = {
        QStringLiteral("options.airbrush"),
        QStringLiteral("options.pressureOpacity"),
        QStringLiteral("options.pressureSize"),
    };
    for (const QString& id : ids) {
        const QIcon icon = pictura::icon(id);
        QVERIFY2(!icon.isNull(), qPrintable(id + QStringLiteral(" resolves")));
        const QImage rendered = icon.pixmap(16, 16).toImage();
        QVERIFY2(!rendered.isNull(), qPrintable(id + QStringLiteral(" renders at 16px")));
        QVERIFY2(qAlpha(strongestPixel(rendered)) > 0,
                 qPrintable(id + QStringLiteral(" rendered fully transparent")));
    }
}

void IconAssetsTest::characterStylesGlyphResolves()
{
    const QIcon icon = pictura::icon(QStringLiteral("window.panels.characterStyles"));
    QVERIFY(!icon.isNull());
    QVERIFY(!icon.pixmap(16, 16).isNull());
}

void IconAssetsTest::unknownIdIsNull()
{
    QVERIFY(pictura::icon(QStringLiteral("no.such.icon")).isNull());
}

void IconAssetsTest::allBundledSvgIconsRender()
{
    const QStringList files = QDir(QStringLiteral(":/icons")).entryList(
        {QStringLiteral("*.svg")}, QDir::Files);
    QVERIFY(!files.isEmpty());
    for (const QString& file : files) {
        const QString id = file.chopped(4);
        const QIcon icon = pictura::icon(id);
        QVERIFY2(!icon.isNull(), qPrintable(id));
        const QImage image = icon.pixmap(16, 16).toImage().convertToFormat(QImage::Format_ARGB32);
        QVERIFY2(!image.isNull() && qAlpha(strongestPixel(image)) > 0, qPrintable(id));
    }
}

void IconAssetsTest::cursorIsBuiltOnce()
{
    const QString id = QStringLiteral("cursor.moveSelection");
    const QCursor first = pictura::cursor(id, 2, 2);
    QVERIFY(!first.pixmap().isNull());
    QCOMPARE(pictura::cursor(id, 2, 2).pixmap().cacheKey(), first.pixmap().cacheKey());

    const QCursor other = pictura::cursor(id, 12, 12);
    QVERIFY(other.pixmap().cacheKey() != first.pixmap().cacheKey());
    QVERIFY(other.hotSpot() != first.hotSpot());
}

void IconAssetsTest::explicitColour()
{
    const QImage img = pictura::icon(QStringLiteral("tool.brush"), QColor(255, 0, 0))
                           .pixmap(48, 48)
                           .toImage()
                           .convertToFormat(QImage::Format_ARGB32);
    QVERIFY(!img.isNull());

    const QRgb strongest = strongestPixel(img);
    QVERIFY2(qAlpha(strongest) > 0, "icon rendered fully transparent");
    QVERIFY2(qRed(strongest) > 240 && qGreen(strongest) < 16 && qBlue(strongest) < 16,
             "opaque pixel is not the requested colour");
}

void IconAssetsTest::defaultTintIsWhite()
{
    pictura::Theme::apply(pictura::Theme::kDefaultLevel);
    const QImage img = pictura::icon(QStringLiteral("tool.brush"))
                           .pixmap(48, 48)
                           .toImage()
                           .convertToFormat(QImage::Format_ARGB32);
    const QRgb strongest = strongestPixel(img);
    QVERIFY2(qAlpha(strongest) > 0, "icon rendered fully transparent");
    QCOMPARE(QColor::fromRgb(strongest).rgb(), QColor(255, 255, 255).rgb());
    QVERIFY2(qAbs(qAlpha(strongest) - 204) <= 2,
             qPrintable(QStringLiteral("tint alpha is %1, expected 80%").arg(qAlpha(strongest))));
}

void IconAssetsTest::disabledTintStaysDimmed()
{
    pictura::Theme::apply(pictura::Theme::kDefaultLevel);
    for (const QString& id : kFillAndStrokeIds) {
        const QImage image = pictura::icon(id).pixmap(48, 48, QIcon::Disabled)
                                 .toImage().convertToFormat(QImage::Format_ARGB32);
        const QRgb strongest = strongestPixel(image);
        QVERIFY2(qAlpha(strongest) > 0, qPrintable(id));
        QCOMPARE(QColor::fromRgb(strongest).rgb(), QColor(0x68, 0x68, 0x68).rgb());
    }
}

void IconAssetsTest::lightFamilyTintIsDark()
{
    pictura::Theme::apply(pictura::Theme::ThemeFamily::Light, pictura::Theme::kDefaultLevel);
    const QImage img = pictura::icon(QStringLiteral("tool.brush"))
                           .pixmap(48, 48)
                           .toImage()
                           .convertToFormat(QImage::Format_ARGB32);
    const QRgb strongest = strongestPixel(img);
    QVERIFY2(qAlpha(strongest) > 0, "icon rendered fully transparent");
    QCOMPARE(QColor::fromRgb(strongest).rgb(), QColor(0x2b, 0x2b, 0x2b).rgb());
    pictura::Theme::apply(pictura::Theme::kDefaultFamily, pictura::Theme::kDefaultLevel);
}

void IconAssetsTest::disabledDiffers()
{
    for (const QString& id : kFillAndStrokeIds) {
        const QIcon icon = pictura::icon(id);
        const QImage normal = icon.pixmap(32, 32, QIcon::Normal).toImage();
        const QImage disabled = icon.pixmap(32, 32, QIcon::Disabled).toImage();
        QVERIFY(!normal.isNull() && !disabled.isNull());
        QVERIFY2(normal != disabled, qPrintable(id));
    }
}

void IconAssetsTest::hidpiRenders()
{
    for (const QString& id : kFillAndStrokeIds) {
        const QPixmap pixmap = pictura::icon(id).pixmap(QSize(16, 16), 2.0);
        QVERIFY2(!pixmap.isNull(), qPrintable(id));
        QCOMPARE(pixmap.size(), QSize(32, 32));
        QCOMPARE(pixmap.devicePixelRatio(), 2.0);
        QVERIFY(qAlpha(strongestPixel(pixmap.toImage().convertToFormat(QImage::Format_ARGB32))) > 0);
    }
}

void IconAssetsTest::themeChangeRerenders()
{
    // A theme change must invalidate the icon cache: the engine folds
    // `paletteGeneration()` into its cache key so the same QIcon instance
    // re-renders. Icon tints track the brightness-constant icon token, so the
    // generation counter is the observable that the key changed.
    using pictura::Theme;
    Theme::apply(Theme::ThemeFamily::Dark, 0);
    const quint64 generation = Theme::paletteGeneration();
    const QIcon icon = pictura::icon(QStringLiteral("file.save"));
    const auto sample = [&icon] {
        return strongestPixel(icon.pixmap(16, 16).toImage().convertToFormat(QImage::Format_ARGB32));
    };
    const QRgb initial = sample();
    Theme::apply(Theme::ThemeFamily::Dark, 3);
    const quint64 brighterGeneration = Theme::paletteGeneration();
    const QRgb brighter = sample();
    Theme::apply(Theme::ThemeFamily::Light, 3);
    const QRgb light = sample();
    Theme::apply(Theme::kDefaultFamily, Theme::kDefaultLevel);
    QVERIFY(generation != brighterGeneration);
    QCOMPARE(QColor::fromRgb(initial).rgb(), QColor(Qt::white).rgb());
    QCOMPARE(brighter, initial);
    QVERIFY(qAlpha(light) > 0);
    QCOMPARE(QColor::fromRgb(light).rgb(), QColor(0x2b, 0x2b, 0x2b).rgb());
}

#include "qt_test_support.h"

PICTURA_QT_TEST_MAIN(IconAssetsTest)
#include "tst_icon_assets.moc"
