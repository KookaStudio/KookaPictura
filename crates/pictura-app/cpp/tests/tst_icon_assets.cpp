#include <QtTest/QtTest>

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QScopeGuard>
#include <QtCore/QStringList>
#include <QtCore/QTemporaryDir>
#include <QtGui/QColor>
#include <QtGui/QCursor>
#include <QtGui/QIcon>
#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtGui/QPixmap>
#include <QtGui/QGuiApplication>
#include <QtSvg/QSvgRenderer>

#include "api/view_bridge.h"
#include "cursor_inventory.h"
#include "cursor_rendering.h"
#include "frame.h"
#include "icons.h"
#include "icon_inventory.h"
#include "visual_assets.h"
#include "image_view.h"
#include "tools.h"
#include "tab_spinner.h"
#include "qt_test_support.h"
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

QJsonObject bundledCursorCatalog()
{
    QFile map(pictura::visual_assets::assetPath(QStringLiteral("cursors/map.json")));
    if (!map.open(QIODevice::ReadOnly)) {
        return {};
    }
    return QJsonDocument::fromJson(map.readAll()).object();
}

QJsonObject bundledCursorMap()
{
    return bundledCursorCatalog().value(QStringLiteral("bindings")).toObject();
}

QRect nontransparentBounds(const QImage& image)
{
    QRect bounds;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            if (qAlpha(image.pixel(x, y)) > 0) {
                bounds |= QRect(x, y, 1, 1);
            }
        }
    }
    return bounds;
}

bool writeCursorFixture(const QString& directory, const QByteArray& contents)
{
    QFile svg(QDir(directory).filePath(QStringLiteral("fixture.svg")));
    return svg.open(QIODevice::WriteOnly) && svg.write(contents) == contents.size();
}

const QByteArray cursorFixture(
    R"svg(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 32 32"><rect x="4" y="6" width="3" height="2"/></svg>)svg");

QJsonObject cursorFixtureBindings()
{
    return {
        {QStringLiteral("default"), QJsonObject{{QStringLiteral("glyph"), QStringLiteral("fixture.svg")}}},
        {QStringLiteral("zero"), QJsonObject{{QStringLiteral("glyph"), QStringLiteral("fixture.svg")},
                                             {QStringLiteral("offset"), QJsonArray{0, 0}}}},
        {QStringLiteral("shifted"), QJsonObject{{QStringLiteral("glyph"), QStringLiteral("fixture.svg")},
                                                {QStringLiteral("offset"), QJsonArray{3, -2}}}},
    };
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
    void gradientAdjustmentsRemainDistinct();
    void propertiesGlyphs();
    void lightIconResolves();
    void actionsGlyphsResolve();
    void optionsGlyphsResolve();
    void characterStylesGlyphResolves();
    void allBundledSvgIconsRender();
    void existingIconIdsAndPngsResolve();
    void completeInstalledIconCatalog();
    void catalogAliasesKeepTheirLogicalIds();
    void toolArtworkUsesCanvas();
    void toolVariantsKeepBaseArtwork();
    void fixedAccentIconsRender();
    void unknownIdIsNull();
    void cursorIsBuiltOnce();
    void standardCursorShapesResolveFromLibrary();
    void cursorLibraryIsBundled();
    void normalizedCursorArtworkKeepsMargins();
    void cursorBindingsCoverLegacyIds();
    void cursorBindingsRenderMappedGlyphs();
    void unavailableCursorBindingFallsBack();
    void cursorStatesKeepExistingSelection();
    void mappedCursorHotspotsMatch();
    void samplingActionMarksMatchHotspots();
    void cursorOffsetsTranslateArtwork();
    void cursorHotspotUsesPlatformUnits();
    void macCursorsRenderAtOneX();
    void macStandardShapesUseSystemCursors();
    void rotatedCursorOffsetKeepsHotspot();
    void workspaceCursorArrowsMatch();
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
        QStringLiteral("adjustments.clarity-dehaze"),
    };
    for (const QString& id : ids) {
        const QIcon icon = pictura::icon(id);
        QVERIFY2(!icon.isNull(), qPrintable(id + QStringLiteral(" resolves")));
        QVERIFY2(!icon.pixmap(16, 16).isNull(),
                 qPrintable(id + QStringLiteral(" renders at 16px")));
    }
}

void IconAssetsTest::propertiesGlyphs()
{
    for (int size : {16, 20}) {
        QList<QImage> shapes;
        for (const char* name : pictura::test::existingSvgIconIds) {
            const QString id = QString::fromLatin1(name);
            if (!id.startsWith(QStringLiteral("properties."))) continue;
            const auto render = [&](Qt::GlobalColor color) {
                return pictura::icon(id, QColor(color)).pixmap(size).toImage().convertToFormat(QImage::Format_ARGB32);
            };
            const auto light = render(Qt::white);
            const auto dark = render(Qt::black);
            QVERIFY2(qAlpha(strongestPixel(light)) > 120 && qRed(strongestPixel(light)) > 240, name);
            QVERIFY2(qAlpha(strongestPixel(dark)) > 120 && qRed(strongestPixel(dark)) < 15, name);
            const auto shape = light.convertToFormat(QImage::Format_Alpha8);
            QCOMPARE(shape, dark.convertToFormat(QImage::Format_Alpha8));
            QVERIFY2(!shapes.contains(shape), name);
            shapes.append(shape);
        }
        QVERIFY(!shapes.isEmpty());
    }
}

void IconAssetsTest::gradientAdjustmentsRemainDistinct()
{
    const QSize size(16, 16);
    for (int scale : {1, 2}) {
        const QImage fill = pictura::icon(QStringLiteral("adjustments.gradient"))
                                .pixmap(size, scale).toImage();
        const QImage map = pictura::icon(QStringLiteral("adjustments.gradient-map"))
                               .pixmap(size, scale).toImage();
        QCOMPARE(fill.size(), size * scale);
        QCOMPARE(map.size(), size * scale);

        const QRect fillBounds = nontransparentBounds(fill);
        const QRect mapBounds = nontransparentBounds(map);
        QCOMPARE(fillBounds.width(), fillBounds.height());
        QVERIFY(mapBounds.width() > mapBounds.height());

        // Stay clear of the frame and sample every logical pixel inside the ramp.
        const int y = 8 * scale;
        QVERIFY(qAlpha(fill.pixel(4 * scale, y)) > qAlpha(fill.pixel(11 * scale, y)));
        for (int x = 4; x < 11; ++x) {
            QVERIFY(qAlpha(map.pixel(x * scale, y)) < qAlpha(map.pixel((x + 1) * scale, y)));
        }
    }
}

void IconAssetsTest::lightIconResolves()
{
    pictura::Theme::apply(pictura::Theme::kDefaultLevel);
    const QIcon light = pictura::icon(QStringLiteral("adjustments.light"));
    QVERIFY(!light.isNull());
    const QImage rendered = light.pixmap(24, 24).toImage();
    QVERIFY(!rendered.isNull());
    QVERIFY(qAlpha(strongestPixel(rendered)) > 0);
    const QImage sun = pictura::icon(QStringLiteral("theme.sun")).pixmap(24, 24).toImage();
    QVERIFY(!sun.isNull() && qAlpha(strongestPixel(sun)) > 0);
    QVERIFY(rendered != sun);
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
    for (const char* name : pictura::test::existingSvgIconIds) {
        const QString id = QString::fromLatin1(name);
        const QIcon icon = pictura::icon(id);
        QVERIFY2(!icon.isNull(), qPrintable(id));
        const QImage image = icon.pixmap(16, 16).toImage().convertToFormat(QImage::Format_ARGB32);
        QVERIFY2(!image.isNull() && qAlpha(strongestPixel(image)) > 0, qPrintable(id));
    }
}

void IconAssetsTest::existingIconIdsAndPngsResolve()
{
    const auto& bindings = pictura::visual_assets::iconBindings();
    for (const char* name : pictura::test::existingSvgIconIds) {
        const QString id = QString::fromLatin1(name);
        QVERIFY2(bindings.contains(id), name);
        QVERIFY2(!pictura::visual_assets::iconPath(id).isEmpty(), name);
        QVERIFY2(!pictura::icon(id).isNull(), name);
    }
    for (const QString& id : {QStringLiteral("app"), QStringLiteral("panel.close.light")}) {
        QVERIFY(QFile::exists(QStringLiteral(":/icons/") + id + QStringLiteral(".png")));
        QVERIFY(!pictura::icon(id).isNull());
    }
}

void IconAssetsTest::completeInstalledIconCatalog()
{
    const auto mapPath = pictura::visual_assets::assetPath(QStringLiteral("icons/app-map.json"));
    QFile map(mapPath);
    QVERIFY(map.open(QIODevice::ReadOnly));
    const auto glyphs = QJsonDocument::fromJson(map.readAll()).object()
        .value(QStringLiteral("glyphs")).toObject();
    const QDir catalog(QFileInfo(mapPath).absolutePath() + QStringLiteral("/../icon-library/glyphs"));
    const auto sourceFiles = catalog.entryList({QStringLiteral("*.svg")}, QDir::Files);
    QCOMPARE(sourceFiles.size(), 791);
    for (const QString& file : sourceFiles) {
        QVERIFY(glyphs.contains(file.chopped(4)));
    }
    for (const auto& glyph : glyphs) {
        const auto metadata = glyph.toObject();
        QVERIFY(!metadata.value(QStringLiteral("description")).toString().isEmpty());
        QVERIFY(!metadata.value(QStringLiteral("tags")).toArray().isEmpty());
        QVERIFY(!metadata.value(QStringLiteral("source")).toString().isEmpty());
        QVERIFY(!metadata.value(QStringLiteral("license")).toString().isEmpty());
        const auto path = pictura::visual_assets::assetPath(metadata.value(QStringLiteral("path")).toString());
        QVERIFY2(QFile::exists(path), qPrintable(path));
    }
}

void IconAssetsTest::catalogAliasesKeepTheirLogicalIds()
{
    const QString newLayer = QStringLiteral("layers.newLayer");
    const QString newAction = QStringLiteral("actions.newAction");
    const auto& bindings = pictura::visual_assets::iconBindings();
    const auto layer = bindings.value(newLayer).toObject();
    const auto action = bindings.value(newAction).toObject();
    QVERIFY(!layer.isEmpty());
    QCOMPARE(layer.value(QStringLiteral("glyph")), action.value(QStringLiteral("glyph")));
    QCOMPARE(pictura::visual_assets::iconPath(newLayer), pictura::visual_assets::iconPath(newAction));
    QCOMPARE(pictura::icon(newLayer).pixmap(16, 16).toImage(),
             pictura::icon(newAction).pixmap(16, 16).toImage());
}

void IconAssetsTest::toolArtworkUsesCanvas()
{
    const QSize viewport(24, 20);
    constexpr int samples = 8;
    constexpr int tolerance = 3;
    const QSize canvas = viewport * samples;
    for (const char* name : pictura::test::existingSvgIconIds) {
        const QString id = QString::fromLatin1(name);
        if (!id.startsWith(QStringLiteral("tool."))) {
            continue;
        }
        const QString file = pictura::visual_assets::iconPath(id);
        const QSvgRenderer renderer(file);
        QVERIFY2(renderer.isValid() && renderer.defaultSize() == viewport, name);
        const QImage alpha = pictura::icon(id).pixmap(canvas, 1.0).toImage()
                                 .convertToFormat(QImage::Format_Alpha8);
        QVERIFY2(alpha.size() == canvas, qPrintable(file));

        QRect bounds;
        for (int y = 0; y < alpha.height(); ++y) {
            const uchar* row = alpha.constScanLine(y);
            for (int x = 0; x < alpha.width(); ++x) {
                if (row[x] >= 16) {
                    bounds |= QRect(x, y, 1, 1);
                }
            }
        }
        const int right = alpha.width() - 1 - bounds.right();
        const int bottom = alpha.height() - 1 - bounds.bottom();
        const int hMargin = bounds.left() + right;
        const int vMargin = bounds.top() + bottom;
        const QString label = QStringLiteral("%1 renders at (%2, %3) with size %4 × %5")
                                  .arg(file).arg(bounds.left()).arg(bounds.top())
                                  .arg(bounds.width()).arg(bounds.height());
        QVERIFY2(!bounds.isEmpty(), qPrintable(label));
        QVERIFY2(qMin(hMargin, vMargin) >= samples - tolerance, qPrintable(label));
        QVERIFY2(qMin(hMargin, vMargin) <= samples + tolerance, qPrintable(label));
        QVERIFY2(qAbs(bounds.left() - right) <= tolerance, qPrintable(label));
        QVERIFY2(qAbs(bounds.top() - bottom) <= tolerance, qPrintable(label));
    }
}

void IconAssetsTest::toolVariantsKeepBaseArtwork()
{
    const QSize canvas(24, 20);
    const auto alpha = [canvas](const char* id) {
        return pictura::icon(QString::fromLatin1(id)).pixmap(canvas, 1.0).toImage()
            .convertToFormat(QImage::Format_Alpha8);
    };
    struct Variant {
        const char* primary;
        const char* icon;
        int offset;
    };
    for (const auto& [primary, variant, offset] : {
             Variant{"tool.pen", "tool.addanchorpoint", 2},
             Variant{"tool.pen", "tool.deleteanchorpoint", 2},
             Variant{"tool.clonestamp", "tool.patternstamp", 0},
         }) {
        const QImage base = alpha(primary);
        const QImage marked = alpha(variant);
        QCOMPARE(base.size(), canvas);
        QCOMPARE(marked.size(), canvas);
        int detailPixels = 0;
        int leftDetailPixels = 0;
        for (int y = 0; y < canvas.height(); ++y) {
            const uchar* source = base.constScanLine(y);
            const uchar* copy = marked.constScanLine(y);
            for (int x = 0; x < canvas.width(); ++x) {
                const int baseAlpha = x >= offset ? source[x - offset] : 0;
                QVERIFY2(copy[x] + 1 >= baseAlpha, variant);
                const bool detail = baseAlpha < 24 && copy[x] >= 96;
                detailPixels += detail;
                leftDetailPixels += detail && x < 6;
            }
        }
        QVERIFY2(detailPixels > 2, variant);
        QVERIFY2(offset == 0 || leftDetailPixels > 2, variant);
    }
}

void IconAssetsTest::fixedAccentIconsRender()
{
    using pictura::Theme;
    const auto restore = qScopeGuard([] {
        Theme::apply(Theme::kDefaultFamily, Theme::kDefaultLevel);
    });
    const auto containsColor = [](const QImage& image, const QColor& color) {
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                const QColor sample = image.pixelColor(x, y);
                if (sample.alpha() >= 190 && qAbs(sample.red() - color.red()) <= 1
                    && qAbs(sample.green() - color.green()) <= 1
                    && qAbs(sample.blue() - color.blue()) <= 1) {
                    return true;
                }
            }
        }
        return false;
    };
    const pictura::TabCloseButton close;
    for (const auto family : {Theme::ThemeFamily::Dark, Theme::ThemeFamily::Light,
                              Theme::ThemeFamily::Midnight, Theme::ThemeFamily::Sand,
                              Theme::ThemeFamily::BusinessClass, Theme::ThemeFamily::Flamingo,
                              Theme::ThemeFamily::Corrosion}) {
        Theme::apply(family, Theme::kDefaultLevel);
        const QColor tint = Theme::tokenColor(QStringLiteral("icon"));
        const QImage path = pictura::icon(QStringLiteral("tool.pathselection"))
                                .pixmap(48, 40).toImage();
        const QImage direct = pictura::icon(QStringLiteral("tool.directselection"))
                                  .pixmap(48, 40).toImage();
        QVERIFY(containsColor(path, QColor(Qt::black)));
        QVERIFY(containsColor(path, tint));
        QVERIFY(containsColor(direct, tint));
        QVERIFY(containsColor(close.icon().pixmap(24, 24).toImage(), QColor(220, 42, 42)));

        const QImage explicitTint =
            pictura::icon(QStringLiteral("tool.pathselection"), QColor(Qt::white))
                .pixmap(48, 40).toImage();
        QVERIFY(containsColor(explicitTint, QColor(Qt::white)));
        QVERIFY(!containsColor(explicitTint, QColor(Qt::black)));
    }
}

void IconAssetsTest::standardCursorShapesResolveFromLibrary()
{
    const Qt::CursorShape visible[] = {
        Qt::ArrowCursor, Qt::CrossCursor, Qt::IBeamCursor, Qt::OpenHandCursor,
        Qt::ClosedHandCursor, Qt::PointingHandCursor, Qt::SizeAllCursor,
        Qt::SizeHorCursor, Qt::SizeVerCursor, Qt::SizeFDiagCursor, Qt::SizeBDiagCursor,
        Qt::SplitHCursor, Qt::SplitVCursor, Qt::ForbiddenCursor, Qt::WaitCursor, Qt::BusyCursor,
    };
    for (const Qt::CursorShape shape : visible) {
        const QCursor mapped = pictura::cursor(shape);
        if (pictura::cursor_detail::usesPlatformCursor(shape, QGuiApplication::platformName())) {
            QCOMPARE(mapped.shape(), shape);
            continue;
        }
        QVERIFY2(!mapped.pixmap().isNull(), qPrintable(QString::number(int(shape))));
    }
    QVERIFY(pictura::cursor(Qt::OpenHandCursor) != pictura::cursor(Qt::ClosedHandCursor));
    QVERIFY(pictura::cursor(Qt::SizeFDiagCursor) != pictura::cursor(Qt::SizeBDiagCursor));
    QCOMPARE(pictura::cursor(Qt::BlankCursor).shape(), Qt::BlankCursor);
    QCOMPARE(pictura::cursor(Qt::UpArrowCursor).shape(), Qt::UpArrowCursor);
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

void IconAssetsTest::cursorLibraryIsBundled()
{
    const QJsonObject glyphs = bundledCursorCatalog().value(QStringLiteral("glyphs")).toObject();
    const QDir resources(QFileInfo(pictura::visual_assets::assetPath(
        QStringLiteral("cursors/map.json"))).absolutePath() + QStringLiteral("/glyphs"));
    QStringList files = resources.entryList({QStringLiteral("*.svg")}, QDir::Files);
    files.sort(Qt::CaseSensitive);
    QCOMPARE(glyphs.keys(), files);
    QCOMPARE(files.size(), 272);

    for (const QString& file : files) {
        const QJsonObject metadata = glyphs.value(file).toObject();
        QVERIFY2(!metadata.value(QStringLiteral("description")).toString().trimmed().isEmpty(),
                 qPrintable(file));
        const QJsonArray tags = metadata.value(QStringLiteral("tags")).toArray();
        QVERIFY2(!tags.isEmpty(), qPrintable(file));
        for (const QJsonValue& tag : tags) {
            QVERIFY2(!tag.toString().trimmed().isEmpty(), qPrintable(file));
        }
    }

    for (const char* file : pictura::test::installedCursorFiles) {
        const QString path = resources.filePath(QString::fromLatin1(file));
        QSvgRenderer renderer(path);
        QVERIFY2(renderer.isValid(), file);
        QCOMPARE(renderer.viewBox(), QRect(0, 0, 32, 32));
    }

    QFile provenance(QFINDTESTDATA("../../../../assets/PROVENANCE.md"));
    QVERIFY(provenance.open(QIODevice::ReadOnly));
    const QByteArray record = provenance.readAll();
    QVERIFY(record.contains("cursors/glyphs/f[0-9]+.svg"));
    QVERIFY(record.contains("Kooka-Pictura-Icons-MIT.txt"));

    QFile license(QFINDTESTDATA("../../../../LICENSES/Kooka-Pictura-Icons-MIT.txt"));
    QVERIFY(license.open(QIODevice::ReadOnly));
    QVERIFY(license.readAll().contains("MIT License"));
}

void IconAssetsTest::normalizedCursorArtworkKeepsMargins()
{
    constexpr int dpr = 4;
    constexpr int extent = 32 * dpr;
    struct Sample {
        const char* file;
        int minimumExtent;
    };
    const Sample samples[] = {
        {"f1000.svg", 15}, {"f1012.svg", 17}, {"f1202.svg", 17},
        {"f1055.svg", 17}, {"f1409.svg", 9}, {"f1579.svg", 16}, {"f1653.svg", 17},
    };
    const QRect inset(1, 1, extent - 2, extent - 2);
    for (const auto& sample : samples) {
        const QString path = pictura::visual_assets::assetPath(
            QStringLiteral("cursors/glyphs/") + QString::fromLatin1(sample.file));
        QSvgRenderer renderer(path);
        QVERIFY2(renderer.isValid(), sample.file);
        QImage canvas(extent, extent, QImage::Format_ARGB32_Premultiplied);
        canvas.fill(Qt::transparent);
        QPainter painter(&canvas);
        renderer.render(&painter, QRectF(0, 0, extent, extent));
        painter.end();

        const QRect ink = nontransparentBounds(canvas);
        QVERIFY2(inset.contains(ink), sample.file);
        QVERIFY2(qMax(ink.width(), ink.height()) >= sample.minimumExtent * dpr, sample.file);
    }

    const QJsonObject bindings = bundledCursorMap();
    for (const int angle : {0, 45, 90, 135, 180, 225, 270, 315}) {
        const QCursor rotated = pictura::cursor_detail::renderMappedCursor(
            bindings, QStringLiteral("cursor.rotate"), {12, 12}, angle, dpr);
        const QRect ink = nontransparentBounds(rotated.pixmap().toImage());
        QVERIFY(!ink.isEmpty());
        QVERIFY(inset.contains(ink));
    }
}

void IconAssetsTest::cursorBindingsCoverLegacyIds()
{
    const QJsonObject map = bundledCursorMap();
    for (const char* legacyId : pictura::test::legacyCursorIds) {
        const QString id = QString::fromLatin1(legacyId);
        QVERIFY2(map.value(id).isObject(), legacyId);
        QVERIFY2(!pictura::cursor(id).pixmap().isNull(), legacyId);
    }
}

void IconAssetsTest::cursorBindingsRenderMappedGlyphs()
{
    const QJsonObject map = bundledCursorMap();
    const QString workspaceId = QStringLiteral("cursor.workspace");
    QCOMPARE(map.value(workspaceId).toObject().value(QStringLiteral("glyph")).toString(),
             QStringLiteral("f1004.svg"));
    const QStringList ids = {workspaceId, QStringLiteral("tool.polygonallasso"),
                             QStringLiteral("tool.eyedropper"), QStringLiteral("tool.pen.close")};
    for (const QString& id : ids) {
        const QPixmap pixmap = pictura::cursor(id).pixmap();
        QVERIFY2(!pixmap.isNull(), qPrintable(id));
        const QJsonObject entry = map.value(id).toObject();
        QSvgRenderer renderer(pictura::visual_assets::assetPath(
            QStringLiteral("cursors/glyphs/") + entry.value(QStringLiteral("glyph")).toString()));
        QVERIFY(renderer.isValid());

        QImage expected(pixmap.size(), QImage::Format_ARGB32_Premultiplied);
        expected.fill(Qt::transparent);
        const QJsonArray offset = entry.value(QStringLiteral("offset")).toArray();
        const qreal dpr = pixmap.devicePixelRatio();
        QPainter painter(&expected);
        if (!offset.isEmpty()) {
            painter.translate(offset.at(0).toDouble() * dpr, offset.at(1).toDouble() * dpr);
        }
        renderer.render(&painter, QRectF(QPointF(), QSizeF(expected.size())));
        painter.end();

        QImage actual = pixmap.toImage().convertToFormat(expected.format());
        actual.setDevicePixelRatio(1);
        QCOMPARE(actual, expected);
    }
}

void IconAssetsTest::unavailableCursorBindingFallsBack()
{
    using pictura::cursor_detail::renderMappedCursor;
    QVERIFY(pictura::cursor(QStringLiteral("cursor.unknown-test")).pixmap().isNull());
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QJsonObject map = cursorFixtureBindings();
    QVERIFY(renderMappedCursor(map, QStringLiteral("default"), {12, 12}, 0, 1,
                               directory.path()).pixmap().isNull());
    QVERIFY(writeCursorFixture(directory.path(), QByteArrayLiteral("<svg")));
    QVERIFY(renderMappedCursor(map, QStringLiteral("default"), {12, 12}, 0, 1,
                               directory.path()).pixmap().isNull());
    QVERIFY(writeCursorFixture(directory.path(), cursorFixture));
    QJsonObject malformed{{QStringLiteral("default"),
                           QJsonObject{{QStringLiteral("glyph"), QStringLiteral("fixture.svg")},
                                       {QStringLiteral("offset"), QJsonArray{1, QStringLiteral("invalid")}}}}};
    QVERIFY(renderMappedCursor(malformed, QStringLiteral("default"), {12, 12}, 0, 1,
                               directory.path()).pixmap().isNull());
}

void IconAssetsTest::cursorStatesKeepExistingSelection()
{
    pictura::test::ScopedStateHome home;
    QVERIFY(home.isValid());
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    QVERIFY(window->newDocument(QStringLiteral("Cursor states"), 120, 120, QStringLiteral("rgb"),
                                8, QStringLiteral("white")));
    auto* canvas = window->imageView();
    auto* tools = window->findChild<pictura::ToolController*>();
    QVERIFY(canvas);
    QVERIFY(tools);
    canvas->actualPixels();

    window->setActiveTool(pictura::ToolId::Marquee);
    const auto expected = [](const QString& id) {
        return pictura::cursor(id, 12, 12).pixmap().cacheKey();
    };
    tools->refreshCursor(Qt::NoModifier);
    QCOMPARE(canvas->cursor().pixmap().cacheKey(), expected(QStringLiteral("tool.marquee")));
    auto* view = window->activeView();
    QVERIFY(view);
    QVERIFY(view->select_rect(64, 64, 16, 16, QStringLiteral("new"), 0.0));
    tools->refreshCursor(Qt::ShiftModifier);
    const auto add = expected(QStringLiteral("tool.marquee.add"));
    QCOMPARE(canvas->cursor().pixmap().cacheKey(), add);

    canvas->mousePressed(QPointF(15, 15), Qt::LeftButton, int(Qt::ShiftModifier));
    canvas->mouseMoved(QPointF(48, 48));
    tools->refreshCursor(Qt::NoModifier);
    QCOMPARE(canvas->cursor().pixmap().cacheKey(), add);
    canvas->mouseReleased(QPointF(48, 48));

    window->setActiveTool(pictura::ToolId::EllipticalMarquee);
    tools->refreshCursor(Qt::AltModifier);
    QCOMPARE(canvas->cursor().pixmap().cacheKey(), expected(QStringLiteral("tool.ellipticalmarquee.remove")));
}

void IconAssetsTest::mappedCursorHotspotsMatch()
{
    using pictura::ToolId;
    for (const ToolId tool : {ToolId::Move, ToolId::Pen, ToolId::Eyedropper, ToolId::MagicWand,
                              ToolId::Slice, ToolId::SliceSelect, ToolId::Sponge}) {
        const auto& info = pictura::toolInfo(tool);
        const QString id = pictura::toolCursorId(tool, Qt::NoModifier);
        const QCursor cursor = pictura::cursor(id, info.hotspotX, info.hotspotY);
        const QPixmap pixmap = cursor.pixmap();
        QVERIFY2(!pixmap.isNull(), qPrintable(id));
        const qreal dpr = pixmap.devicePixelRatio();
        const QPoint reported = pictura::cursor_detail::hotspotPixel(cursor);
        QCOMPARE(reported, QPoint(qRound(info.hotspotX * dpr), qRound(info.hotspotY * dpr)));
        const QRect ink = nontransparentBounds(pixmap.toImage());
        QVERIFY2(ink.adjusted(-1, -1, 1, 1).contains(reported), qPrintable(id));
    }

    const QString fieldId = QStringLiteral("cursor.colorPickerField");
    const QCursor centred = pictura::cursor(fieldId);
    QVERIFY(!centred.pixmap().isNull());
    const int centre = qRound(12 * centred.pixmap().devicePixelRatio());
    QCOMPARE(pictura::cursor_detail::hotspotPixel(centred), QPoint(centre, centre));
}

void IconAssetsTest::samplingActionMarksMatchHotspots()
{
    const QJsonObject bindings = bundledCursorMap();
    constexpr qreal dpr = 4;
    const auto render = [&](pictura::ToolId tool) {
        const auto& info = pictura::toolInfo(tool);
        return pictura::cursor_detail::renderMappedCursor(
            bindings, pictura::toolCursorId(tool, Qt::NoModifier),
            {info.hotspotX, info.hotspotY}, 0, dpr);
    };

    const QCursor gradient = render(pictura::ToolId::Gradient);
    const QImage gradientImage = gradient.pixmap().toImage();
    const QPoint gradientHotspot = pictura::cursor_detail::hotspotPixel(gradient);
    QVERIFY(gradientImage.valid(gradientHotspot));
    const QColor centerDot = gradientImage.pixelColor(gradientHotspot);
    QVERIFY(centerDot.alpha() > 200 && centerDot.red() < 128);

    const QCursor sampler = render(pictura::ToolId::ColorSampler);
    const QImage samplerImage = sampler.pixmap().toImage();
    const QPoint target = pictura::cursor_detail::hotspotPixel(sampler);
    QVERIFY(samplerImage.valid(target));
    QCOMPARE(samplerImage.pixelColor(target).alpha(), 0);
    const auto darkInk = [&](const QPoint& point) {
        if (!samplerImage.valid(point)) {
            return false;
        }
        const QColor ink = samplerImage.pixelColor(point);
        return ink.alpha() > 200 && ink.red() < 128;
    };
    // The target rim has dark ink at the same radius on either side of the hotspot.
    for (const QPoint axis : {QPoint(1, 0), QPoint(0, 1)}) {
        bool symmetricRim = false;
        for (int radius = 2 * dpr; radius <= 4 * dpr; ++radius) {
            const QPoint rim = axis * radius;
            if (darkInk(target + rim) && darkInk(target - rim)) {
                symmetricRim = true;
                break;
            }
        }
        QVERIFY(symmetricRim);
    }
}

void IconAssetsTest::cursorOffsetsTranslateArtwork()
{
    using pictura::cursor_detail::renderMappedCursor;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QVERIFY(writeCursorFixture(directory.path(), cursorFixture));
    const QJsonObject map = cursorFixtureBindings();

    for (const int dpr : {1, 2}) {
        const QPoint logicalHotspot(11, 12);
        const auto render = [&](const QString& id) {
            return renderMappedCursor(map, id, logicalHotspot, 0, dpr, directory.path());
        };
        const QCursor base = render(QStringLiteral("default"));
        const QCursor zero = render(QStringLiteral("zero"));
        const QCursor shifted = render(QStringLiteral("shifted"));

        QVERIFY(!base.pixmap().isNull());
        QVERIFY(!shifted.pixmap().isNull());
        QCOMPARE(base.pixmap().size(), QSize(32 * dpr, 32 * dpr));
        QCOMPARE(base.pixmap().toImage(), zero.pixmap().toImage());
        const QRect baseline = nontransparentBounds(base.pixmap().toImage());
        QCOMPARE(baseline, QRect(4 * dpr, 6 * dpr, 3 * dpr, 2 * dpr));
        QCOMPARE(nontransparentBounds(shifted.pixmap().toImage()), baseline.translated(3 * dpr, -2 * dpr));
        QCOMPARE(pictura::cursor_detail::hotspotPixel(base), logicalHotspot * dpr);
        QCOMPARE(shifted.hotSpot(), base.hotSpot());
        QCOMPARE(shifted.pixmap().devicePixelRatio(), qreal(dpr));
    }
}

// Cocoa reads a cursor hotspot in points and every other platform in pixmap
// pixels; a pixel hotspot on a Retina Mac put the pointer off the arrow (#1784).
void IconAssetsTest::cursorHotspotUsesPlatformUnits()
{
    using pictura::cursor_detail::renderMappedCursor;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QVERIFY(writeCursorFixture(directory.path(), cursorFixture));
    const QPoint logical(9, 2);
    const QCursor cursor = renderMappedCursor(cursorFixtureBindings(), QStringLiteral("default"),
                                              logical, 0, 2, directory.path());
    QVERIFY(!cursor.pixmap().isNull());
#ifdef Q_OS_MACOS
    QCOMPARE(cursor.hotSpot(), logical);
#else
    QCOMPARE(cursor.hotSpot(), logical * 2);
#endif
    QCOMPARE(pictura::cursor_detail::hotspotPixel(cursor), logical * 2);
}

// AppKit drew a cursor's lone 2x representation at a pixel per point, clipped
// to its 32 pt size, so a Retina cursor showed doubled and cut off (#1784).
void IconAssetsTest::macCursorsRenderAtOneX()
{
    using pictura::cursor_detail::cursorPixelRatio;
#ifdef Q_OS_MACOS
    QCOMPARE(cursorPixelRatio(2.0), 1.0);
    QCOMPARE(cursorPixelRatio(1.0), 1.0);
    const QCursor crosshair = pictura::cursor(QStringLiteral("cursor.crosshair"));
    QVERIFY(!crosshair.pixmap().isNull());
    QCOMPARE(crosshair.pixmap().devicePixelRatio(), 1.0);
    QCOMPARE(crosshair.pixmap().size(), QSize(32, 32));
#else
    QCOMPARE(cursorPixelRatio(2.0), 2.0);
    QCOMPARE(cursorPixelRatio(1.0), 1.0);
#endif
}

// On macOS the system shapes are Cocoa's own cursors, sized as Mac users
// expect; tool cursors and the shapes Cocoa lacks keep the library artwork, and
// every other platform keeps the library for all of them (#1784).
void IconAssetsTest::macStandardShapesUseSystemCursors()
{
    using pictura::cursor_detail::usesPlatformCursor;
    const QString cocoa = QStringLiteral("cocoa");
    for (const Qt::CursorShape shape : {Qt::ArrowCursor, Qt::PointingHandCursor,
                                        Qt::OpenHandCursor, Qt::ClosedHandCursor,
                                        Qt::IBeamCursor, Qt::CrossCursor, Qt::SizeHorCursor,
                                        Qt::SizeFDiagCursor, Qt::ForbiddenCursor}) {
        QVERIFY(usesPlatformCursor(shape, cocoa));
        QVERIFY(!usesPlatformCursor(shape, QStringLiteral("xcb")));
        QVERIFY(!usesPlatformCursor(shape, QStringLiteral("offscreen")));
    }
    for (const Qt::CursorShape shape : {Qt::SizeAllCursor, Qt::WaitCursor, Qt::BusyCursor}) {
        QVERIFY(!usesPlatformCursor(shape, cocoa));
    }
}

void IconAssetsTest::rotatedCursorOffsetKeepsHotspot()
{
    using pictura::cursor_detail::renderMappedCursor;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QVERIFY(writeCursorFixture(directory.path(), cursorFixture));
    const QJsonObject map = cursorFixtureBindings();
    const QPoint hotspot(12, 12);
    const QCursor base = renderMappedCursor(map, QStringLiteral("zero"), hotspot, 90, 2,
                                            directory.path());
    const QCursor shifted = renderMappedCursor(map, QStringLiteral("shifted"), hotspot, 90, 2,
                                               directory.path());
    QVERIFY(!base.pixmap().isNull());
    QVERIFY(!shifted.pixmap().isNull());
    QCOMPARE(nontransparentBounds(shifted.pixmap().toImage()),
             nontransparentBounds(base.pixmap().toImage()).translated(4, 6));
    QCOMPARE(pictura::cursor_detail::hotspotPixel(shifted), hotspot * 2);
}

void IconAssetsTest::workspaceCursorArrowsMatch()
{
    const auto imageFor = [](const QString& id) {
        return pictura::cursor(id, 2, 2).pixmap().toImage().convertToFormat(QImage::Format_ARGB32);
    };
    const QImage workspace = imageFor(QStringLiteral("cursor.workspace"));
    const QImage pathSelection = imageFor(QStringLiteral("tool.pathselection"));
    QVERIFY(!workspace.isNull());
    QVERIFY(!pathSelection.isNull());
    const qreal dpr = workspace.devicePixelRatio();
    const int workspaceHeight = nontransparentBounds(workspace).height();
    const int tailedHeight = nontransparentBounds(pathSelection).height();
    QVERIFY(qAbs(workspaceHeight - tailedHeight) <= qRound(dpr));
    const QString arrowId = QStringLiteral("shared-arrow");
    const QJsonObject bindings{
        {arrowId, QJsonObject{{QStringLiteral("glyph"), QStringLiteral("workspace-arrow.svg")}}}
    };
    const QPixmap reference = pictura::cursor_detail::renderMappedCursor(
        bindings, arrowId, {2, 2}, 0, dpr).pixmap();
    QVERIFY(!reference.isNull());
    const QImage sharedArrow = reference.toImage().convertToFormat(QImage::Format_ARGB32);
    const QSize arrowArea(qRound(8.5 * dpr), qRound(10 * dpr));
    const QImage arrow = sharedArrow.copy(QRect(QPoint(), arrowArea));
    const QRect arrowStem(QPoint(), QSize(qRound(5 * dpr), qRound(16 * dpr)));
    QVERIFY(nontransparentBounds(sharedArrow).height() >= qRound(14 * dpr));
    bool hasBlack = false;
    bool hasWhite = false;
    for (int y = 0; y < arrow.height(); ++y) {
        for (int x = 0; x < arrow.width(); ++x) {
            const QRgb pixel = arrow.pixel(x, y);
            hasBlack |= pixel == qRgb(0, 0, 0);
            // A thin outline can be fully white with partial coverage at 1×.
            hasWhite |= qAlpha(pixel) >= 128 && qRed(pixel) >= 240
                && qGreen(pixel) >= 240 && qBlue(pixel) >= 240;
        }
    }
    QVERIFY(hasBlack);
    QVERIFY(hasWhite);
    const QStringList compounds{QStringLiteral("tool.move"), QStringLiteral("tool.lasso"),
                                QStringLiteral("tool.patch"), QStringLiteral("tool.contentawaremove"),
                                QStringLiteral("cursor.moveSelection")};
    for (const QString& id : compounds) {
        const QImage composite = imageFor(id);
        QVERIFY2(!composite.isNull(), qPrintable(id));
        QCOMPARE(composite.copy(QRect(QPoint(), arrowArea)), arrow);
        QCOMPARE(composite.copy(arrowStem), sharedArrow.copy(arrowStem));
        QVERIFY(nontransparentBounds(composite).width() >= qRound(25 * dpr));
    }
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

PICTURA_QT_TEST_MAIN(IconAssetsTest)
#include "tst_icon_assets.moc"
