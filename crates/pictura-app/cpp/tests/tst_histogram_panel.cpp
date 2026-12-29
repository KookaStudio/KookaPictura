#include <QtTest/QtTest>

#include <QtCore/QCoreApplication>
#include <QtCore/QElapsedTimer>
#include <QtCore/QScopeGuard>
#include <QtGui/QAction>
#include <QtGui/QColor>
#include <QtGui/QMouseEvent>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QMenu>
#include <QtWidgets/QSlider>
#include <QtWidgets/QToolButton>

#include "adjustment_dialog.h"
#include "color_contrast.h"
#include "frame.h"
#include "localization.h"
#include "panels/histogram_panel.h"
#include "panels/layers_panel_test_access.h"
#include "panels/properties_panel.h"
#include "theme.h"
#include "api/document_bridge.h"
#include "api/filters_bridge.h"
#include "api/layers_api.h"
#include "api/layers_bridge.h"
#include "api/paint_bridge.h"

#include "qt_test_support.h"

#include <algorithm>

using Mode = pictura::HistogramPanel::ViewMode;
using Field = pictura::HistogramStatsBlock::Field;

class HistogramPanelTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void compactViewIsDefault();
    void expandedViewShowsControls();
    void allChannelsViewStacksColorChannels();
    void compactViewKeepsChannel();
    void rgbChannelMenu();
    void grayChannelMenu();
    void cmykChannelMenu();
    void labChannelMenu();
    void alphaChannelSelectable();
    void allChannelsMenuDrivesTopmost();
    void channelColorPersistsInCompact();
    void statisticsShowWholeChannel();
    void hoverShowsLevelStatistics();
    void rangeDragNormalizes();
    void rangeClearsOnAnotherDocument();
    void statisticsToggle();
    void sourceMenuHiddenForSingleLayer();
    void selectedLayerSource();
    void compactViewReadsEntireImage();
    void adjustmentCompositeSource();
    void sourceFollowsLayerSelection();
    void cacheLevelRespectsPreference();
    void uncachedRefreshPaths();
    void refreshRunsOnWorker();
    void editReturnsToCache();
    void adjustmentDialogPreviewsBothHistograms();
    void adjustmentDialogCancelRestoresOriginal();
    void propertiesEditPreviewsBothHistograms();
    void propertiesEditCommitAndCancelEndPreview();
    void plotsStandOutInEveryTheme();

private:
    bool openDocument(int size = 16, const QString& mode = QStringLiteral("rgb"));
    bool fill(QRgb color);
    bool reread();
    void halfZeroHalfTwoHundred();
    void selectChannel(const QString& label);
    QAction* menuAction(QMenu& menu, const char* label);
    void populateMenu(QMenu& menu);
    void mouse(QEvent::Type type, int level, Qt::MouseButtons buttons);
    QString number(double value, int decimals = 2) const;
    void waitForPreview();
    bool setupPropertiesAdjustment(pictura::PropertiesPanel*& properties,
                                  pictura::LayersPanel*& layers);

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
    pictura::HistogramPanel* panel_ = nullptr;
    pictura::PictureView* view_ = nullptr;
    int cacheLevels_ = 4;
};

void HistogramPanelTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    cacheLevels_ = pictura::cache_levels();
}

void HistogramPanelTest::cleanup()
{
    pictura::set_cache_levels(cacheLevels_);
    if (window_) {
        while (window_->activeDocumentIndex() >= 0) {
            window_->closeDocument(window_->activeDocumentIndex(), false);
        }
    }
    panel_ = nullptr;
    view_ = nullptr;
}

bool HistogramPanelTest::openDocument(int size, const QString& mode)
{
    if (!window_->newDocument(QStringLiteral("Histogram"), size, size, mode, 8,
                              QStringLiteral("white"))) {
        return false;
    }
    view_ = window_->activeView();
    panel_ = window_->findChild<pictura::HistogramPanel*>(QStringLiteral("histogramPanel"));
    if (!view_ || !panel_) {
        return false;
    }
    view_->set_gpu_compute(false);
    // settle: drains the host's 120 ms panel refresh so it cannot land after
    // a test's own read; no hook marks it
    QTest::qWait(250);
    if (!panel_->waitForTest()) {
        return false;
    }
    panel_->resetForTest();
    panel_->setView(view_);
    return panel_->waitForTest();
}

bool HistogramPanelTest::fill(QRgb color)
{
    return pictura::edit_fill(*view_, color, -1, QStringLiteral("normal"), 100, false);
}

bool HistogramPanelTest::reread()
{
    panel_->refresh();
    return panel_->waitForTest();
}

void HistogramPanelTest::halfZeroHalfTwoHundred()
{
    QVERIFY(openDocument());
    QVERIFY(fill(qRgba(200, 200, 200, 255)));
    view_->select_rect(0, 0, 8, 16, QStringLiteral("new"), 0.0);
    QVERIFY(fill(qRgba(0, 0, 0, 255)));
    view_->deselect();
    QVERIFY(reread());
    panel_->setViewMode(Mode::Expanded);
    selectChannel(QStringLiteral("RGB"));
}

void HistogramPanelTest::selectChannel(const QString& label)
{
    const int index = panel_->channelLabelsForTest().indexOf(label);
    QVERIFY2(index >= 0, qPrintable(label));
    panel_->setChannelIndexForTest(index);
}

QAction* HistogramPanelTest::menuAction(QMenu& menu, const char* label)
{
    const QString text = QCoreApplication::translate("PicturaUi", label);
    for (QAction* action : menu.actions()) {
        if (action->text() == text) {
            return action;
        }
    }
    return nullptr;
}

void HistogramPanelTest::populateMenu(QMenu& menu)
{
    for (const char* label : {"Uncached Refresh", "Compact View", "Expanded View",
                              "All Channels View", "Show Channels In Color", "Show Statistics"}) {
        QAction* action = menu.addAction(QCoreApplication::translate("PicturaUi", label));
        action->setEnabled(false);
    }
    panel_->updatePanelMenu(&menu);
}

void HistogramPanelTest::mouse(QEvent::Type type, int level, Qt::MouseButtons buttons)
{
    pictura::HistogramView* plot = panel_->histogramForTest();
    // 256 levels across a 258-pixel plot (one-pixel frame): x = level + 1.
    plot->resize(258, 100);
    const QPointF at(level + 1, 50);
    const Qt::MouseButton button =
        type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton;
    QMouseEvent event(type, at, plot->mapToGlobal(at), button, buttons, Qt::NoModifier);
    QCoreApplication::sendEvent(plot, &event);
}

QString HistogramPanelTest::number(double value, int decimals) const
{
    return pictura::uiNumericLocale().toString(value, 'f', decimals);
}

void HistogramPanelTest::waitForPreview()
{
    QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    QElapsedTimer elapsed;
    elapsed.start();
    while (pictura::image_adjust_preview_busy(*view_) && elapsed.elapsed() < 5000) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }
    pictura::image_adjust_preview_poll(*view_);
    QCoreApplication::processEvents();
}

bool HistogramPanelTest::setupPropertiesAdjustment(pictura::PropertiesPanel*& properties,
                                                   pictura::LayersPanel*& layers)
{
    if (!openDocument() || !view_->add_adjustment(QStringLiteral("hue-saturation"))) {
        return false;
    }
    properties = window_->findChild<pictura::PropertiesPanel*>(QStringLiteral("propertiesPanel"));
    layers = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    if (!properties || !layers) {
        return false;
    }
    QString path;
    for (int i = 0; i < pictura::layers_api::rowCount(*view_); ++i) {
        const auto row = pictura::layers_api::rowAt(*view_, i);
        if (row.hasAdjustment) {
            path = row.path;
        }
    }
    if (path.isEmpty()) {
        return false;
    }
    properties->setView(view_);
    layers->setView(view_);
    if (!layersTest(*layers).selectRowForTest(path)) {
        return false;
    }
    view_->set_presented_view(0, 0, 0, 16, 16);
    properties->refresh();
    panel_->setViewMode(Mode::Expanded);
    selectChannel(QStringLiteral("Red"));
    return properties->pathForTest() == path && reread();
}

void HistogramPanelTest::compactViewIsDefault()
{
    QVERIFY(openDocument());

    QCOMPARE(panel_->viewMode(), Mode::Compact);
    QVERIFY(!panel_->controlsVisibleForTest());
    QVERIFY(!panel_->sourceVisibleForTest());
    QVERIFY(!panel_->statisticsVisibleForTest());
    QCOMPARE(panel_->channelPlotCountForTest(), 0);
    QCOMPARE(panel_->channelLabelForTest(), QStringLiteral("Colors"));
    QCOMPARE(panel_->seriesCountForTest(), 3);
}

void HistogramPanelTest::expandedViewShowsControls()
{
    QVERIFY(openDocument());
    QMenu menu;
    populateMenu(menu);
    QAction* expanded = menuAction(menu, "Expanded View");
    QVERIFY(expanded && expanded->isEnabled() && expanded->isCheckable());
    QVERIFY(menuAction(menu, "Compact View")->isChecked());

    expanded->trigger();
    QCOMPARE(panel_->viewMode(), Mode::Expanded);
    QVERIFY(panel_->controlsVisibleForTest());
    QVERIFY(panel_->refreshButtonForTest()->isVisibleTo(panel_));
    QVERIFY(panel_->statisticsVisibleForTest());
    QCOMPARE(panel_->channelPlotCountForTest(), 0);
    panel_->updatePanelMenu(&menu);
    QVERIFY(expanded->isChecked());
    QVERIFY(!menuAction(menu, "Compact View")->isChecked());
}

void HistogramPanelTest::allChannelsViewStacksColorChannels()
{
    QVERIFY(openDocument());
    QCOMPARE(pictura::channels_new_alpha(*view_), 0);
    QVERIFY(reread());

    panel_->setViewMode(Mode::AllChannels);
    QVERIFY(panel_->controlsVisibleForTest());
    QCOMPARE(panel_->channelLabelsForTest().size(), 7);
    QCOMPARE(panel_->channelPlotCountForTest(), 3);
    for (int plot = 0; plot < 3; ++plot) {
        QCOMPARE(panel_->channelPlotBinForTest(plot, 255), 256u);
    }
}

void HistogramPanelTest::compactViewKeepsChannel()
{
    QVERIFY(openDocument());
    QVERIFY(fill(qRgba(10, 20, 30, 255)));
    QVERIFY(reread());
    panel_->setViewMode(Mode::Expanded);
    selectChannel(QStringLiteral("Green"));

    panel_->setViewMode(Mode::Compact);
    QCOMPARE(panel_->channelLabelForTest(), QStringLiteral("Green"));
    QCOMPARE(panel_->seriesCountForTest(), 1);
    QCOMPARE(panel_->topBinForTest(20), 256u);
}

void HistogramPanelTest::rgbChannelMenu()
{
    QVERIFY(openDocument());
    QVERIFY(fill(qRgba(10, 20, 30, 255)));
    QVERIFY(reread());
    panel_->setViewMode(Mode::Expanded);

    QCOMPARE(panel_->channelLabelsForTest(),
             QStringList({QStringLiteral("RGB"), QStringLiteral("Red"), QStringLiteral("Green"),
                          QStringLiteral("Blue"), QStringLiteral("Luminosity"),
                          QStringLiteral("Colors")}));
    QCOMPARE(panel_->channelLabelForTest(), QStringLiteral("Colors"));

    selectChannel(QStringLiteral("Blue"));
    QCOMPARE(panel_->seriesCountForTest(), 1);
    QCOMPARE(panel_->topBinForTest(30), 256u);
    QCOMPARE(panel_->topBinForTest(10), 0u);
}

void HistogramPanelTest::grayChannelMenu()
{
    QVERIFY(openDocument(16, QStringLiteral("grayscale")));
    panel_->setViewMode(Mode::Expanded);

    QCOMPARE(panel_->channelLabelsForTest(), QStringList({QStringLiteral("Gray")}));
    QCOMPARE(panel_->channelLabelForTest(), QStringLiteral("Gray"));
    QCOMPARE(panel_->topBinForTest(255), 256u);
}

void HistogramPanelTest::cmykChannelMenu()
{
    QVERIFY(openDocument());
    panel_->setViewMode(Mode::Expanded);
    selectChannel(QStringLiteral("Luminosity"));
    QVERIFY(pictura::convert_image_mode(*view_, QStringLiteral("cmyk")));
    QVERIFY(reread());
    panel_->setViewMode(Mode::Expanded);

    QCOMPARE(panel_->channelLabelsForTest(),
             QStringList({QStringLiteral("Composite"), QStringLiteral("Cyan"),
                          QStringLiteral("Magenta"), QStringLiteral("Yellow"),
                          QStringLiteral("Black"), QStringLiteral("Luminosity"),
                          QStringLiteral("Colors")}));
    QCOMPARE(panel_->channelLabelForTest(), QStringLiteral("Colors"));
    QCOMPARE(panel_->seriesCountForTest(), 4);

    selectChannel(QStringLiteral("Cyan"));
    QCOMPARE(panel_->seriesCountForTest(), 1);
    quint64 total = 0;
    for (int level = 0; level < 256; ++level) {
        total += panel_->topBinForTest(level);
    }
    QCOMPARE(total, quint64(256));

    panel_->setViewMode(Mode::AllChannels);
    QCOMPARE(panel_->channelPlotCountForTest(), 4);
}

void HistogramPanelTest::labChannelMenu()
{
    QVERIFY(openDocument());
    QVERIFY(pictura::convert_image_mode(*view_, QStringLiteral("lab")));
    QVERIFY(reread());
    panel_->setViewMode(Mode::Expanded);

    QCOMPARE(panel_->channelLabelsForTest(),
             QStringList({QStringLiteral("Lightness"), QStringLiteral("a"),
                          QStringLiteral("b")}));
    QCOMPARE(panel_->channelLabelForTest(), QStringLiteral("Lightness"));
    QCOMPARE(panel_->seriesCountForTest(), 1);
    panel_->setShowChannelsInColor(true);
    QCOMPARE(panel_->seriesColorsForTest().value(0).name(), QStringLiteral("#dcdcdc"));
    panel_->setShowChannelsInColor(false);
    QCOMPARE(panel_->statForTest(Field::Pixels), number(256.0, 0));
    QVERIFY(!panel_->statForTest(Field::Mean).isEmpty());

    selectChannel(QStringLiteral("a"));
    quint64 total = 0;
    for (int level = 0; level < 256; ++level) {
        total += panel_->topBinForTest(level);
    }
    QCOMPARE(total, quint64(256));

    panel_->setViewMode(Mode::AllChannels);
    QCOMPARE(panel_->channelPlotCountForTest(), 3);
}

void HistogramPanelTest::alphaChannelSelectable()
{
    QVERIFY(openDocument());
    QCOMPARE(pictura::channels_new_alpha(*view_), 0);
    QVERIFY(reread());
    panel_->setViewMode(Mode::Expanded);

    const QStringList labels = panel_->channelLabelsForTest();
    QCOMPARE(labels.size(), 7);
    panel_->setChannelIndexForTest(6);
    QCOMPARE(panel_->seriesCountForTest(), 1);
    quint64 total = 0;
    for (int level = 0; level < 256; ++level) {
        QCOMPARE(quint64(panel_->topBinForTest(level)), panel_->binForTest(4, level));
        total += panel_->binForTest(4, level);
    }
    QCOMPARE(total, quint64(256));
}

void HistogramPanelTest::allChannelsMenuDrivesTopmost()
{
    QVERIFY(openDocument());
    QVERIFY(fill(qRgba(10, 20, 30, 255)));
    QVERIFY(reread());
    panel_->setViewMode(Mode::AllChannels);

    selectChannel(QStringLiteral("Red"));
    QCOMPARE(panel_->seriesCountForTest(), 1);
    QCOMPARE(panel_->topBinForTest(10), 256u);
    QCOMPARE(panel_->channelPlotBinForTest(0, 10), 256u);
    QCOMPARE(panel_->channelPlotBinForTest(1, 20), 256u);
    QCOMPARE(panel_->channelPlotBinForTest(2, 30), 256u);
}

void HistogramPanelTest::channelColorPersistsInCompact()
{
    QVERIFY(openDocument());
    panel_->setViewMode(Mode::Expanded);
    selectChannel(QStringLiteral("Red"));
    QMenu menu;
    populateMenu(menu);
    QAction* color = menuAction(menu, "Show Channels In Color");
    QVERIFY(color && color->isEnabled() && !color->isChecked());

    color->trigger();
    panel_->setViewMode(Mode::Compact);
    QCOMPARE(panel_->seriesColorsForTest().value(0).name(), QStringLiteral("#e65a5a"));
    panel_->setShowChannelsInColor(false);
    QCOMPARE(panel_->seriesColorsForTest().value(0).name(), QStringLiteral("#dcdcdc"));
}

void HistogramPanelTest::statisticsShowWholeChannel()
{
    halfZeroHalfTwoHundred();

    QCOMPARE(panel_->statForTest(Field::Mean), number(100.0));
    QCOMPARE(panel_->statForTest(Field::StdDev), number(100.0));
    QCOMPARE(panel_->statForTest(Field::Median), number(0.0, 0));
    QCOMPARE(panel_->statForTest(Field::Pixels), number(256.0, 0));
    QCOMPARE(panel_->statForTest(Field::CacheLevel), number(1.0, 0));
    QVERIFY(panel_->statForTest(Field::Level).isEmpty());
}

void HistogramPanelTest::hoverShowsLevelStatistics()
{
    halfZeroHalfTwoHundred();

    mouse(QEvent::MouseMove, 200, Qt::NoButton);
    QCOMPARE(panel_->statForTest(Field::Level), number(200.0, 0));
    QCOMPARE(panel_->statForTest(Field::Count), number(128.0, 0));
    QCOMPARE(panel_->statForTest(Field::Percentile), number(100.0));
}

void HistogramPanelTest::rangeDragNormalizes()
{
    halfZeroHalfTwoHundred();

    mouse(QEvent::MouseButtonPress, 220, Qt::LeftButton);
    mouse(QEvent::MouseMove, 10, Qt::LeftButton);
    mouse(QEvent::MouseButtonRelease, 10, Qt::NoButton);
    QCOMPARE(panel_->statForTest(Field::Level),
             QStringLiteral("%1…%2").arg(number(10.0, 0), number(220.0, 0)));
    QCOMPARE(panel_->statForTest(Field::Count), number(128.0, 0));
    QCOMPARE(panel_->statForTest(Field::Percentile), number(50.0));
}

// A range follows new bins through an edit, and is dropped for another
// document, whose levels it never described.
void HistogramPanelTest::rangeClearsOnAnotherDocument()
{
    halfZeroHalfTwoHundred();
    mouse(QEvent::MouseButtonPress, 220, Qt::LeftButton);
    mouse(QEvent::MouseMove, 10, Qt::LeftButton);
    mouse(QEvent::MouseButtonRelease, 10, Qt::NoButton);
    const QString range = QStringLiteral("%1…%2").arg(number(10.0, 0), number(220.0, 0));
    QCOMPARE(panel_->statForTest(Field::Level), range);

    QVERIFY(fill(qRgba(200, 200, 200, 255)));
    QVERIFY(reread());
    QCOMPARE(panel_->statForTest(Field::Level), range);
    QCOMPARE(panel_->statForTest(Field::Percentile), number(100.0));

    QVERIFY(window_->newDocument(QStringLiteral("Other"), 16, 16, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    panel_->setView(window_->activeView());
    QVERIFY(panel_->waitForTest());
    QVERIFY(panel_->statForTest(Field::Level).isEmpty());
    QVERIFY(panel_->statForTest(Field::Count).isEmpty());
}

void HistogramPanelTest::statisticsToggle()
{
    QVERIFY(openDocument());
    panel_->setViewMode(Mode::Expanded);
    QMenu menu;
    populateMenu(menu);
    QAction* statistics = menuAction(menu, "Show Statistics");
    QVERIFY(statistics && statistics->isChecked());

    statistics->trigger();
    QVERIFY(!panel_->statisticsVisibleForTest());
    QVERIFY(panel_->controlsVisibleForTest());
    statistics->trigger();
    QVERIFY(panel_->statisticsVisibleForTest());
}

void HistogramPanelTest::sourceMenuHiddenForSingleLayer()
{
    QVERIFY(openDocument());
    panel_->setViewMode(Mode::Expanded);
    QVERIFY(!panel_->sourceVisibleForTest());

    QVERIFY(view_->add_layer(0) >= 0);
    QVERIFY(reread());
    QVERIFY(panel_->sourceVisibleForTest());
    panel_->setViewMode(Mode::Compact);
    QVERIFY(!panel_->sourceVisibleForTest());
}

void HistogramPanelTest::selectedLayerSource()
{
    QVERIFY(openDocument());
    QVERIFY(view_->add_layer(0) >= 0);
    QVERIFY(fill(qRgba(0, 0, 0, 255)));
    view_->set_active_layer(QStringLiteral("0"));
    QVERIFY(reread());
    panel_->setViewMode(Mode::Expanded);
    QCOMPARE(panel_->binForTest(0, 0), quint64(256));

    panel_->setSourceIndexForTest(1);
    QVERIFY(panel_->waitForTest());
    QCOMPARE(panel_->binForTest(0, 255), quint64(256));
    QCOMPARE(panel_->binForTest(0, 0), quint64(0));
}

// Compact View hides the Source menu, so it reads Entire Image at once rather
// than keep the hidden source's bins until the next edit.
void HistogramPanelTest::compactViewReadsEntireImage()
{
    QVERIFY(openDocument());
    QVERIFY(view_->add_layer(0) >= 0);
    QVERIFY(fill(qRgba(0, 0, 0, 255)));
    view_->set_active_layer(QStringLiteral("0"));
    QVERIFY(reread());
    panel_->setViewMode(Mode::Expanded);
    panel_->setSourceIndexForTest(1);
    QVERIFY(panel_->waitForTest());
    QCOMPARE(panel_->binForTest(0, 255), quint64(256));

    panel_->setViewMode(Mode::Compact);
    QVERIFY(panel_->waitForTest());
    QCOMPARE(panel_->binForTest(0, 0), quint64(256));
    QCOMPARE(panel_->binForTest(0, 255), quint64(0));

    panel_->setViewMode(Mode::Expanded);
    QVERIFY(panel_->waitForTest());
    QCOMPARE(panel_->sourceIndexForTest(), 1);
    QCOMPARE(panel_->binForTest(0, 255), quint64(256));
}

void HistogramPanelTest::adjustmentCompositeSource()
{
    QVERIFY(openDocument());
    QVERIFY(view_->add_adjustment(QStringLiteral("invert")));
    QVERIFY(view_->add_layer(1) >= 0);
    QVERIFY(fill(qRgba(90, 90, 90, 255)));
    view_->set_active_layer(QStringLiteral("1"));
    QVERIFY(reread());
    panel_->setViewMode(Mode::Expanded);
    QVERIFY(panel_->sourceEnabledForTest(2));

    panel_->setSourceIndexForTest(2);
    QVERIFY(panel_->waitForTest());
    QCOMPARE(panel_->binForTest(0, 0), quint64(256));
    QCOMPARE(panel_->binForTest(0, 90), quint64(0));

    view_->set_active_layer(QStringLiteral("2"));
    QVERIFY(reread());
    QVERIFY(!panel_->sourceEnabledForTest(2));
    QCOMPARE(panel_->sourceIndexForTest(), 0);
    QCOMPARE(panel_->binForTest(0, 90), quint64(256));
}

// A layer picked in the Layers panel moves a layer-scoped source with no
// document change: Selected Layer re-reads, Adjustment Composite falls back.
void HistogramPanelTest::sourceFollowsLayerSelection()
{
    QVERIFY(openDocument());
    QVERIFY(view_->add_adjustment(QStringLiteral("invert")));
    QVERIFY(view_->add_layer(1) >= 0);
    QVERIFY(fill(qRgba(90, 90, 90, 255)));
    view_->set_active_layer(QStringLiteral("2"));
    QVERIFY(reread());
    panel_->setViewMode(Mode::Expanded);
    panel_->setSourceIndexForTest(1);
    QVERIFY(panel_->waitForTest());
    QCOMPARE(panel_->binForTest(0, 90), quint64(256));

    auto* layers = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(layers);
    // settle: the Layers panel rebuilds its rows on the host's 120 ms timer
    QTest::qWait(250);
    QVERIFY(layersTest(*layers).selectRowForTest(QStringLiteral("0")));
    QCOMPARE(view_->active_layer_path(), QStringLiteral("0"));
    QVERIFY(panel_->waitForTest());
    QCOMPARE(panel_->sourceIndexForTest(), 1);
    QCOMPARE(panel_->binForTest(0, 255), quint64(256));

    QVERIFY(layersTest(*layers).selectRowForTest(QStringLiteral("1")));
    QVERIFY(panel_->sourceEnabledForTest(2));
    panel_->setSourceIndexForTest(2);
    QVERIFY(panel_->waitForTest());
    QCOMPARE(panel_->binForTest(0, 0), quint64(256));

    QVERIFY(layersTest(*layers).selectRowForTest(QStringLiteral("0")));
    QVERIFY(!panel_->sourceEnabledForTest(2));
    QCOMPARE(panel_->sourceIndexForTest(), 0);
    QVERIFY(panel_->waitForTest());
    QCOMPARE(panel_->binForTest(0, 90), quint64(256));
}

void HistogramPanelTest::cacheLevelRespectsPreference()
{
    pictura::set_cache_levels(2);
    QVERIFY(openDocument(1024));

    QCOMPARE(panel_->cacheLevelForTest(), 2);
    QVERIFY(panel_->warningVisibleForTest());
    QCOMPARE(panel_->pixelsForTest(), quint64(512) * 512);
}

void HistogramPanelTest::uncachedRefreshPaths()
{
    QVERIFY(openDocument(1024));
    panel_->setViewMode(Mode::Expanded);
    QMenu menu;
    populateMenu(menu);
    const QList<std::function<void()>> paths = {
        [this] { panel_->refreshButtonForTest()->click(); },
        [this] { panel_->warningButtonForTest()->click(); },
        [this] { mouse(QEvent::MouseButtonDblClick, 100, Qt::LeftButton); },
        [this, &menu] { menuAction(menu, "Uncached Refresh")->trigger(); },
    };
    for (int path = 0; path < paths.size(); ++path) {
        QVERIFY(reread());
        QCOMPARE(panel_->cacheLevelForTest(), 3);
        QVERIFY(panel_->warningVisibleForTest());

        paths[path]();
        QVERIFY(panel_->waitForTest());
        QCOMPARE(panel_->cacheLevelForTest(), 1);
        QVERIFY2(!panel_->warningVisibleForTest(), qPrintable(QString::number(path)));
        QCOMPARE(panel_->pixelsForTest(), quint64(1024) * 1024);
    }
}

void HistogramPanelTest::refreshRunsOnWorker()
{
    QVERIFY(openDocument(1024));
    pictura::histogram_set_delay_for_test(*view_, 500);
    panel_->refresh();
    QVERIFY2(!panel_->waitForTest(0), "the cached read is still held on its worker");

    pictura::histogram_set_delay_for_test(*view_, 0);
    panel_->uncachedRefresh();
    QVERIFY(panel_->waitForTest());
    QCOMPARE(panel_->cacheLevelForTest(), 1);
    QCOMPARE(panel_->pixelsForTest(), quint64(1024) * 1024);
}

void HistogramPanelTest::editReturnsToCache()
{
    QVERIFY(openDocument(1024));
    panel_->uncachedRefresh();
    QVERIFY(panel_->waitForTest());
    QCOMPARE(panel_->cacheLevelForTest(), 1);

    QVERIFY(fill(qRgba(40, 40, 40, 255)));
    QTRY_COMPARE_WITH_TIMEOUT(panel_->cacheLevelForTest(), 3, 5000);
    QVERIFY(panel_->warningVisibleForTest());
    QCOMPARE(panel_->binForTest(0, 40), panel_->pixelsForTest());
}

void HistogramPanelTest::adjustmentDialogPreviewsBothHistograms()
{
    QVERIFY(openDocument());
    QVERIFY(fill(qRgba(100, 100, 100, 255)));
    QVERIFY(reread());
    panel_->setViewMode(Mode::Expanded);
    selectChannel(QStringLiteral("Red"));
    QCOMPARE(panel_->binForTest(0, 100), quint64(256));

    const auto defaultBlock = pictura::image_adjustment_default(
        QStringLiteral("hue-saturation"), 0, 0xffffff, false);
    const QByteArray block(reinterpret_cast<const char*>(defaultBlock.data()),
                           qsizetype(defaultBlock.size()));
    auto dialog = pictura::makeAdjustmentDialog(QStringLiteral("hue-saturation"), view_, block,
                                                QRect(), window_.get());
    auto* lightness = dialog->findChild<QSlider*>(QStringLiteral("lightnessSlider"));
    QVERIFY(lightness);
    lightness->setValue(-100);
    waitForPreview();
    QTRY_VERIFY_WITH_TIMEOUT(panel_->previewActiveForTest(), 5000);
    QTRY_COMPARE_WITH_TIMEOUT(panel_->binForTest(0, 0), quint64(256), 5000);
    QCOMPARE(panel_->originalBinForTest(0, 100), quint64(256));
    QCOMPARE(panel_->originalBinForTest(0, 0), quint64(0));
    QCOMPARE(panel_->seriesCountForTest(), 2);
    QCOMPARE(panel_->statForTest(Field::Mean), number(0.0));
    dialog->reject();
    QTRY_VERIFY_WITH_TIMEOUT(!panel_->previewActiveForTest(), 5000);
}

void HistogramPanelTest::adjustmentDialogCancelRestoresOriginal()
{
    QVERIFY(openDocument());
    QVERIFY(fill(qRgba(100, 100, 100, 255)));
    QVERIFY(reread());
    panel_->setViewMode(Mode::Expanded);
    selectChannel(QStringLiteral("Red"));

    const auto defaultBlock = pictura::image_adjustment_default(
        QStringLiteral("hue-saturation"), 0, 0xffffff, false);
    const QByteArray block(reinterpret_cast<const char*>(defaultBlock.data()),
                           qsizetype(defaultBlock.size()));
    auto dialog = pictura::makeAdjustmentDialog(QStringLiteral("hue-saturation"), view_, block,
                                                QRect(), window_.get());
    auto* lightness = dialog->findChild<QSlider*>(QStringLiteral("lightnessSlider"));
    auto* preview = dialog->findChild<QCheckBox*>(QStringLiteral("adjustmentPreview"));
    QVERIFY(lightness && preview && preview->isChecked());
    lightness->setValue(-100);
    waitForPreview();
    QTRY_VERIFY_WITH_TIMEOUT(panel_->previewActiveForTest(), 5000);
    QTRY_COMPARE_WITH_TIMEOUT(panel_->binForTest(0, 0), quint64(256), 5000);

    preview->setChecked(false);
    QTRY_VERIFY_WITH_TIMEOUT(!panel_->previewActiveForTest(), 5000);
    QCOMPARE(panel_->seriesCountForTest(), 1);
    QCOMPARE(panel_->binForTest(0, 100), quint64(256));
    QCOMPARE(panel_->binForTest(0, 0), quint64(0));

    preview->setChecked(true);
    waitForPreview();
    QTRY_VERIFY_WITH_TIMEOUT(panel_->previewActiveForTest(), 5000);
    QTRY_COMPARE_WITH_TIMEOUT(panel_->binForTest(0, 0), quint64(256), 5000);

    dialog->reject();
    QTRY_VERIFY_WITH_TIMEOUT(!panel_->previewActiveForTest(), 5000);
    QCOMPARE(panel_->seriesCountForTest(), 1);
    QCOMPARE(panel_->binForTest(0, 100), quint64(256));
    QCOMPARE(panel_->binForTest(0, 0), quint64(0));
}

void HistogramPanelTest::propertiesEditPreviewsBothHistograms()
{
    pictura::PropertiesPanel* properties = nullptr;
    pictura::LayersPanel* layers = nullptr;
    QVERIFY(setupPropertiesAdjustment(properties, layers));
    auto* lightness =
        qobject_cast<QSlider*>(properties->controlForTest(QStringLiteral("lightness")));
    QVERIFY(lightness);
    QCOMPARE(panel_->binForTest(0, 255), quint64(256));

    lightness->setValue(-100);
    QCoreApplication::processEvents();
    QTRY_VERIFY_WITH_TIMEOUT(panel_->previewActiveForTest(), 5000);
    QTRY_COMPARE_WITH_TIMEOUT(panel_->binForTest(0, 0), quint64(256), 5000);
    QCOMPARE(panel_->originalBinForTest(0, 255), quint64(256));
    QCOMPARE(panel_->originalBinForTest(0, 0), quint64(0));
    QCOMPARE(panel_->seriesCountForTest(), 2);
}

void HistogramPanelTest::propertiesEditCommitAndCancelEndPreview()
{
    pictura::PropertiesPanel* properties = nullptr;
    pictura::LayersPanel* layers = nullptr;
    QVERIFY(setupPropertiesAdjustment(properties, layers));
    auto* lightness =
        qobject_cast<QSlider*>(properties->controlForTest(QStringLiteral("lightness")));
    QVERIFY(lightness);

    lightness->setValue(-100);
    QCoreApplication::processEvents();
    QTRY_VERIFY_WITH_TIMEOUT(panel_->previewActiveForTest(), 5000);
    QTRY_COMPARE_WITH_TIMEOUT(panel_->binForTest(0, 0), quint64(256), 5000);

    properties->commitForTest();
    QTRY_VERIFY_WITH_TIMEOUT(!panel_->previewActiveForTest(), 5000);
    QCOMPARE(panel_->seriesCountForTest(), 1);
    QCOMPARE(panel_->binForTest(0, 0), quint64(256));
    QCOMPARE(panel_->binForTest(0, 255), quint64(0));

    lightness->setValue(100);
    QCoreApplication::processEvents();
    QTRY_VERIFY_WITH_TIMEOUT(panel_->previewActiveForTest(), 5000);
    QTRY_COMPARE_WITH_TIMEOUT(panel_->binForTest(0, 255), quint64(256), 5000);
    QCOMPARE(panel_->originalBinForTest(0, 0), quint64(256));

    pictura::adjustment_cancel(*view_);
    QTRY_VERIFY_WITH_TIMEOUT(!panel_->previewActiveForTest(), 5000);
    QCOMPARE(panel_->seriesCountForTest(), 1);
    QCOMPARE(panel_->binForTest(0, 0), quint64(256));
    QCOMPARE(panel_->binForTest(0, 255), quint64(0));
}

namespace {

// Contrast of one level's bar, sampled near its foot, against the background.
double barContrast(pictura::HistogramView& plot, int level, const QColor& background)
{
    const QImage image = plot.grab().toImage();
    const int x = 1 + level * (image.width() - 2) / 256;
    const int y = image.height() - 5;
    // A bar covers the pixel whose center it holds, which is this one or the next.
    return std::max(pictura::contrastRatio(image.pixelColor(x, y), background),
                    pictura::contrastRatio(image.pixelColor(x + 1, y), background));
}

} // namespace

void HistogramPanelTest::plotsStandOutInEveryTheme()
{
    QVERIFY(openDocument());
    QVERIFY(fill(qRgb(64, 128, 192)));
    QVERIFY(reread());
    panel_->setViewMode(Mode::Expanded);
    QVector<quint32> adjustedBins(256, 0);
    QVector<quint32> originalBins(256, 0);
    adjustedBins[64] = 1;
    originalBins[192] = 1;
    pictura::HistogramView preview;
    preview.resize(258, 100);
    preview.setSeries({{adjustedBins, QColor(220, 220, 220)},
                       {originalBins, QColor(150, 150, 150, 140), true}});

    const int original = window_->themeFamily();
    const auto restore = qScopeGuard([&] { window_->setThemeFamily(original); });
    for (int family = 0; family < pictura::Theme::kFamilyCount; ++family) {
        window_->setThemeFamily(family);
        const QByteArray name =
            pictura::Theme::familyName(pictura::Theme::familyFromIndex(family)).toUtf8();
        const QColor background = pictura::Theme::tokenColor(QStringLiteral("surface-input"));
        pictura::HistogramView& plot = *panel_->histogramForTest();
        selectChannel(QStringLiteral("Colors"));
        QCOMPARE(panel_->seriesCountForTest(), 3);
        for (int level : {64, 128, 192}) {
            QVERIFY2(barContrast(plot, level, background) >= 3.0, name.constData());
        }
        selectChannel(QStringLiteral("Red"));
        QCOMPARE(panel_->seriesCountForTest(), 1);
        QVERIFY2(barContrast(plot, 64, background) >= 3.0, name.constData());

        const double adjusted = barContrast(preview, 64, background);
        const double before = barContrast(preview, 192, background);
        QVERIFY2(before >= 1.4, name.constData());
        QVERIFY2(before < adjusted, name.constData());
    }
}

PICTURA_QT_TEST_MAIN(HistogramPanelTest)
#include "tst_histogram_panel.moc"
