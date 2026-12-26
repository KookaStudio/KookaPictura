#include <QtTest/QtTest>
#include "api/layers_api.h"

#include <QtCore/QAbstractItemModel>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QModelIndex>
#include <QtCore/QPoint>
#include <QtCore/QRect>
#include <QtCore/QTemporaryDir>
#include <QtGui/QColor>
#include <QtGui/QIcon>
#include <QtGui/QImage>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QPalette>
#include <QtWidgets/QApplication>
#include <QtWidgets/QListView>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QTreeView>

#include <limits>

#include "frame.h"
#include "icons.h"
#include "image_view.h"
#include "panels/channels_panel.h"
#include "panels/color_panel.h"
#include "panels/layers_panel_test_access.h"
#include "panels/layer_row_delegate.h"
#include "panels/layers_panel_model.h"
#include "panels/panel_column.h"
#include "panels/panel_group.h"
#include "theme.h"
#include "toolbox.h"
#include "api/layers_bridge.h"

#include "qt_test_support.h"

namespace {

QModelIndex indexForPath(QAbstractItemModel* model, const QString& path,
                         const QModelIndex& parent = QModelIndex())
{
    if (!model) {
        return {};
    }
    for (int row = 0; row < model->rowCount(parent); ++row) {
        const QModelIndex index = model->index(row, 0, parent);
        if (index.data(pictura::PathRole).toString() == path) {
            return index;
        }
        const QModelIndex child = indexForPath(model, path, index);
        if (child.isValid()) {
            return child;
        }
    }
    return {};
}

void moveMouse(QWidget* target, const QPoint& pos, Qt::KeyboardModifiers mods)
{
    QMouseEvent event(QEvent::MouseMove, QPointF(pos), target->mapToGlobal(pos), Qt::NoButton,
                      Qt::NoButton, mods);
    QCoreApplication::sendEvent(target, &event);
}

void clickMouse(QWidget* target, const QPoint& pos, Qt::KeyboardModifiers mods)
{
    QMouseEvent press(QEvent::MouseButtonPress, QPointF(pos), target->mapToGlobal(pos),
                      Qt::LeftButton, Qt::LeftButton, mods);
    QCoreApplication::sendEvent(target, &press);
    QMouseEvent release(QEvent::MouseButtonRelease, QPointF(pos), target->mapToGlobal(pos),
                        Qt::LeftButton, Qt::NoButton, mods);
    QCoreApplication::sendEvent(target, &release);
}

// A point over the document area, clear of every column and of the workspace's
// new-column edge bands, so a drag there resolves an outside tear-off.
QPoint outsideColumnPoint(pictura::PicturaMainWindow* window)
{
    QWidget* central = window ? window->centralWidget() : nullptr;
    if (!central) {
        return QPoint(-10000, -10000);
    }
    return central->mapToGlobal(QPoint(central->width() / 2, central->height() / 2));
}

// The summed per-channel difference between two equally sized, formatted images.
qint64 imageDistance(const QImage& a, const QImage& b)
{
    if (a.size() != b.size() || a.format() != b.format()) {
        return std::numeric_limits<qint64>::max();
    }
    qint64 total = 0;
    for (int y = 0; y < a.height(); ++y) {
        for (int x = 0; x < a.width(); ++x) {
            const QRgb pa = a.pixel(x, y);
            const QRgb pb = b.pixel(x, y);
            total += qAbs(qRed(pa) - qRed(pb)) + qAbs(qGreen(pa) - qGreen(pb))
                + qAbs(qBlue(pa) - qBlue(pb)) + qAbs(qAlpha(pa) - qAlpha(pb));
        }
    }
    return total;
}

} // namespace

class PanelsParityTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void layerHoverCursor();
    void lockBadgeClickUnlocks();
    void lockBadgeShrunk();
    void badgeSizesShrunk();
    void kindBadgesHidpi();
    void shapeKindFilter();
    void maskingBackgroundConvertsIt();
    void thumbnailAdjacencyAndActiveThumb();
    void emptyGroupShowsChevron();
    void hiddenLayerShowsFadedEye();
    void eyeGutterIsFlatAndLighter();
    void selectedRowUsesFlatHighlight();
    void layerRowTextStaysLegibleInLightFamily();
    void visibilityToggleIsResponsive();
    void channelHoverAndCtrlOverlay();
    void channelRowsUseLayerSurfaces();
    void channelRowsFollowLightFamily();
    void railExpansionPreservesWidth();
    void compactStripChrome();
    void compactFlyoutClosesWhenGroupTearsOff();
    void compactFlyoutStaysOpenForTabTearOff();
    void compactFlyoutClosesWhenTabEmptiesIt();
    void iconGroupDropAppendsBelowNonLastGroup();
    void iconGroupDropAppendsBelowLastGroup();
    void iconGroupDropAppendsWithinGroup();
    void iconGroupDropBoundariesStillCreateGroups();
    void iconGroupDropIconCentreInsertsAtIndex();

private:
    bool setupLayers();
    int rowOf(const QString& path);
    void checkKindBadge(const QString& path, const QString& assetId);
    void redockAllFloats(pictura::PanelColumn* column);

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
    pictura::PictureView* view_ = nullptr;
    pictura::LayersPanel* panel_ = nullptr;
};

void PanelsParityTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void PanelsParityTest::cleanup()
{
    if (window_) {
        while (window_->activeDocumentIndex() >= 0) {
            window_->closeDocument(window_->activeDocumentIndex(), false);
        }
    }
    pictura::Theme::apply(pictura::Theme::kDefaultFamily, pictura::Theme::kDefaultLevel);
    view_ = nullptr;
    panel_ = nullptr;
}

bool PanelsParityTest::setupLayers()
{
    if (!window_->newDocument(QStringLiteral("Parity"), 16, 16, QStringLiteral("rgb"), 8,
                              QStringLiteral("white"))) {
        return false;
    }
    view_ = window_->activeView();
    panel_ = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    if (!view_ || !panel_) {
        return false;
    }
    panel_->setView(view_);
    panel_->refresh();
    return true;
}

int PanelsParityTest::rowOf(const QString& path)
{
    for (int i = 0; i < pictura::layers_api::rowCount(*view_); ++i) {
        if (pictura::layers_api::rowAt(*view_, i).path == path) {
            return i;
        }
    }
    return -1;
}

void PanelsParityTest::layerHoverCursor()
{
    QVERIFY2(setupLayers(), "layers fixture");
    const int doc = window_->activeDocumentIndex();
    window_->show();
    QTest::qWait(0);
    QTreeView* tree = panel_->findChild<QTreeView*>();
    QVERIFY(tree != nullptr);
    QWidget* viewport = tree->viewport();

    const QString path = pictura::layers_api::rowAt(*view_, 0).path;
    const QRect row = layersTest(*panel_).rowViewportRectForTest(path);
    QVERIFY(row.isValid());
    moveMouse(viewport, row.center(), Qt::NoModifier);
    QVERIFY(viewport->cursor() == pictura::cursor(Qt::PointingHandCursor));

    // Off every row: the default arrow.
    moveMouse(viewport, QPoint(row.center().x(), viewport->height() - 2), Qt::NoModifier);
    QVERIFY(viewport->cursor() == pictura::cursor(Qt::ArrowCursor));

    // Leaving the viewport restores the inherited cursor.
    QEvent leave(QEvent::Leave);
    QCoreApplication::sendEvent(viewport, &leave);
    QCOMPARE(viewport->cursor().shape(), Qt::ArrowCursor);
    window_->closeDocument(doc, false);
}

void PanelsParityTest::lockBadgeClickUnlocks()
{
    QVERIFY2(setupLayers(), "lock fixture");
    const int doc = window_->activeDocumentIndex();
    const QString path = view_->add_layer_in(QString());
    QVERIFY(!path.isEmpty());
    QCOMPARE(pictura::layers_api::rowAt(*view_, rowOf(path)).kind, QStringLiteral("pixel"));
    view_->set_active_layer(path);
    QCOMPARE(view_->set_layers_lock(QStringList{path}, QStringLiteral("position"), true), 1);
    QVERIFY((pictura::layers_api::rowAt(*view_, rowOf(path)).lockBits & 0x04) != 0);

    panel_->setView(view_);
    panel_->selectPaths({path}, path);
    panel_->refresh();
    window_->show();
    QTest::qWait(0);

    QVERIFY2(layersTest(*panel_).clickLockBadgeForTest(path), "lock badge click");
    QCoreApplication::processEvents();
    QCOMPARE(pictura::layers_api::rowAt(*view_, rowOf(path)).lockBits, 0);
    window_->closeDocument(doc, false);
}

void PanelsParityTest::lockBadgeShrunk()
{
    QVERIFY2(setupLayers(), "lock size fixture");
    const int doc = window_->activeDocumentIndex();
    const QString path = view_->add_layer_in(QString());
    view_->set_active_layer(path);
    view_->set_layers_lock(QStringList{path}, QStringLiteral("position"), true);
    panel_->refresh();
    auto* delegate = static_cast<pictura::LayerRowDelegate*>(layersTest(*panel_).itemDelegateForTest());
    QVERIFY(delegate != nullptr);
    QTreeView* tree = panel_->findChild<QTreeView*>();
    const QModelIndex index = indexForPath(tree->model(), path);
    const int expected = qMax(8, qRound(delegate->thumbnailSize() * (2.0 / 3.0) * 0.8));
    QCOMPARE(delegate->lockRect(tree->visualRect(index)).width(), expected);
    QVERIFY(expected < delegate->thumbnailSize() * 2 / 3);
    window_->closeDocument(doc, false);
}

// The fx badge and clipping-mask glyph shrink with the lock badge (20% off the
// old thumbnail-derived sides), documented in the layers-panel spec.
void PanelsParityTest::badgeSizesShrunk()
{
    QVERIFY2(setupLayers(), "badge size fixture");
    const int doc = window_->activeDocumentIndex();
    auto* delegate = static_cast<pictura::LayerRowDelegate*>(layersTest(*panel_).itemDelegateForTest());
    QVERIFY(delegate != nullptr);
    const int thumb = delegate->thumbnailSize();
    QVERIFY(thumb > 0);
    QCOMPARE(delegate->fxBadgeSide(), qMax(10, qRound(qMax(12, thumb) * 0.8)));
    const int oldClip = qMax(10, thumb - 8);
    QCOMPARE(delegate->clipGlyphSide(), qMax(8, qRound(oldClip * 0.8)));
    QVERIFY(delegate->fxBadgeSide() < thumb);
    QVERIFY(delegate->clipGlyphSide() < oldClip);
    window_->closeDocument(doc, false);
}

// Issue #1201: a shape or smart-object row's lower-right kind badge is painted
// from a pixmap at the painter's device pixel ratio, so it stays crisp on a
// high-density display instead of being upscaled from a logical-size pixmap.
void PanelsParityTest::kindBadgesHidpi()
{
    QVERIFY2(setupLayers(), "hidpi badge fixture");
    const int doc = window_->activeDocumentIndex();

    const QString smart = view_->add_layer_in(QString());
    QVERIFY(!smart.isEmpty());
    QVERIFY2(view_->convert_to_smart_object(smart), "convert to smart object");

    pictura::ShapeSpec square{};
    square.kind = 0;
    square.boxed = true;
    square.x0 = 2;
    square.y0 = 2;
    square.x1 = 8;
    square.y1 = 8;
    const QString shape = pictura::shape_add_layer(*view_, square, 0xffff0000u);
    QVERIFY(!shape.isEmpty());

    panel_->refresh();
    window_->show();
    QTest::qWait(0);

    // The active-thumbnail brackets paint after the badge; clear the selection
    // so the badge corner holds only the base fill and the badge.
    if (auto* tree = panel_->findChild<QTreeView*>()) {
        tree->clearSelection();
    }

    checkKindBadge(smart, QStringLiteral("layers.kindSmartObject"));
    checkKindBadge(shape, QStringLiteral("layers.kindShape"));
    window_->closeDocument(doc, false);
}

void PanelsParityTest::shapeKindFilter()
{
    QVERIFY(setupLayers());
    QVERIFY(view_->add_adjustment(QStringLiteral("levels")));
    pictura::ShapeSpec square{};
    square.kind = 0;
    square.boxed = true;
    square.x0 = 2;
    square.y0 = 2;
    square.x1 = 8;
    square.y1 = 8;
    const QString shape = pictura::shape_add_layer(*view_, square, 0xffff0000u);
    QVERIFY(!shape.isEmpty());
    panel_->refresh();
    layersTest(*panel_).setFilterKindForTest({}, true);

    QToolButton* shapeButton = nullptr;
    for (auto* button : panel_->findChildren<QToolButton*>()) {
        const QString key = button->property("kindKey").toString();
        QVERIFY(key != QLatin1String("background"));
        if (key == QLatin1String("shape")) {
            shapeButton = button;
        }
    }
    QVERIFY(shapeButton != nullptr);
    shapeButton->click();
    QCOMPARE(layersTest(*panel_).visiblePathsForTest(), QStringList{shape});
}

void PanelsParityTest::checkKindBadge(const QString& path, const QString& assetId)
{
    auto* tree = panel_->findChild<QTreeView*>();
    auto* delegate = static_cast<pictura::LayerRowDelegate*>(layersTest(*panel_).itemDelegateForTest());
    QVERIFY(tree != nullptr);
    QVERIFY(delegate != nullptr);
    const QModelIndex index = indexForPath(tree->model(), path);
    QVERIFY2(index.isValid(), qPrintable(path));
    const QRect vr = tree->visualRect(index);
    QVERIFY(vr.isValid());
    const QRect corner = delegate->kindBadgeRect(QRect(0, 0, vr.width(), vr.height()), index);
    QVERIFY2(!corner.isEmpty(), qPrintable(assetId));

    const qreal dpr = 2.0;
    const QImage row = layersTest(*panel_).rowImageForTest(path, dpr);
    QVERIFY(!row.isNull());
    QImage flat = row;
    flat.setDevicePixelRatio(1.0);
    const QRect device(qRound(corner.x() * dpr), qRound(corner.y() * dpr),
                       qRound(corner.width() * dpr), qRound(corner.height() * dpr));
    const QImage actual = flat.copy(device);
    QCOMPARE(actual.size(), device.size());

    // Two references for the same corner: the badge drawn from a 2x pixmap and
    // the badge drawn from a 1x pixmap upscaled to 2x. The painted badge must
    // be closer to the crisp one.
    const QColor base(128, 128, 128);
    const QIcon badge = pictura::icon(assetId);
    const auto reference = [&](qreal badgeDpr) {
        QImage image(device.size(), QImage::Format_ARGB32_Premultiplied);
        image.setDevicePixelRatio(dpr);
        image.fill(base);
        QPainter painter(&image);
        painter.drawPixmap(QRect(0, 0, corner.width(), corner.height()),
                           badge.pixmap(corner.size(), badgeDpr));
        painter.end();
        return image;
    };
    const QImage crisp = reference(dpr);
    const QImage blurred = reference(1.0);
    QVERIFY2(imageDistance(actual, crisp) < imageDistance(actual, blurred),
             qPrintable(QStringLiteral("%1 badge is rendered at the screen DPR").arg(assetId)));
}

void PanelsParityTest::maskingBackgroundConvertsIt()
{
    const bool created = window_->newDocument(QStringLiteral("BgMask"), 16, 16,
                                              QStringLiteral("rgb"), 8, QStringLiteral("white"));
    QVERIFY(created);
    view_ = window_->activeView();
    panel_ = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(view_ && panel_);

    QImage opaque(16, 16, QImage::Format_RGB32);
    opaque.fill(QColor(200, 30, 30));
    const QString file = QDir::tempPath() + QStringLiteral("/pictura_bg_mask.png");
    QVERIFY(opaque.save(file));
    QVERIFY(view_->open_image(file));
    QFile::remove(file);

    const QString bg = pictura::layers_api::rowAt(*view_, 0).path;
    QCOMPARE(pictura::layers_api::rowAt(*view_, rowOf(bg)).kind, QStringLiteral("background"));
    panel_->setView(view_);
    panel_->selectPaths({bg}, bg);
    panel_->refresh();

    auto* maskButton = panel_->findChild<QToolButton*>(QStringLiteral("layersStripMask"));
    QVERIFY(maskButton != nullptr);
    maskButton->click();
    QCoreApplication::processEvents();

    QVERIFY2(pictura::layers_api::rowAt(*view_, rowOf(bg)).kind != QStringLiteral("background"),
             "Background converted to a regular layer");
    QCOMPARE(pictura::layers_api::rowAt(*view_, rowOf(bg)).lockBits, 0);
    QVERIFY2(pictura::layers_api::rowAt(*view_, rowOf(bg)).hasMask, "mask added");
    window_->closeDocument(window_->activeDocumentIndex(), false);
}

void PanelsParityTest::thumbnailAdjacencyAndActiveThumb()
{
    QVERIFY2(setupLayers(), "thumb fixture");
    const int doc = window_->activeDocumentIndex();
    const QString path = view_->add_layer_in(QString());
    view_->set_active_layer(path);
    QVERIFY2(pictura::layer_mask_add(*view_, QStringLiteral("reveal-all")), "raster mask");
    QVERIFY2(pictura::vector_mask_add(*view_, QStringLiteral("reveal-all")), "vector mask");

    panel_->setView(view_);
    panel_->selectPaths({path}, path);
    panel_->refresh();
    window_->show();
    QTest::qWait(0);

    QTreeView* tree = panel_->findChild<QTreeView*>();
    auto* delegate = static_cast<pictura::LayerRowDelegate*>(layersTest(*panel_).itemDelegateForTest());
    QVERIFY(tree && delegate);
    const QModelIndex index = indexForPath(tree->model(), path);
    QVERIFY(index.isValid());
    const QRect vr = tree->visualRect(index);

    const QRect image = delegate->thumbRect(vr, index);
    const QRect maskLink = delegate->linkGlyphRect(vr, index);
    const QRect mask = delegate->maskThumbRect(vr, index);
    const QRect vectorLink = delegate->vectorLinkGlyphRect(vr, index);
    const QRect vector = delegate->vectorMaskThumbRect(vr, index);
    const QRect name = delegate->nameRect(vr, index);
    QVERIFY(!image.isEmpty() && !maskLink.isEmpty() && !mask.isEmpty());
    QVERIFY(!vectorLink.isEmpty() && !vector.isEmpty());
    QVERIFY(maskLink.left() >= image.right());
    QVERIFY(mask.left() > maskLink.left());
    QVERIFY(vectorLink.left() >= mask.right());
    QVERIFY(vector.left() > vectorLink.left());
    QVERIFY(name.left() >= vector.right());

    QWidget* viewport = tree->viewport();
    auto* colors = window_->findChild<pictura::ColorState*>();
    auto* toolbox = window_->findChild<pictura::Toolbox*>();
    QVERIFY(colors && toolbox);

    // A mask/vector click also selects the row and refreshes the model, so the
    // index is re-fetched after each click rather than reused.
    const QColor imageFg(200, 40, 40);
    const QColor imageBg(20, 90, 200);
    clickMouse(viewport, delegate->thumbRect(tree->visualRect(index), index).center(),
               Qt::NoModifier);
    QCOMPARE(indexForPath(tree->model(), path).data(pictura::ActiveThumbRole).toInt(),
             pictura::ActiveThumbContent);
    colors->setForeground(imageFg);
    colors->setBackground(imageBg);

    const QModelIndex beforeMask = indexForPath(tree->model(), path);
    clickMouse(viewport,
               delegate->maskThumbRect(tree->visualRect(beforeMask), beforeMask).center(),
               Qt::NoModifier);
    QCOMPARE(indexForPath(tree->model(), path).data(pictura::ActiveThumbRole).toInt(),
             pictura::ActiveThumbMask);
    toolbox->resetForegroundBackground();
    QCOMPARE(colors->foreground(), QColor(Qt::white));
    QCOMPARE(colors->background(), QColor(Qt::black));

    const QModelIndex afterMask = indexForPath(tree->model(), path);
    clickMouse(viewport, delegate->vectorMaskThumbRect(tree->visualRect(afterMask), afterMask).center(),
               Qt::NoModifier);
    QCOMPARE(indexForPath(tree->model(), path).data(pictura::ActiveThumbRole).toInt(),
             pictura::ActiveThumbMask | pictura::ActiveThumbVector);
    // The vector click keeps the raster target and its mask colour pair.
    QCOMPARE(colors->foreground(), QColor(Qt::white));
    QCOMPARE(colors->background(), QColor(Qt::black));

    const QModelIndex afterVector = indexForPath(tree->model(), path);
    clickMouse(viewport, delegate->thumbRect(tree->visualRect(afterVector), afterVector).center(),
               Qt::NoModifier);
    QCOMPARE(indexForPath(tree->model(), path).data(pictura::ActiveThumbRole).toInt(),
             pictura::ActiveThumbContent | pictura::ActiveThumbVector);
    QCOMPARE(colors->foreground(), imageFg);
    QCOMPARE(colors->background(), imageBg);
    window_->closeDocument(doc, false);
}

void PanelsParityTest::emptyGroupShowsChevron()
{
    QVERIFY2(setupLayers(), "group fixture");
    const int doc = window_->activeDocumentIndex();
    const QString group = view_->add_group_in(QString());
    QVERIFY(!group.isEmpty());
    QCOMPARE(pictura::layers_api::rowAt(*view_, rowOf(group)).childCount, 0);
    QVERIFY2(pictura::layers_api::rowAt(*view_, rowOf(group)).expandable, "empty group is expandable");
    panel_->refresh();
    QTreeView* tree = panel_->findChild<QTreeView*>();
    const QModelIndex index = indexForPath(tree->model(), group);
    QVERIFY(index.isValid());
    QVERIFY2(index.data(pictura::ExpandableRole).toBool(), "group row reserves the chevron");
    QCOMPARE(index.data(pictura::KindRole).toString(), QStringLiteral("group"));
    window_->closeDocument(doc, false);
}

void PanelsParityTest::visibilityToggleIsResponsive()
{
    QVERIFY2(setupLayers(), "visibility fixture");
    const int doc = window_->activeDocumentIndex();
    const QString path = view_->add_layer_in(QString());
    panel_->setView(view_);
    panel_->selectPaths({path}, path);
    panel_->refresh();
    window_->show();
    QTest::qWait(0);

    QTreeView* tree = panel_->findChild<QTreeView*>();
    QVERIFY(tree != nullptr);
    QWidget* viewport = tree->viewport();
    const int r = rowOf(path);
    const bool before = pictura::layers_api::rowAt(*view_, r).visible;
    const QRect row = layersTest(*panel_).rowViewportRectForTest(path);
    QVERIFY(row.isValid());

    // Two quick toggles without pumping the event loop: the in-place model
    // patch must let the second click read the first's value.
    clickMouse(viewport, QPoint(row.left() + 2, row.center().y()), Qt::NoModifier);
    clickMouse(viewport, QPoint(row.left() + 2, row.center().y()), Qt::NoModifier);
    QCOMPARE(pictura::layers_api::rowAt(*view_, r).visible, before);
    window_->closeDocument(doc, false);
}

void PanelsParityTest::channelHoverAndCtrlOverlay()
{
    QVERIFY(window_->newDocument(QStringLiteral("Chan"), 16, 16, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    view_ = window_->activeView();
    auto* panel = window_->findChild<pictura::ChannelsPanel*>(QStringLiteral("channelsPanel"));
    QVERIFY(view_ && panel);
    panel->setView(view_);
    panel->refresh();
    window_->show();
    QTest::qWait(0);

    QVERIFY(panel->hoverChannelForTest(0, Qt::NoModifier)
            == pictura::cursor(Qt::PointingHandCursor));
    QVERIFY2(!panel->ctrlOverlayVisibleForTest(), "no overlay without Ctrl");
    QVERIFY(panel->hoverChannelForTest(0, Qt::ControlModifier)
            == pictura::cursor(Qt::PointingHandCursor));
    QVERIFY2(panel->ctrlOverlayVisibleForTest(), "Ctrl shows the select-all overlay");
    panel->hoverChannelForTest(0, Qt::NoModifier);
    QVERIFY2(!panel->ctrlOverlayVisibleForTest(), "releasing Ctrl hides the overlay");
}

void PanelsParityTest::channelRowsUseLayerSurfaces()
{
    QVERIFY(window_->newDocument(QStringLiteral("ChanStyle"), 16, 16, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    view_ = window_->activeView();
    auto* panel = window_->findChild<pictura::ChannelsPanel*>(QStringLiteral("channelsPanel"));
    QVERIFY(view_ && panel);
    panel->setView(view_);
    panel->refresh();

    const QColor base = panel->palette().color(QPalette::Window);
    QCOMPARE(panel->rowSurfaceForTest(0).rgba(), pictura::Theme::shade(base, 3).rgba());
    QCOMPARE(panel->rowSurfaceForTest(1).rgba(), pictura::Theme::shade(base, 3).rgba());

    auto* list = panel->findChild<QListView*>(QStringLiteral("channelList"));
    QVERIFY(list);
    list->setCurrentIndex(list->model()->index(1, 0));
    QCOMPARE(panel->rowSurfaceForTest(1).rgba(), pictura::Theme::shade(base, 3).rgba());
    QCOMPARE(panel->rowSurfaceForTest(0).rgba(), pictura::Theme::shade(base, 1).rgba());
}

void PanelsParityTest::channelRowsFollowLightFamily()
{
    QVERIFY(window_->newDocument(QStringLiteral("ChanLight"), 16, 16, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    view_ = window_->activeView();
    auto* panel = window_->findChild<pictura::ChannelsPanel*>(QStringLiteral("channelsPanel"));
    QVERIFY(view_ && panel);
    panel->setView(view_);
    panel->refresh();

    pictura::Theme::apply(pictura::Theme::ThemeFamily::Light, pictura::Theme::kDefaultLevel);
    const QColor base = panel->palette().color(QPalette::Window);
    QVERIFY2(base.lightness() > 180, "the panel carries the light window");

    QCOMPARE(panel->rowSurfaceForTest(0).rgba(), pictura::Theme::contrastShade(base, 3).rgba());
    QCOMPARE(panel->rowSurfaceForTest(1).rgba(), pictura::Theme::contrastShade(base, 3).rgba());

    auto* list = panel->findChild<QListView*>(QStringLiteral("channelList"));
    QVERIFY(list);
    list->setCurrentIndex(list->model()->index(1, 0));
    QCOMPARE(panel->rowSurfaceForTest(1).rgba(), pictura::Theme::contrastShade(base, 3).rgba());
    QCOMPARE(panel->rowSurfaceForTest(0).rgba(), pictura::Theme::contrastShade(base, 1).rgba());
    QVERIFY2(panel->rowSurfaceForTest(1).lightness() < panel->rowSurfaceForTest(0).lightness(),
             "the selected channel row steps darker than the rest");
    QVERIFY2(panel->rowTextColorForTest(0).lightness() < 96
                 && panel->rowTextColorForTest(1).lightness() < 96,
             "the channel names follow the light family's dark text");
}

void PanelsParityTest::railExpansionPreservesWidth()
{
    window_->resize(1200, 800);
    window_->show();
    auto* column = window_->restoreLegacyDefaultForTest();
    QVERIFY(column);
    QTRY_VERIFY(column->isVisible());
    const int floor = column->minimumWidth();
    const int wide = pictura::PanelColumn::maxNormalWidth();
    QVERIFY(wide > floor + 1);
    column->setPreferredWidth(wide);
    QTRY_COMPARE(column->width(), wide);

    auto* toggle = column->panelColumnToggle();
    toggle->click();
    QTRY_VERIFY(column->width() < floor);
    QCOMPARE(column->persistedWidth(), wide);
    toggle->click();
    QTRY_COMPARE(column->width(), wide);
    QCOMPARE(column->persistedWidth(), wide);

    toggle->click();
    QTRY_VERIFY(column->width() < floor);
    const int restored = (floor + wide) / 2;
    column->setRestoredWidth(restored);
    toggle->click();
    QTRY_COMPARE(column->width(), restored);
    QCOMPARE(column->persistedWidth(), restored);
}

void PanelsParityTest::compactStripChrome()
{
    window_->resize(1100, 700);
    window_->show();
    auto* column = window_->restoreLegacyDefaultForTest();
    QVERIFY(column);
    column->setRailMode(true);
    QTRY_VERIFY(column->iconStripVisibleForTest());
    QVERIFY(column->dividerCountForTest() >= 1);
    column->setMinimumWidth(320);
    QTRY_VERIFY(column->iconLabelsShownForTest());
    column->setMinimumWidth(0);
    QCOMPARE(column->flyoutSideForTest(), QStringLiteral("left"));
    QVERIFY(column->openIconFlyoutForTest(QStringLiteral("layersPanel")));
    QTRY_VERIFY(column->iconFlyoutVisibleForTest());
    QCOMPARE(column->flyoutHeaderTitleForTest(), QStringLiteral("Layers"));
    QVERIFY(column->flyoutHeaderCloseForTest());
    QCOMPARE(column->activeIconNameForTest(), QStringLiteral("layersPanel"));
    QVERIFY(column->triggerFlyoutCloseForTest());
    QTRY_VERIFY(!column->iconFlyoutVisibleForTest());
    QVERIFY(column->activeIconNameForTest().isEmpty());
    QVERIFY(column->groupForPanel(QStringLiteral("layersPanel")));
    column->setRailMode(false);
}

void PanelsParityTest::iconGroupDropAppendsBelowNonLastGroup()
{
    window_->resize(1100, 700);
    window_->show();
    QTest::qWait(0);
    pictura::PanelColumn* column = window_->restoreLegacyDefaultForTest();
    QVERIFY(column != nullptr);
    QTest::qWait(0);
    column->setRailMode(true);
    QTest::qWait(0);

    pictura::PanelGroup* target = column->groupForPanel(QStringLiteral("colorPanel"));
    QVERIFY(target != nullptr);
    QCOMPARE(target->panels().last()->objectName(), QStringLiteral("stylesPanel"));
    pictura::PanelGroup* source = column->groupForPanel(QStringLiteral("channelsPanel"));
    QVERIFY(source != nullptr);
    QVERIFY(source != target);
    const int groupsBefore = column->compactStripGroupOrderForTest().size();
    const int countBefore = target->titleCountForTest();

    const QPoint point = column->stripEntryPointForTest(QStringLiteral("stylesPanel"), 2);
    QVERIFY(!point.isNull());
    QVERIFY(column->beginStripDragForTest(QStringLiteral("channelsPanel")));
    column->dragToForTest(point);
    QVERIFY2(column->dropIndicatorVisibleForTest(), "the append target draws an indicator");
    QCOMPARE(column->dropIndexForTest(), countBefore);
    const QRect indicator = column->dropIndicatorGlobalGeometryForTest();
    QVERIFY2(indicator.top() >= point.y() - 1, "the line sits at or below the last icon");
    QVERIFY(column->dropForTest(point));
    QCoreApplication::processEvents();

    QVERIFY(column->groupForPanel(QStringLiteral("channelsPanel")) == target);
    QCOMPARE(target->panels().last()->objectName(), QStringLiteral("channelsPanel"));
    QCOMPARE(column->compactStripGroupOrderForTest().size(), groupsBefore);
    QCOMPARE(target->titleCountForTest(), countBefore + 1);

    column->setRailMode(false);
    QCoreApplication::processEvents();
}

void PanelsParityTest::iconGroupDropAppendsBelowLastGroup()
{
    window_->resize(1100, 700);
    window_->show();
    QTest::qWait(0);
    pictura::PanelColumn* column = window_->restoreLegacyDefaultForTest();
    QVERIFY(column != nullptr);
    QTest::qWait(0);
    column->setRailMode(true);
    QTest::qWait(0);

    pictura::PanelGroup* target = column->groupForPanel(QStringLiteral("navigatorPanel"));
    QVERIFY(target != nullptr);
    const QString lastIcon = column->stripOrderForTest().last();
    QVERIFY(!lastIcon.isEmpty());
    QCOMPARE(column->groupForPanel(lastIcon), target);
    QCOMPARE(target->panels().last()->objectName(), lastIcon);
    pictura::PanelGroup* source = column->groupForPanel(QStringLiteral("channelsPanel"));
    QVERIFY(source != nullptr);
    QVERIFY(source != target);
    const int groupsBefore = column->compactStripGroupOrderForTest().size();
    const int countBefore = target->titleCountForTest();

    const QPoint point = column->stripEntryPointForTest(lastIcon, 2);
    QVERIFY2(!point.isNull(), qPrintable(lastIcon));
    QVERIFY(column->beginStripDragForTest(QStringLiteral("channelsPanel")));
    column->dragToForTest(point);
    QCOMPARE(column->dropIndexForTest(), countBefore);
    QVERIFY(column->dropForTest(point));
    QCoreApplication::processEvents();

    QVERIFY(column->groupForPanel(QStringLiteral("channelsPanel")) == target);
    QCOMPARE(target->panels().last()->objectName(), QStringLiteral("channelsPanel"));
    QCOMPARE(column->compactStripGroupOrderForTest().size(), groupsBefore);

    column->setRailMode(false);
    QCoreApplication::processEvents();
}

void PanelsParityTest::iconGroupDropAppendsWithinGroup()
{
    window_->resize(1100, 700);
    window_->show();
    QTest::qWait(0);
    pictura::PanelColumn* column = window_->restoreLegacyDefaultForTest();
    QVERIFY(column != nullptr);
    QTest::qWait(0);
    column->setRailMode(true);
    QTest::qWait(0);

    pictura::PanelGroup* target = column->groupForPanel(QStringLiteral("colorPanel"));
    QVERIFY(target != nullptr);
    QCOMPARE(target->panels().first()->objectName(), QStringLiteral("colorPanel"));
    QCOMPARE(target->panels().last()->objectName(), QStringLiteral("stylesPanel"));
    const int groupsBefore = column->compactStripGroupOrderForTest().size();
    const int countBefore = target->titleCountForTest();

    const QPoint point = column->stripEntryPointForTest(QStringLiteral("stylesPanel"), 2);
    QVERIFY(!point.isNull());
    QVERIFY(column->beginStripDragForTest(QStringLiteral("colorPanel")));
    column->dragToForTest(point);
    QCOMPARE(column->dropIndexForTest(), countBefore);
    QVERIFY(column->dropForTest(point));
    QCoreApplication::processEvents();

    QCOMPARE(target->panels().at(0)->objectName(), QStringLiteral("swatchesPanel"));
    QCOMPARE(target->panels().at(1)->objectName(), QStringLiteral("stylesPanel"));
    QCOMPARE(target->panels().last()->objectName(), QStringLiteral("colorPanel"));
    QCOMPARE(target->titleCountForTest(), countBefore);
    QCOMPARE(column->compactStripGroupOrderForTest().size(), groupsBefore);

    column->setRailMode(false);
    QCoreApplication::processEvents();
}

void PanelsParityTest::iconGroupDropBoundariesStillCreateGroups()
{
    window_->resize(1100, 700);
    window_->show();
    QTest::qWait(0);
    pictura::PanelColumn* column = window_->restoreLegacyDefaultForTest();
    QVERIFY(column != nullptr);
    QTest::qWait(0);
    column->setRailMode(true);
    QTest::qWait(0);

    const int groupsBefore = column->compactStripGroupOrderForTest().size();
    const QPoint divider = column->compactStripBoundaryPointForTest(1);
    QVERIFY(!divider.isNull());
    QVERIFY(column->beginStripDragForTest(QStringLiteral("channelsPanel")));
    column->dragToForTest(divider);
    QVERIFY(column->dropForTest(divider));
    QCoreApplication::processEvents();

    QCOMPARE(column->compactStripGroupOrderForTest().size(), groupsBefore + 1);
    pictura::PanelGroup* between = column->groupForPanel(QStringLiteral("channelsPanel"));
    QVERIFY(between != nullptr);
    QCOMPARE(between->titleCountForTest(), 1);
    QCOMPARE(column->compactStripGroupOrderForTest().indexOf(between->objectName()), 1);

    const int count = column->compactStripGroupOrderForTest().size();
    const QPoint below = column->compactStripBoundaryPointForTest(count);
    QVERIFY(!below.isNull());
    QVERIFY(column->beginStripDragForTest(QStringLiteral("colorPanel")));
    column->dragToForTest(below);
    QVERIFY(column->dropForTest(below));
    QCoreApplication::processEvents();

    QCOMPARE(column->compactStripGroupOrderForTest().size(), groupsBefore + 2);
    pictura::PanelGroup* end = column->groupForPanel(QStringLiteral("colorPanel"));
    QVERIFY(end != nullptr);
    QCOMPARE(end->titleCountForTest(), 1);
    QCOMPARE(column->compactStripGroupOrderForTest().last(), end->objectName());

    const QPoint above = column->compactStripBoundaryPointForTest(0);
    QVERIFY(!above.isNull());
    QVERIFY(column->beginStripDragForTest(QStringLiteral("swatchesPanel")));
    column->dragToForTest(above);
    QVERIFY(column->dropForTest(above));
    QCoreApplication::processEvents();

    QCOMPARE(column->compactStripGroupOrderForTest().size(), groupsBefore + 3);
    pictura::PanelGroup* top = column->groupForPanel(QStringLiteral("swatchesPanel"));
    QVERIFY(top != nullptr);
    QCOMPARE(top->titleCountForTest(), 1);
    QCOMPARE(column->compactStripGroupOrderForTest().first(), top->objectName());

    column->setRailMode(false);
    QCoreApplication::processEvents();
}

void PanelsParityTest::iconGroupDropIconCentreInsertsAtIndex()
{
    window_->resize(1100, 700);
    window_->show();
    QTest::qWait(0);
    pictura::PanelColumn* column = window_->restoreLegacyDefaultForTest();
    QVERIFY(column != nullptr);
    QTest::qWait(0);
    column->setRailMode(true);
    QTest::qWait(0);

    pictura::PanelGroup* target = column->groupForPanel(QStringLiteral("colorPanel"));
    QVERIFY(target != nullptr);
    const int targetIndex = target->indexOfPanel(QStringLiteral("swatchesPanel"));
    QVERIFY(targetIndex >= 0);
    pictura::PanelGroup* source = column->groupForPanel(QStringLiteral("channelsPanel"));
    QVERIFY(source != nullptr);
    QVERIFY(source != target);
    const int groupsBefore = column->compactStripGroupOrderForTest().size();

    const QPoint point = column->stripEntryPointForTest(QStringLiteral("swatchesPanel"), 0);
    QVERIFY(!point.isNull());
    QVERIFY(column->beginStripDragForTest(QStringLiteral("channelsPanel")));
    column->dragToForTest(point);
    QCOMPARE(column->dropIndexForTest(), targetIndex);
    QVERIFY(column->dropForTest(point));
    QCoreApplication::processEvents();

    QVERIFY(column->groupForPanel(QStringLiteral("channelsPanel")) == target);
    QCOMPARE(target->indexOfPanel(QStringLiteral("channelsPanel")), targetIndex);
    QCOMPARE(target->indexOfPanel(QStringLiteral("swatchesPanel")), targetIndex + 1);
    QCOMPARE(column->compactStripGroupOrderForTest().size(), groupsBefore);

    column->setRailMode(false);
    QCoreApplication::processEvents();
}

void PanelsParityTest::redockAllFloats(pictura::PanelColumn* column)
{
    for (int i = 0; i < 8 && column->floatCountForTest() > 0; ++i) {
        if (!column->redockForTest(0, 0)) {
            break;
        }
        QCoreApplication::processEvents();
    }
}

void PanelsParityTest::compactFlyoutClosesWhenGroupTearsOff()
{
    window_->resize(1100, 700);
    window_->show();
    QTest::qWait(0);
    pictura::PanelColumn* column = window_->columnForPanel(QStringLiteral("layersPanel"));
    QVERIFY(column != nullptr);
    column->setRailMode(true);
    QTest::qWait(0);

    QVERIFY(column->openIconFlyoutForTest(QStringLiteral("layersPanel")));
    QVERIFY(column->iconFlyoutVisibleForTest());
    pictura::PanelGroup* group = column->groupForPanel(QStringLiteral("layersPanel"));
    QVERIFY(group != nullptr);
    QStringList expected;
    for (QWidget* panel : group->panels()) {
        if (panel) {
            expected << panel->objectName();
        }
    }
    QVERIFY(expected.contains(QStringLiteral("layersPanel")));

    const int before = column->floatCountForTest();
    const QPoint outside = outsideColumnPoint(window_.get());
    QVERIFY(column->beginGroupDragForTest(QStringLiteral("layersPanel")));
    column->dragToForTest(outside);
    QVERIFY(column->dropForTest(outside));
    QCoreApplication::processEvents();

    QVERIFY2(!column->iconFlyoutVisibleForTest(), "the empty flyout is closed");
    QCOMPARE(column->floatCountForTest(), before + 1);
    QCOMPARE(column->floatPanelNamesForTest(column->floatCountForTest() - 1), expected);
    QVERIFY(column->groupForPanel(QStringLiteral("layersPanel")) == nullptr);

    redockAllFloats(column);
    column->setRailMode(false);
    QCoreApplication::processEvents();
}

void PanelsParityTest::compactFlyoutStaysOpenForTabTearOff()
{
    window_->resize(1100, 700);
    window_->show();
    QTest::qWait(0);
    pictura::PanelColumn* column = window_->columnForPanel(QStringLiteral("layersPanel"));
    QVERIFY(column != nullptr);
    column->setRailMode(true);
    QTest::qWait(0);

    QVERIFY(column->openIconFlyoutForTest(QStringLiteral("layersPanel")));
    QVERIFY(column->iconFlyoutVisibleForTest());
    pictura::PanelGroup* group = column->groupForPanel(QStringLiteral("layersPanel"));
    QVERIFY(group != nullptr);
    QVERIFY(group->containsPanel(QStringLiteral("channelsPanel")));

    const int before = column->floatCountForTest();
    const QPoint outside = outsideColumnPoint(window_.get());
    QVERIFY(column->beginTabDragForTest(QStringLiteral("channelsPanel")));
    column->dragToForTest(outside);
    QVERIFY(column->dropForTest(outside));
    QCoreApplication::processEvents();

    QVERIFY2(column->iconFlyoutVisibleForTest(), "the flyout keeps the remaining panels");
    QCOMPARE(column->iconFlyoutGroupForTest(), group);
    QVERIFY(group->containsPanel(QStringLiteral("layersPanel")));
    QVERIFY(group->containsPanel(QStringLiteral("pathsPanel")));
    QVERIFY(!group->containsPanel(QStringLiteral("channelsPanel")));
    QCOMPARE(column->floatCountForTest(), before + 1);
    QCOMPARE(column->floatPanelNamesForTest(column->floatCountForTest() - 1),
             QStringList{QStringLiteral("channelsPanel")});

    QVERIFY(column->triggerFlyoutCloseForTest());
    QCoreApplication::processEvents();
    redockAllFloats(column);
    column->setRailMode(false);
    QCoreApplication::processEvents();
}

void PanelsParityTest::compactFlyoutClosesWhenTabEmptiesIt()
{
    window_->resize(1100, 700);
    window_->show();
    QTest::qWait(0);
    pictura::PanelColumn* column = window_->columnForPanel(QStringLiteral("historyPanel"));
    QVERIFY(column != nullptr);
    column->setRailMode(true);
    QVERIFY(column->showPanel(QStringLiteral("historyPanel"), true));
    QTest::qWait(0);

    QVERIFY(column->openIconFlyoutForTest(QStringLiteral("historyPanel")));
    QVERIFY(column->iconFlyoutVisibleForTest());
    pictura::PanelGroup* group = column->groupForPanel(QStringLiteral("historyPanel"));
    QVERIFY(group != nullptr);
    QCOMPARE(static_cast<int>(group->visibleTitles().size()), 1);

    const int before = column->floatCountForTest();
    const QPoint outside = outsideColumnPoint(window_.get());
    QVERIFY(column->beginTabDragForTest(QStringLiteral("historyPanel")));
    column->dragToForTest(outside);
    QVERIFY(column->dropForTest(outside));
    QCoreApplication::processEvents();

    QVERIFY2(!column->iconFlyoutVisibleForTest(), "the emptied flyout is closed");
    QCOMPARE(column->floatCountForTest(), before + 1);
    QCOMPARE(column->floatPanelNamesForTest(column->floatCountForTest() - 1),
             QStringList{QStringLiteral("historyPanel")});

    redockAllFloats(column);
    column->setRailMode(false);
    QCoreApplication::processEvents();
}

void PanelsParityTest::selectedRowUsesFlatHighlight()
{
    QVERIFY2(setupLayers(), "selection highlight fixture");
    const int doc = window_->activeDocumentIndex();
    const QString path = view_->add_layer_in(QString());
    QVERIFY(!path.isEmpty());
    panel_->refresh();
    window_->show();
    QTest::qWait(0);
    auto* tree = panel_->findChild<QTreeView*>();
    QVERIFY(tree != nullptr);
    QVERIFY(layersTest(*panel_).clickRowForTest(path));
    QCoreApplication::processEvents();
    const QModelIndex index = indexForPath(tree->model(), path);
    QVERIFY(index.isValid());
    const auto sampleAt = [&]() {
        const QRect vr = tree->visualRect(index);
        return QPoint(vr.left() + vr.width() * 3 / 4, vr.center().y());
    };
    // The focus frame, when drawn, sits on the row edge; sample it too so a
    // border-only focus indicator cannot slip past the interior check.
    const auto borderAt = [&]() {
        const QRect vr = tree->visualRect(index);
        return QPoint(vr.left(), vr.center().y());
    };
    QEvent leave(QEvent::Leave);
    QCoreApplication::sendEvent(tree->viewport(), &leave);
    tree->setFocus();
    QTest::qWait(50); // let the focused selection repaint
    const QImage focusedImage = tree->viewport()->grab().toImage();
    const QColor focused = focusedImage.pixelColor(sampleAt());
    const QColor focusedBorder = focusedImage.pixelColor(borderAt());
    tree->clearFocus();
    QTest::qWait(50); // let the unfocused selection repaint
    const QImage unfocusedImage = tree->viewport()->grab().toImage();
    const QColor unfocused = unfocusedImage.pixelColor(sampleAt());
    const QColor unfocusedBorder = unfocusedImage.pixelColor(borderAt());
    QCOMPARE(focused, unfocused);
    QCOMPARE(focusedBorder, unfocusedBorder);
    QVERIFY2(focused.red() == focused.green() && focused.green() == focused.blue(),
             "the selected row uses a neutral grey, not the blue focus tint");
    window_->closeDocument(doc, false);
}

void PanelsParityTest::layerRowTextStaysLegibleInLightFamily()
{
    QVERIFY2(setupLayers(), "light-family layers fixture");
    const int doc = window_->activeDocumentIndex();
    const QString path = view_->add_layer_in(QString());
    QVERIFY(!path.isEmpty());
    pictura::Theme::apply(pictura::Theme::ThemeFamily::Light, pictura::Theme::kDefaultLevel);
    window_->show();
    panel_->refresh();
    QTest::qWait(0);

    panel_->selectPaths({path}, path);
    const QImage selected = layersTest(*panel_).rowImageForTest(path, 1.0, true);
    QVERIFY2(!selected.isNull(), "the selected row paints");

    // The selection steps away from the light window instead of clamping to
    // white, so the white highlighted name keeps a legible contrast.
    const QColor surface = selected.pixelColor(selected.width() - 4, 1);
    QVERIFY2(surface.lightness() > 80 && surface.lightness() < 210,
             "the selected surface is a mid grey, not white or the dark family's");

    const QRect name = layersTest(*panel_).rowNameRectForTest(path);
    int ink = 0;
    for (int y = name.top(); y <= name.bottom(); ++y) {
        for (int x = name.left(); x <= name.right(); ++x) {
            if (selected.pixelColor(x, y).lightness() > surface.lightness() + 40) {
                ++ink;
            }
        }
    }
    QVERIFY2(ink > 0, "the selected name paints a contrasting glyph");
    window_->closeDocument(doc, false);
}

void PanelsParityTest::eyeGutterIsFlatAndLighter()
{
    QVERIFY2(setupLayers(), "eye gutter fixture");
    const int doc = window_->activeDocumentIndex();
    const QString path = view_->add_layer_in(QString());
    QVERIFY(!path.isEmpty());
    panel_->refresh();
    window_->show();
    QTest::qWait(0);
    auto* tree = panel_->findChild<QTreeView*>();
    QVERIFY(tree != nullptr);
    tree->selectionModel()->clearSelection();
    tree->setCurrentIndex(QModelIndex());
    const QImage image = layersTest(*panel_).rowImageForTest(path);
    QVERIFY(!image.isNull());
    const int y = 1;
    const QColor left = image.pixelColor(2, y);
    const QColor middle = image.pixelColor(10, y);
    const QColor right = image.pixelColor(pictura::LayerRowDelegate::kEyeColumn - 3, y);
    QCOMPARE(left, middle);
    QCOMPARE(middle, right);
    const QColor row = image.pixelColor(pictura::LayerRowDelegate::kEyeColumn + 4, y);
    QVERIFY2(left.lightness() > row.lightness(), "the eye cell is lighter than the row");
    QCOMPARE(image.pixelColor(10, image.height() - 2), middle);
    window_->closeDocument(doc, false);
}

void PanelsParityTest::hiddenLayerShowsFadedEye()
{
    QVERIFY2(setupLayers(), "hidden eye fixture");
    const int doc = window_->activeDocumentIndex();
    const QString path = view_->add_layer_in(QString());
    QVERIFY(!path.isEmpty());
    panel_->refresh();
    window_->show();
    QTest::qWait(0);
    auto* tree = panel_->findChild<QTreeView*>();
    auto* delegate = static_cast<pictura::LayerRowDelegate*>(layersTest(*panel_).itemDelegateForTest());
    QVERIFY(tree && delegate);
    const QModelIndex index = indexForPath(tree->model(), path);
    QVERIFY(index.isValid());
    const QRect vr = tree->visualRect(index);
    const QRect eye = delegate->eyeRect(QRect(0, 0, vr.width(), vr.height()), index);
    const QImage visible = layersTest(*panel_).rowImageForTest(path);
    view_->set_layers_visible(QStringList{path}, false);
    panel_->refresh();
    const QImage hidden = layersTest(*panel_).rowImageForTest(path);
    QVERIFY(!visible.isNull() && !hidden.isNull());
    const QColor shown = visible.pixelColor(eye.center());
    const QColor faded = hidden.pixelColor(eye.center());
    QVERIFY2(faded != hidden.pixelColor(pictura::LayerRowDelegate::kEyeColumn - 3, eye.center().y()),
             "the hidden row paints the eye-off glyph");
    QVERIFY2(faded != shown, "the hidden glyph is faded");
    QVERIFY2(faded.lightness() > shown.lightness(), "the 50% glyph blends toward the gutter");
    window_->closeDocument(doc, false);
}

PICTURA_QT_TEST_MAIN(PanelsParityTest)
#include "tst_panels_parity.moc"
