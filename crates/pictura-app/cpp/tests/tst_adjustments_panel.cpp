#include <QtTest/QtTest>

#include <QtCore/QTimer>
#include <QtWidgets/QApplication>
#include <QtWidgets/QDialog>
#include "api/layers_api.h"
#include "api/layers_bridge.h"
#include "api/selection_bridge.h"

#include "adjustment_catalogue.h"
#include "adjustment_dialog.h"
#include "commands.h"
#include "frame.h"
#include "layer_new_dialog.h"
#include "panels/adjustments_panel.h"
#include "panels/channels_panel.h"
#include "panels/layers_panel_test_access.h"
#include "panels/numeric_field.h"
#include "panels/panel_group.h"
#include "panels/properties_panel.h"
#include "api/view_bridge.h"

#include <QtGui/QAction>
#include <QtGui/QColor>
#include <QtGui/QImage>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMenu>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QToolButton>

#include "theme.h"
#include "qt_test_support.h"

namespace {

// The panel's rendered background, sampled just inside its top-left corner:
// inside the grid layout's 6 px margin for Adjustments, and above the centered
// placeholder label for Styles.
QColor panelSurfaceColor(QWidget* window, const QWidget* panel)
{
    const QImage image = window->grab().toImage();
    const qreal dpr = image.devicePixelRatio();
    const QPoint point = panel->mapTo(window, QPoint(3, 3));
    return image.pixelColor(qRound(point.x() * dpr), qRound(point.y() * dpr));
}

QString imageAdjustmentId(const QString& name)
{
    return pictura::commandIdForPath({QStringLiteral("Image"), QStringLiteral("Adjustments"), name});
}

QString layerAdjustmentId(const QString& name)
{
    return pictura::commandIdForPath(
        {QStringLiteral("Layer"), QStringLiteral("New Adjustment Layer"), name});
}

// The row for the adjustment layer named `name`, or an empty row.
pictura::layers_api::LayerRow adjustmentRow(pictura::PictureView& view, const QString& name)
{
    for (int i = 0; i < pictura::layers_api::rowCount(view); ++i) {
        const pictura::layers_api::LayerRow row = pictura::layers_api::rowAt(view, i);
        if (row.hasAdjustment && row.name == name) {
            return row;
        }
    }
    return {};
}

} // namespace

class AdjustmentsPanelTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void gridShowsAllEntriesInOrder();
    void gridEntriesCarryTooltips();
    void clickAdjustmentCreatesAndSelectsLayer();
    void repeatClickSelectsNewestLayer();
    void adjustmentCreateIsUndoable();
    void solidColorIconDispatchesFillCommand();
    void patternIconCreatesDefaultFill();
    void noDocumentDisablesGrid();
    void documentEnablesGrid();
    void selectiveColorRequiresComposite();
    void selectiveColorRequiresCompositeDisplay();
    void selectiveColorFollowsExternalMaskSolo();
    void selectiveColorFollowsDocument();
    void narrowPanelWrapsGrid();
    void tilesAndMenuFollowCatalogue();
    void layersPanelAdjustmentMenuFollowsCatalogue();
    void adjustmentClipsToRasterBase();
    void adjustmentClipsToBackground();
    void adjustmentClipNeedsABase();
    void panelSurfaceMatchesStylesPanel();
    void surfaceFollowsTheme();
    void layerMenuOpensNewLayerDialog();
    void layerMenuDialogCancelCreatesNothing();
    void altClickIconOpensNewLayerDialog();
    void panelMenuOpensNewLayerDialog();
    void panelMenuDialogCancelCreatesNothing();
    void documentClosedUnderDialogGetsNoLayer();
    void pendingTransformBlocksIcon();

private:
    QAction* panelMenuAction(const QString& kindTitle, pictura::PanelGroup** group);
    pictura::AdjustmentsPanel* panel() const;
    pictura::ChannelsPanel* channels() const;
    pictura::LayersPanel* layers() const;
    QList<QAction*> selectiveColorActions();
    void compareSelectiveColorAvailability(bool enabled);
    pictura::PictureView* newDocument();

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void AdjustmentsPanelTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void AdjustmentsPanelTest::cleanup()
{
    if (window_) {
        while (window_->activeDocumentIndex() >= 0) {
            window_->closeDocument(window_->activeDocumentIndex(), false);
        }
    }
}

pictura::AdjustmentsPanel* AdjustmentsPanelTest::panel() const
{
    return window_->findChild<pictura::AdjustmentsPanel*>(QStringLiteral("adjustmentsPanel"));
}

pictura::ChannelsPanel* AdjustmentsPanelTest::channels() const
{
    return window_->findChild<pictura::ChannelsPanel*>(QStringLiteral("channelsPanel"));
}

pictura::LayersPanel* AdjustmentsPanelTest::layers() const
{
    return window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
}

QList<QAction*> AdjustmentsPanelTest::selectiveColorActions()
{
    auto* registry = window_->findChild<pictura::CommandRegistry*>();
    const QString name = QStringLiteral("Selective Color");
    const QString layerId = layerAdjustmentId(name);
    QAction* image = registry ? registry->action(imageAdjustmentId(name)) : nullptr;
    QAction* layer = registry ? registry->action(layerId) : nullptr;

    QAction* footer = nullptr;
    auto* add = layers()->findChild<QToolButton*>(QStringLiteral("layersStripFillAdjustment"));
    for (QAction* action : add->menu()->actions()) {
        if (action->text() == name + QStringLiteral("…")) {
            footer = action;
        }
    }

    QAction* flyout = nullptr;
    auto* column = window_->columnForPanel(QStringLiteral("adjustmentsPanel"));
    if (auto* group = column->groupForPanel(QStringLiteral("adjustmentsPanel"))) {
        group->setCurrentPanel(QStringLiteral("adjustmentsPanel"));
        if (auto* menu = group->headerMenuButtonForTest()->menu()) {
            QMetaObject::invokeMethod(menu, "aboutToShow", Qt::DirectConnection);
            for (QAction* action : menu->actions()) {
                if (action->data().toString() == layerId) {
                    flyout = action;
                }
            }
        }
    }
    return {image, layer, footer, flyout};
}

void AdjustmentsPanelTest::compareSelectiveColorAvailability(bool enabled)
{
    for (QAction* action : selectiveColorActions()) {
        QVERIFY(action);
        QCOMPARE(action->isEnabled(), enabled);
    }
    auto* tile = panel()->buttonByIdForTest(QStringLiteral("selective-color"));
    QVERIFY(tile);
    QCOMPARE(tile->isEnabled(), enabled);
}

pictura::PictureView* AdjustmentsPanelTest::newDocument()
{
    if (!window_->newDocument(QStringLiteral("Adjust"), 16, 16, QStringLiteral("rgb"), 8,
                              QStringLiteral("white"))) {
        return nullptr;
    }
    QCoreApplication::processEvents();
    return window_->activeView();
}

// The CS6 grid: the three fill types first, then the sixteen adjustments in
// panel order, then Light and Clarity and Dehaze. Buttons are icon-only; each carries a tooltip naming the type.
void AdjustmentsPanelTest::gridShowsAllEntriesInOrder()
{
    QVERIFY(newDocument());
    QVERIFY(panel());
    const QStringList expected = {
        QStringLiteral("solid-color"),       QStringLiteral("gradient"),
        QStringLiteral("pattern"),           QStringLiteral("brightness-contrast"),
        QStringLiteral("levels"),            QStringLiteral("curves"),
        QStringLiteral("exposure"),          QStringLiteral("vibrance"),
        QStringLiteral("hue-saturation"),    QStringLiteral("color-balance"),
        QStringLiteral("black-white"),       QStringLiteral("photo-filter"),
        QStringLiteral("channel-mixer"),     QStringLiteral("color-lookup"),
        QStringLiteral("invert"),            QStringLiteral("posterize"),
        QStringLiteral("threshold"),          QStringLiteral("gradient-map"),
        QStringLiteral("selective-color"),   QStringLiteral("light"),
        QStringLiteral("clarity-dehaze"),
    };
    QCOMPARE(panel()->buttonCountForTest(), 21);
    QCOMPARE(panel()->buttonIdsForTest(), expected);
    for (int i = 0; i < panel()->buttonCountForTest(); ++i) {
        QVERIFY2(panel()->buttonForTest(i)->text().isEmpty(),
                 qPrintable(QString::number(i)));
    }
}

void AdjustmentsPanelTest::gridEntriesCarryTooltips()
{
    QVERIFY(newDocument());
    QVERIFY(panel());
    const QStringList tips = panel()->buttonToolTipsForTest();
    QCOMPARE(tips.size(), 21);
    for (int i = 0; i < tips.size(); ++i) {
        QVERIFY2(!tips.at(i).isEmpty(), qPrintable(QString::number(i)));
    }
    QCOMPARE(tips.at(2), QStringLiteral("Pattern"));
    QCOMPARE(tips.at(4), QStringLiteral("Levels"));
    QCOMPARE(tips.at(8), QStringLiteral("Hue/Saturation"));
}

void AdjustmentsPanelTest::clickAdjustmentCreatesAndSelectsLayer()
{
    struct Kind {
        const char* id;
        const char* name;
    };
    const Kind kinds[] = {
        {"brightness-contrast", "Brightness/Contrast"},
        {"levels", "Levels"},
        {"curves", "Curves"},
        {"exposure", "Exposure"},
        {"vibrance", "Vibrance"},
        {"hue-saturation", "Hue/Saturation"},
        {"color-balance", "Color Balance"},
        {"black-white", "Black & White"},
        {"photo-filter", "Photo Filter"},
        {"channel-mixer", "Channel Mixer"},
        {"color-lookup", "Color Lookup"},
        {"invert", "Invert"},
        {"posterize", "Posterize"},
        {"threshold", "Threshold"},
        {"gradient-map", "Gradient Map"},
        {"selective-color", "Selective Color"},
    };
    for (const Kind& kind : kinds) {
        QVERIFY(newDocument());
        pictura::PictureView* view = window_->activeView();
        QVERIFY(view);
        auto* layers = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
        auto* props = window_->findChild<pictura::PropertiesPanel*>(QStringLiteral("propertiesPanel"));
        QVERIFY(layers && props);

        const int before = pictura::layers_api::rowCount(*view);
        QToolButton* button =
            panel()->buttonByIdForTest(QString::fromLatin1(kind.id));
        QVERIFY2(button, qPrintable(QString::fromLatin1(kind.id)));
        button->click();
        QCoreApplication::processEvents();

        QCOMPARE(pictura::layers_api::rowCount(*view), before + 1);
        QString path;
        for (int i = 0; i < pictura::layers_api::rowCount(*view); ++i) {
            const pictura::layers_api::LayerRow row = pictura::layers_api::rowAt(*view, i);
            if (row.hasAdjustment && row.name == QString::fromLatin1(kind.name)) {
                path = row.path;
                break;
            }
        }
        QVERIFY2(!path.isEmpty(), qPrintable(QString::fromLatin1(kind.name)));
        QCOMPARE(layers->currentPath(), path);
        QCOMPARE(props->pathForTest(), path);

        window_->closeDocument(window_->activeDocumentIndex(), false);
    }
}

void AdjustmentsPanelTest::repeatClickSelectsNewestLayer()
{
    QVERIFY(newDocument());
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view);
    auto* layers = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(layers);

    panel()->buttonByIdForTest(QStringLiteral("levels"))->click();
    QCoreApplication::processEvents();
    const QString first = layers->currentPath();
    QVERIFY(!first.isEmpty());

    panel()->buttonByIdForTest(QStringLiteral("levels"))->click();
    QCoreApplication::processEvents();
    const QString second = layers->currentPath();
    QVERIFY(!second.isEmpty());
    QVERIFY(first != second);
    // Rows are topmost-first; the newest Level layer is the top row.
    QCOMPARE(pictura::layers_api::rowAt(*view, 0).name, QStringLiteral("Levels"));
    QCOMPARE(pictura::layers_api::rowAt(*view, 0).path, second);
}

void AdjustmentsPanelTest::adjustmentCreateIsUndoable()
{
    QVERIFY(newDocument());
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view);
    const int before = pictura::layers_api::rowCount(*view);
    panel()->buttonByIdForTest(QStringLiteral("levels"))->click();
    QCoreApplication::processEvents();
    QCOMPARE(pictura::layers_api::rowCount(*view), before + 1);
    QVERIFY(view->undo());
    QCOMPARE(pictura::layers_api::rowCount(*view), before);
}

void AdjustmentsPanelTest::solidColorIconDispatchesFillCommand()
{
    QVERIFY(newDocument());
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view);
    const int before = pictura::layers_api::rowCount(*view);
    QTimer::singleShot(0, [] {
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            auto* dialog = qobject_cast<QDialog*>(widget);
            if (dialog && dialog->isVisible()) {
                dialog->reject();
                break;
            }
        }
    });
    panel()->buttonByIdForTest(QStringLiteral("solid-color"))->click();
    QCoreApplication::processEvents();
    QCOMPARE(pictura::layers_api::rowCount(*view), before + 1);
}

void AdjustmentsPanelTest::patternIconCreatesDefaultFill()
{
    QVERIFY(newDocument());
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view);
    const int before = pictura::layers_api::rowCount(*view);
    QVERIFY(panel()->buttonByIdForTest(QStringLiteral("pattern"))->isEnabled());
    QTimer::singleShot(0, [] {
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            auto* dialog = qobject_cast<QDialog*>(widget);
            if (dialog && dialog->isVisible()) {
                dialog->reject();
                break;
            }
        }
    });
    panel()->buttonByIdForTest(QStringLiteral("pattern"))->click();
    QCoreApplication::processEvents();
    QCOMPARE(pictura::layers_api::rowCount(*view), before + 1);
}

void AdjustmentsPanelTest::noDocumentDisablesGrid()
{
    QVERIFY(panel());
    QVERIFY(window_->documentCount() == 0);
    for (int i = 0; i < panel()->buttonCountForTest(); ++i) {
        QVERIFY2(!panel()->buttonForTest(i)->isEnabled(), qPrintable(QString::number(i)));
    }
}

void AdjustmentsPanelTest::documentEnablesGrid()
{
    QVERIFY(newDocument());
    for (int i = 0; i < panel()->buttonCountForTest(); ++i) {
        QVERIFY2(panel()->buttonForTest(i)->isEnabled(), qPrintable(QString::number(i)));
    }
}

void AdjustmentsPanelTest::selectiveColorRequiresComposite()
{
    auto* view = newDocument();
    QVERIFY(view && channels());
    QTRY_VERIFY(panel()->buttonByIdForTest(QStringLiteral("selective-color"))->isEnabled());
    compareSelectiveColorAvailability(true);

    channels()->selectChannelForTest(1);
    compareSelectiveColorAvailability(false);
    auto* registry = window_->findChild<pictura::CommandRegistry*>();
    QVERIFY(registry);
    auto* levels = registry->action(imageAdjustmentId(QStringLiteral("Levels")));
    QVERIFY(levels && levels->isEnabled());
    QVERIFY(panel()->buttonByIdForTest(QStringLiteral("levels"))->isEnabled());
    const int history = view->history_count();
    const int layerCount = pictura::layers_api::rowCount(*view);
    const QString name = QStringLiteral("Selective Color");

    bool opened = false;
    QTimer dismiss;
    dismiss.setSingleShot(true);
    connect(&dismiss, &QTimer::timeout, this, [&opened] {
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            if (auto* dialog = qobject_cast<pictura::AdjustmentDialog*>(widget);
                dialog && dialog->isVisible()) {
                opened = true;
                dialog->reject();
            }
        }
    });
    dismiss.start(0);
    registry->dispatch(imageAdjustmentId(name));
    dismiss.stop();
    registry->dispatch(layerAdjustmentId(name));
    layers()->performPanelMenuAction(QStringLiteral("adjustment:selective-color"));
    QVERIFY(!opened);
    QCOMPARE(view->history_count(), history);
    QCOMPARE(pictura::layers_api::rowCount(*view), layerCount);

    channels()->selectChannelForTest(0);
    compareSelectiveColorAvailability(true);
}

void AdjustmentsPanelTest::selectiveColorRequiresCompositeDisplay()
{
    auto* view = newDocument();
    QVERIFY(view && channels());
    auto* tile = panel()->buttonByIdForTest(QStringLiteral("selective-color"));
    QTRY_VERIFY(tile->isEnabled());

    channels()->toggleChannelForTest(1);
    QCOMPARE(channels()->currentChannelForTest(), 0);
    compareSelectiveColorAvailability(false);
    channels()->toggleChannelForTest(0);
    compareSelectiveColorAvailability(true);

    QCOMPARE(pictura::channels_new_alpha(*view), 0);
    channels()->refresh();
    const int alphaRow = channels()->channelCountForTest() - 1;
    channels()->toggleChannelForTest(alphaRow);
    compareSelectiveColorAvailability(false);
    channels()->toggleChannelForTest(alphaRow);
    compareSelectiveColorAvailability(true);

    QVERIFY(pictura::layer_mask_add(*view, QStringLiteral("reveal-all")));
    channels()->refresh();
    QVERIFY(channels()->maskRowIndexForTest() >= 0);
    channels()->selectChannelForTest(channels()->maskRowIndexForTest());
    compareSelectiveColorAvailability(false);
    channels()->selectChannelForTest(0);
    compareSelectiveColorAvailability(true);

    QVERIFY(pictura::quick_mask_set(*view, true));
    QTRY_VERIFY(!tile->isEnabled());
    compareSelectiveColorAvailability(false);
    QVERIFY(pictura::quick_mask_set(*view, false));
    QTRY_VERIFY(tile->isEnabled());
    compareSelectiveColorAvailability(true);
}

void AdjustmentsPanelTest::selectiveColorFollowsExternalMaskSolo()
{
    auto* view = newDocument();
    QVERIFY(view && channels() && layers());
    QVERIFY(pictura::layer_mask_add(*view, QStringLiteral("reveal-all")));
    const QString path = pictura::layer_selection_anchor(*view);
    QVERIFY(!path.isEmpty());
    window_->show();
    auto* tile = panel()->buttonByIdForTest(QStringLiteral("selective-color"));
    QTRY_VERIFY(tile->isEnabled());
    QTRY_VERIFY(layersTest(*layers()).rowHasMaskForTest(path));
    QCOMPARE(channels()->currentChannelForTest(), 0);

    QVERIFY(layersTest(*layers()).altClickMaskThumbnailForTest(path));
    QTRY_VERIFY(!tile->isEnabled());
    compareSelectiveColorAvailability(false);
    QVERIFY(layersTest(*layers()).altClickMaskThumbnailForTest(path));
    QTRY_VERIFY(tile->isEnabled());
    compareSelectiveColorAvailability(true);

    QTest::keyClick(window_.get(), Qt::Key_Backslash, Qt::ControlModifier);
    QTRY_VERIFY(!tile->isEnabled());
    compareSelectiveColorAvailability(false);
    QTest::keyClick(window_.get(), Qt::Key_Backslash, Qt::ControlModifier);
    QTRY_VERIFY(tile->isEnabled());
    compareSelectiveColorAvailability(true);
    QCOMPARE(channels()->currentChannelForTest(), 0);
}

void AdjustmentsPanelTest::selectiveColorFollowsDocument()
{
    auto* first = newDocument();
    QVERIFY(first);
    const int firstIndex = window_->activeDocumentIndex();
    auto* second = newDocument();
    QVERIFY(second && second != first);
    auto* tile = panel()->buttonByIdForTest(QStringLiteral("selective-color"));
    QTRY_VERIFY(tile->isEnabled());

    channels()->selectChannelForTest(1);
    compareSelectiveColorAvailability(false);
    window_->setActiveDocumentIndex(firstIndex);
    QCOMPARE(window_->activeView(), first);
    QTRY_VERIFY(tile->isEnabled());
    QCOMPARE(channels()->currentChannelForTest(), 0);
    compareSelectiveColorAvailability(true);
}

void AdjustmentsPanelTest::narrowPanelWrapsGrid()
{
    QVERIFY(newDocument());
    QVERIFY(panel());
    auto* scroll = panel()->findChild<QScrollArea*>();
    QVERIFY(scroll);
    // Icon-only buttons keep a 3-column grid narrower than any dock can grow,
    // so force a width where the columns cannot fit and assert scrolling keeps
    // every entry reachable.
    panel()->resize(60, 400);
    QCoreApplication::processEvents();
    QVERIFY(scroll->horizontalScrollBar()->maximum() > 0);
}

// The tiles and the panel flyout's adjustment rows are the engine catalogue's
// (#272): tile ids and icons in catalogue order, the flyout's hyphenated
// labels, a tile click adding its kind, and Pattern inert.
void AdjustmentsPanelTest::tilesAndMenuFollowCatalogue()
{
    QVERIFY(newDocument());
    QVERIFY(panel());
    QStringList tiles;
    QStringList menuRows;
    for (const pictura::AdjustmentKind& entry : pictura::adjustmentCatalogue()) {
        if (!entry.panelIcon.isEmpty()) {
            tiles << entry.kind;
        }
        if (!entry.panelMenu.isEmpty()) {
            menuRows << pictura::escapeMnemonics(entry.panelMenu);
        }
    }
    QCOMPARE(panel()->buttonIdsForTest(), tiles);
    QCOMPARE(tiles.size(), 21);
    QCOMPARE(tiles.first(), QStringLiteral("solid-color"));
    for (const QString& kind : tiles) {
        QCOMPARE(panel()->buttonByIdForTest(kind)->property("iconId").toString(),
                 QStringLiteral("adjustments.") + kind);
    }
    const QStringList texts = pictura::PanelGroup::menuTextsForPanel(QStringLiteral("adjustmentsPanel"));
    QCOMPARE(texts.mid(0, menuRows.size()), menuRows);
    QCOMPARE(texts.first(), QStringLiteral("Brightness-Contrast"));
    QCOMPARE(texts.mid(menuRows.size()),
             (QStringList{QStringLiteral("Add Mask by Default"), QStringLiteral("Clip to Layer")}));

    pictura::PictureView* view = window_->activeView();
    const int before = pictura::layers_api::rowCount(*view);
    panel()->buttonByIdForTest(QStringLiteral("threshold"))->click();
    QCoreApplication::processEvents();
    QCOMPARE(pictura::layers_api::rowCount(*view), before + 1);
    QTimer::singleShot(0, [] {
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            auto* dialog = qobject_cast<QDialog*>(widget);
            if (dialog && dialog->isVisible()) {
                dialog->reject();
                break;
            }
        }
    });
    panel()->buttonByIdForTest(QStringLiteral("pattern"))->click();
    QCoreApplication::processEvents();
    QCOMPARE(pictura::layers_api::rowCount(*view), before + 2);
}

// The Layers panel's New Fill/Adjustment menu: the catalogue's fills, then its
// layer adjustments with their ellipses, and an entry adds its layer.
void AdjustmentsPanelTest::layersPanelAdjustmentMenuFollowsCatalogue()
{
    QVERIFY(newDocument());
    auto* layers = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(layers);
    auto* button = layers->findChild<QToolButton*>(QStringLiteral("layersStripFillAdjustment"));
    QVERIFY(button && button->menu());
    QStringList expected;
    for (const pictura::AdjustmentKind& entry : pictura::adjustmentCatalogue()) {
        if (entry.fill) {
            expected << entry.title + QStringLiteral("\u2026");
        }
    }
    for (const pictura::AdjustmentKind& entry : pictura::adjustmentCatalogue()) {
        if (!entry.fill && entry.layer) {
            expected << pictura::escapeMnemonics(
                entry.layerEllipsis ? entry.title + QStringLiteral("\u2026") : entry.title);
        }
    }
    QStringList shown;
    QAction* levels = nullptr;
    QAction* pattern = nullptr;
    for (QAction* action : button->menu()->actions()) {
        if (action->isSeparator()) {
            continue;
        }
        shown << action->text();
        if (action->text() == QStringLiteral("Levels\u2026")) {
            levels = action;
        } else if (action->text() == QStringLiteral("Pattern\u2026")) {
            pattern = action;
        }
    }
    QCOMPARE(shown, expected);
    QCOMPARE(shown.size(), 21);
    QVERIFY(pattern && pattern->isEnabled());
    QVERIFY(levels != nullptr);
    pictura::PictureView* view = window_->activeView();
    const int before = pictura::layers_api::rowCount(*view);
    levels->trigger();
    QCoreApplication::processEvents();
    QCOMPARE(pictura::layers_api::rowCount(*view), before + 1);
}

// Issue #1674: an adjustment layer clips to a regular raster base through the
// Layer menu, the Layers row menu, and the Properties Clip to Layer control;
// release and undo restore the previous scope.
void AdjustmentsPanelTest::adjustmentClipsToRasterBase()
{
    auto* view = newDocument();
    QVERIFY(view);
    pictura::ShapeSpec square{};
    square.kind = 0;
    square.boxed = true;
    square.x0 = 2;
    square.y0 = 2;
    square.x1 = 8;
    square.y1 = 8;
    const QString base = pictura::shape_add_layer(*view, square, 0xffff0000u);
    QVERIFY(!base.isEmpty());
    QVERIFY(pictura::shape_rasterize(*view, base));
    QVERIFY(view->add_adjustment(QStringLiteral("invert")));
    const QString adjustment = pictura::layer_selection_anchor(*view);
    QVERIFY(!adjustment.isEmpty());

    auto* layers = this->layers();
    auto* properties =
        window_->findChild<pictura::PropertiesPanel*>(QStringLiteral("propertiesPanel"));
    QVERIFY(layers && properties);
    layers->setView(view);
    properties->setView(view);
    QVERIFY(layersTest(*layers).selectRowForTest(adjustment));
    properties->refresh();
    QCoreApplication::processEvents();

    auto* registry = window_->registry();
    QVERIFY(registry);
    QAction* create = registry->action(
        QString::fromLatin1(pictura::command_ids::LayerCreateClippingMask));
    QAction* release = registry->action(
        QString::fromLatin1(pictura::command_ids::LayerReleaseClippingMask));
    QVERIFY(create && release);
    registry->refresh();
    QVERIFY(create->isEnabled());
    QVERIFY(!release->isEnabled());
    QVERIFY(layersTest(*layers).rowMenuEnabledForPathForTest(adjustment,
                                                QStringLiteral("Create Clipping Mask")));
    auto* clip = properties->findChild<QToolButton*>(QStringLiteral("propertiesClip"));
    QVERIFY(clip);
    QVERIFY(clip->isEnabled());
    QVERIFY(!clip->isChecked());

    const int before = view->history_count();
    create->trigger();
    QCOMPARE(view->history_count(), before + 1);
    QCOMPARE(view->history_label(view->history_index()), QStringLiteral("Create Clipping Mask"));
    QVERIFY(pictura::layers_api::rowForPath(*view, adjustment).clipping);
    QCOMPARE(view->sample_argb(4, 4), 0xff00ffffu);
    QCOMPARE(view->sample_argb(12, 12), 0xffffffffu);

    QCoreApplication::processEvents();
    registry->refresh();
    QVERIFY(release->isEnabled());
    QVERIFY(layersTest(*layers).rowMenuEnabledForPathForTest(adjustment,
                                                QStringLiteral("Release Clipping Mask")));
    properties->refresh();
    QVERIFY(clip->isChecked() && clip->isEnabled());

    QVERIFY(view->undo());
    QVERIFY(!pictura::layers_api::rowForPath(*view, adjustment).clipping);
    QCOMPARE(view->sample_argb(12, 12), 0xff000000u);

    QVERIFY(view->redo());
    QVERIFY(pictura::layers_api::rowForPath(*view, adjustment).clipping);
    registry->refresh();
    release->trigger();
    QVERIFY(!pictura::layers_api::rowForPath(*view, adjustment).clipping);
    QCOMPARE(view->sample_argb(12, 12), 0xff000000u);
}

// Issue #1674: the Background is a valid clipping base for an adjustment layer.
void AdjustmentsPanelTest::adjustmentClipsToBackground()
{
    auto* view = newDocument();
    QVERIFY(view);
    QVERIFY(view->background_from_layer(QStringLiteral("0")));
    QVERIFY(view->add_adjustment(QStringLiteral("invert")));
    const QString adjustment = pictura::layer_selection_anchor(*view);
    QVERIFY(!adjustment.isEmpty());

    auto* layers = this->layers();
    auto* properties =
        window_->findChild<pictura::PropertiesPanel*>(QStringLiteral("propertiesPanel"));
    QVERIFY(layers && properties);
    layers->setView(view);
    properties->setView(view);
    QVERIFY(layersTest(*layers).selectRowForTest(adjustment));
    properties->refresh();
    QCoreApplication::processEvents();

    auto* registry = window_->registry();
    QVERIFY(registry);
    QAction* create = registry->action(
        QString::fromLatin1(pictura::command_ids::LayerCreateClippingMask));
    QAction* release = registry->action(
        QString::fromLatin1(pictura::command_ids::LayerReleaseClippingMask));
    QVERIFY(create && release);
    registry->refresh();
    QVERIFY(create->isEnabled());
    QVERIFY(layersTest(*layers).rowMenuEnabledForPathForTest(adjustment,
                                                QStringLiteral("Create Clipping Mask")));
    auto* clip = properties->findChild<QToolButton*>(QStringLiteral("propertiesClip"));
    QVERIFY(clip && clip->isEnabled());

    const int before = view->history_count();
    create->trigger();
    QCOMPARE(view->history_count(), before + 1);
    QVERIFY(pictura::layers_api::rowForPath(*view, adjustment).clipping);
    registry->refresh();
    release->trigger();
    QVERIFY(!pictura::layers_api::rowForPath(*view, adjustment).clipping);
}

// Issue #1674: clipping is disabled when the selected layer has no base below.
void AdjustmentsPanelTest::adjustmentClipNeedsABase()
{
    auto* view = newDocument();
    QVERIFY(view);
    QVERIFY(view->add_adjustment(QStringLiteral("invert")));
    const QString created = pictura::layer_selection_anchor(*view);
    QVERIFY(!created.isEmpty());
    QVERIFY(view->move_layer_path(created, -1));
    const QString adjustment = pictura::layer_selection_anchor(*view);
    QVERIFY(!adjustment.isEmpty());

    auto* layers = this->layers();
    auto* properties =
        window_->findChild<pictura::PropertiesPanel*>(QStringLiteral("propertiesPanel"));
    QVERIFY(layers && properties);
    layers->setView(view);
    properties->setView(view);
    QVERIFY(layersTest(*layers).selectRowForTest(adjustment));
    properties->refresh();
    QCoreApplication::processEvents();

    auto* registry = window_->registry();
    QVERIFY(registry);
    QAction* create = registry->action(
        QString::fromLatin1(pictura::command_ids::LayerCreateClippingMask));
    QVERIFY(create);
    registry->refresh();
    QVERIFY(!create->isEnabled());
    QVERIFY(!layersTest(*layers).rowMenuEnabledForPathForTest(adjustment,
                                                 QStringLiteral("Create Clipping Mask")));
    auto* clip = properties->findChild<QToolButton*>(QStringLiteral("propertiesClip"));
    QVERIFY(clip && !clip->isEnabled());
    const int before = view->history_count();
    QVERIFY(!pictura::clipping_can_create(*view, QStringList{adjustment}));
    QCOMPARE(view->history_count(), before);
}


// Issue #1205: the grid's scroll viewport defaulted to QPalette::Base
// (`surface-field`), darker than the panel surface. The panel, its viewport,
// and the grid host must render the same surface as the Styles panel.
void AdjustmentsPanelTest::panelSurfaceMatchesStylesPanel()
{
    window_->resize(1200, 800);
    window_->show();
    QTest::qWait(0);

    pictura::PanelColumn* column =
        window_->columnForPanel(QStringLiteral("adjustmentsPanel"));
    QVERIFY(column);
    pictura::PanelGroup* group = column->groupForPanel(QStringLiteral("adjustmentsPanel"));
    QVERIFY(group);
    QVERIFY(group->containsPanel(QStringLiteral("stylesPanel")));

    QVERIFY(group->setCurrentPanel(QStringLiteral("adjustmentsPanel")));
    QTest::qWait(0);
    QVERIFY(panel() && panel()->isVisible());
    const QColor adjustments = panelSurfaceColor(window_.get(), panel());

    QVERIFY(group->setCurrentPanel(QStringLiteral("stylesPanel")));
    QTest::qWait(0);
    QWidget* styles = window_->findChild<QWidget*>(QStringLiteral("stylesPanel"));
    QVERIFY(styles && styles->isVisible());
    const QColor stylesSurface = panelSurfaceColor(window_.get(), styles);

    group->setCurrentPanel(QStringLiteral("adjustmentsPanel"));

    QCOMPARE(adjustments.rgba(), stylesSurface.rgba());
    QCOMPARE(adjustments.rgba(),
             pictura::Theme::tokenColor(QStringLiteral("surface")).rgba());
    QVERIFY2(adjustments.rgba()
                 != pictura::Theme::tokenColor(QStringLiteral("surface-field")).rgba(),
             "the panel must not keep the scroll viewport's Base fill");
}

void AdjustmentsPanelTest::surfaceFollowsTheme()
{
    window_->resize(1200, 800);
    window_->show();
    QTest::qWait(0);

    pictura::PanelColumn* column =
        window_->columnForPanel(QStringLiteral("adjustmentsPanel"));
    QVERIFY(column);
    pictura::PanelGroup* group = column->groupForPanel(QStringLiteral("adjustmentsPanel"));
    QVERIFY(group);
    QVERIFY(group->setCurrentPanel(QStringLiteral("adjustmentsPanel")));
    QTest::qWait(0);

    pictura::Theme::apply(pictura::Theme::ThemeFamily::Dark,
                          pictura::Theme::kDefaultLevel + 1);
    const QColor expected = pictura::Theme::tokenColor(QStringLiteral("surface"));
    const QColor painted = panelSurfaceColor(window_.get(), panel());
    pictura::Theme::apply(pictura::Theme::kDefaultFamily, pictura::Theme::kDefaultLevel);
    QTest::qWait(0);

    QCOMPARE(painted.rgba(), expected.rgba());
}

// The Adjustments panel menu's row for the Layer command `kindTitle`, with the
// menu's state refreshed as on opening; `group` receives the owning group.
QAction* AdjustmentsPanelTest::panelMenuAction(const QString& kindTitle, pictura::PanelGroup** group)
{
    auto* column = window_->columnForPanel(QStringLiteral("adjustmentsPanel"));
    *group = column ? column->groupForPanel(QStringLiteral("adjustmentsPanel")) : nullptr;
    if (!*group) {
        return nullptr;
    }
    (*group)->setCurrentPanel(QStringLiteral("adjustmentsPanel"));
    QMenu* menu = (*group)->headerMenuButtonForTest()->menu();
    if (!menu) {
        return nullptr;
    }
    QMetaObject::invokeMethod(menu, "aboutToShow", Qt::DirectConnection);
    for (QAction* action : menu->actions()) {
        if (action->data().toString() == layerAdjustmentId(kindTitle)) {
            return action;
        }
    }
    return nullptr;
}

// Layer > New Adjustment Layer runs the New Layer dialog; its options shape
// the created layer in one history state.
void AdjustmentsPanelTest::layerMenuOpensNewLayerDialog()
{
    auto* view = newDocument();
    QVERIFY(view);
    auto* registry = window_->registry();
    QVERIFY(registry);
    registry->refresh();
    QAction* levels = registry->action(layerAdjustmentId(QStringLiteral("Levels")));
    QVERIFY(levels && levels->isEnabled());
    const int history = view->history_count();
    const int before = pictura::layers_api::rowCount(*view);

    QString seededName;
    bool nameSelected = false;
    bool neutralOffered = true;
    pictura::test::driveNextDialog(pictura::LayerNewDialog::staticMetaObject, [&seededName, &nameSelected, &neutralOffered](QDialog* dialog) {
        auto* layerNew = qobject_cast<pictura::LayerNewDialog*>(dialog);
        if (!layerNew) {
            dialog->reject();
            return;
        }
        auto* name = layerNew->findChild<QLineEdit*>(QStringLiteral("layerNewName"));
        auto* color = layerNew->findChild<QComboBox*>(QStringLiteral("layerNewColor"));
        auto* opacity =
            layerNew->findChild<pictura::NumericField*>(QStringLiteral("layerNewOpacity"));
        auto* clipping = layerNew->findChild<QCheckBox*>(QStringLiteral("layerNewClipping"));
        if (!name || !color || !opacity || !clipping) {
            dialog->reject();
            return;
        }
        seededName = name->text();
        nameSelected = name->selectedText() == name->text();
        neutralOffered =
            layerNew->findChild<QCheckBox*>(QStringLiteral("layerNewNeutral")) != nullptr;
        name->setText(QStringLiteral("Tone"));
        color->setCurrentIndex(color->findData(1));
        layerNew->setModeForTest(QStringLiteral("mul "));
        opacity->setValue(128);
        clipping->setChecked(true);
        dialog->accept();
    });
    levels->trigger();
    QCoreApplication::processEvents();

    QCOMPARE(seededName, QStringLiteral("Levels 1"));
    QVERIFY(nameSelected);
    QVERIFY(!neutralOffered);
    QCOMPARE(pictura::layers_api::rowCount(*view), before + 1);
    QCOMPARE(view->history_count(), history + 1);
    const pictura::layers_api::LayerRow row = adjustmentRow(*view, QStringLiteral("Tone"));
    QVERIFY(!row.path.isEmpty());
    QCOMPARE(row.adjustmentKind, QStringLiteral("levels"));
    QCOMPARE(row.color, 1);
    QCOMPARE(row.blend, QStringLiteral("mul "));
    QCOMPARE(row.opacity, 128);
    QVERIFY(row.clipping);
    QCOMPARE(layers()->currentPath(), row.path);
}

void AdjustmentsPanelTest::layerMenuDialogCancelCreatesNothing()
{
    auto* view = newDocument();
    QVERIFY(view);
    auto* registry = window_->registry();
    QVERIFY(registry);
    registry->refresh();
    QAction* curves = registry->action(layerAdjustmentId(QStringLiteral("Curves")));
    QVERIFY(curves && curves->isEnabled());
    const int history = view->history_count();
    const int before = pictura::layers_api::rowCount(*view);

    bool shown = false;
    pictura::test::driveNextDialog(pictura::LayerNewDialog::staticMetaObject, [&shown](QDialog* dialog) {
        shown = qobject_cast<pictura::LayerNewDialog*>(dialog) != nullptr;
        dialog->reject();
    });
    curves->trigger();
    QCoreApplication::processEvents();

    QVERIFY(shown);
    QCOMPARE(pictura::layers_api::rowCount(*view), before);
    QCOMPARE(view->history_count(), history);
}

// Alt-clicking an adjustment icon runs the New Layer dialog before creating.
void AdjustmentsPanelTest::altClickIconOpensNewLayerDialog()
{
    auto* view = newDocument();
    QVERIFY(view);
    QToolButton* button = panel()->buttonByIdForTest(QStringLiteral("levels"));
    QVERIFY(button);
    QTRY_VERIFY(button->isEnabled());
    const int before = pictura::layers_api::rowCount(*view);

    bool shown = false;
    pictura::test::driveNextDialog(pictura::LayerNewDialog::staticMetaObject, [&shown](QDialog* dialog) {
        auto* name = dialog->findChild<QLineEdit*>(QStringLiteral("layerNewName"));
        shown = qobject_cast<pictura::LayerNewDialog*>(dialog) != nullptr && name;
        if (name) {
            name->setText(QStringLiteral("Alt Levels"));
        }
        dialog->accept();
    });
    QTest::mouseClick(button, Qt::LeftButton, Qt::AltModifier);
    QCoreApplication::processEvents();
    // Leave the application modifier state clear for the next plain click.
    QTest::mouseClick(panel(), Qt::LeftButton, Qt::NoModifier, QPoint(1, 1));

    QVERIFY(shown);
    QCOMPARE(pictura::layers_api::rowCount(*view), before + 1);
    const pictura::layers_api::LayerRow row = adjustmentRow(*view, QStringLiteral("Alt Levels"));
    QVERIFY(!row.path.isEmpty());
    QCOMPARE(row.adjustmentKind, QStringLiteral("levels"));
    QCOMPARE(layers()->currentPath(), row.path);
}

// A panel-menu choice always runs the New Layer dialog, with or without Alt,
// and the suggested name counts up: the second Levels layer is offered as
// `Levels 2`.
void AdjustmentsPanelTest::panelMenuOpensNewLayerDialog()
{
    auto* view = newDocument();
    QVERIFY(view);
    pictura::PanelGroup* group = nullptr;
    QAction* levels = panelMenuAction(QStringLiteral("Levels"), &group);
    QVERIFY(levels && group);
    QVERIFY(levels->isEnabled());
    const int before = pictura::layers_api::rowCount(*view);
    const int history = view->history_count();

    QStringList seeded;
    const auto acceptSeeded = [&seeded](QDialog* dialog) {
        auto* name = dialog->findChild<QLineEdit*>(QStringLiteral("layerNewName"));
        seeded << (name ? name->text() : QString());
        dialog->accept();
    };
    for (const Qt::KeyboardModifiers modifiers : {Qt::NoModifier, Qt::AltModifier}) {
        group->setLastMenuModifiersForTest(modifiers);
        pictura::test::driveNextDialog(pictura::LayerNewDialog::staticMetaObject, acceptSeeded);
        levels->trigger();
        QCoreApplication::processEvents();
    }
    group->setLastMenuModifiersForTest(Qt::NoModifier);

    QCOMPARE(seeded, (QStringList{QStringLiteral("Levels 1"), QStringLiteral("Levels 2")}));
    QCOMPARE(pictura::layers_api::rowCount(*view), before + 2);
    QCOMPARE(view->history_count(), history + 2);
    QVERIFY(!adjustmentRow(*view, QStringLiteral("Levels 1")).path.isEmpty());
    QVERIFY(!adjustmentRow(*view, QStringLiteral("Levels 2")).path.isEmpty());
}

// Cancelling the panel menu's dialog creates nothing.
void AdjustmentsPanelTest::panelMenuDialogCancelCreatesNothing()
{
    auto* view = newDocument();
    QVERIFY(view);
    pictura::PanelGroup* group = nullptr;
    QAction* curves = panelMenuAction(QStringLiteral("Curves"), &group);
    QVERIFY(curves && group);
    QVERIFY(curves->isEnabled());
    group->setLastMenuModifiersForTest(Qt::NoModifier);
    const int before = pictura::layers_api::rowCount(*view);
    const int history = view->history_count();

    bool shown = false;
    pictura::test::driveNextDialog(pictura::LayerNewDialog::staticMetaObject, [&shown](QDialog* dialog) {
        shown = qobject_cast<pictura::LayerNewDialog*>(dialog) != nullptr;
        dialog->reject();
    });
    curves->trigger();
    QCoreApplication::processEvents();

    QVERIFY(shown);
    QCOMPARE(pictura::layers_api::rowCount(*view), before);
    QCOMPARE(view->history_count(), history);
}

// Closing the target document while the dialog is open leaves OK with nothing
// to create, and the document that becomes active gets no layer.
void AdjustmentsPanelTest::documentClosedUnderDialogGetsNoLayer()
{
    auto* first = newDocument();
    QVERIFY(first);
    const int firstRows = pictura::layers_api::rowCount(*first);
    auto* second = newDocument();
    QVERIFY(second && second != first);
    auto* registry = window_->registry();
    QVERIFY(registry);
    registry->refresh();
    QAction* levels = registry->action(layerAdjustmentId(QStringLiteral("Levels")));
    QVERIFY(levels && levels->isEnabled());

    bool shown = false;
    pictura::PicturaMainWindow* window = window_.get();
    pictura::test::driveNextDialog(pictura::LayerNewDialog::staticMetaObject, [&shown, window](QDialog* dialog) {
        shown = qobject_cast<pictura::LayerNewDialog*>(dialog) != nullptr;
        window->closeDocument(window->activeDocumentIndex(), false);
        dialog->accept();
    });
    levels->trigger();
    QCoreApplication::processEvents();

    QVERIFY(shown);
    QCOMPARE(window_->activeView(), first);
    QCOMPARE(pictura::layers_api::rowCount(*first), firstRows);
}

// While a transform is pending an adjustment icon creates nothing, and an
// Alt-click opens no dialog.
void AdjustmentsPanelTest::pendingTransformBlocksIcon()
{
    auto* view = newDocument();
    QVERIFY(view);
    QToolButton* button = panel()->buttonByIdForTest(QStringLiteral("levels"));
    QVERIFY(button);
    QTRY_VERIFY(button->isEnabled());
    const int before = pictura::layers_api::rowCount(*view);

    layers()->setTransformPending(true);
    bool shown = false;
    pictura::test::driveNextDialog(pictura::LayerNewDialog::staticMetaObject, [&shown](QDialog* dialog) {
        shown = true;
        dialog->reject();
    });
    QTest::mouseClick(button, Qt::LeftButton, Qt::AltModifier);
    QCoreApplication::processEvents();
    QTest::mouseClick(panel(), Qt::LeftButton, Qt::NoModifier, QPoint(1, 1));
    layers()->setTransformPending(false);

    QVERIFY(!shown);
    QCOMPARE(pictura::layers_api::rowCount(*view), before);
}

PICTURA_QT_TEST_MAIN(AdjustmentsPanelTest)
#include "tst_adjustments_panel.moc"
