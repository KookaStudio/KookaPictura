// The menu enablement matrix through the real registry: the catalogue's rows
// AND the command providers, read from one document snapshot per refresh.

#include <QtTest/QtTest>

#include <QtGui/QAction>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMenuBar>

#include <memory>

#include "api/document_bridge.h"
#include "api/layers_bridge.h"
#include "commands.h"
#include "frame.h"

#include "qt_test_support.h"

namespace {

constexpr char kDefinePattern[] = "edit.define.pattern";
constexpr char kCutout[] = "filter.artistic.cutout";
constexpr char kGaussian[] = "filter.blur.gaussian.blur";
constexpr char kMedian[] = "filter.noise.median";
constexpr char kLevels[] = "image.adjustments.levels";
constexpr char kCurves[] = "image.adjustments.curves";
constexpr char kVibrance[] = "image.adjustments.vibrance";
constexpr char kVibranceLayer[] = "layer.new.adjustment.layer.vibrance";

} // namespace

class MenuEnablementTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void init();
    void cleanup();
    void noDocumentGreysDocumentCommands();
    void rowAndProviderBothApply();
    void stateIsReadOncePerRefresh();
    void thirtyTwoBitGreysFiltersAndAdjustments();
    void sixteenBitGreysEightBitFilters();
    void indexedColorGreysFilters();
    void selectionCommandsFollowTheSelection();
    void mergeNeedsTwoLayers();
    void disabledStaysInMenuAndShortcutIsDead();

private:
    bool enabled(const char* id) const;
    pictura::PictureView* open(const QString& mode, int depth, QString* maskPath = nullptr);

    std::unique_ptr<pictura::test::ScopedStateHome> home_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void MenuEnablementTest::init()
{
    home_ = std::make_unique<pictura::test::ScopedStateHome>();
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_);
}

void MenuEnablementTest::cleanup()
{
    while (window_ && window_->activeDocumentIndex() >= 0) {
        window_->closeDocument(window_->activeDocumentIndex(), false);
    }
    window_.reset();
    home_.reset();
}

bool MenuEnablementTest::enabled(const char* id) const
{
    window_->registry()->refresh();
    QAction* action = window_->registry()->action(QString::fromLatin1(id));
    if (!action) {
        qWarning("no action for %s", id);
        return false;
    }
    return action->isEnabled();
}

pictura::PictureView* MenuEnablementTest::open(const QString& mode, int depth, QString* maskPath)
{
    // Created at 8 bits and converted, as Image > Mode does.
    auto* view = new pictura::PictureView(window_.get());
    if (!pictura::create_document(*view, 32, 32, mode, 8, 0xffffffu, false, 72.0, false)) {
        delete view;
        return nullptr;
    }
    window_->addDocument(view, QString());
    QCoreApplication::processEvents();
    // At 16 and 32 bits a filter edits a layer mask but not native pixels, so
    // the filter rows are read against a mask target, added before the
    // conversion as tst_mode_availability does.
    if (maskPath) {
        view = window_->activeView();
        view->add_layer(-1);
        if (!view->select_rect(2, 2, 6, 6, QStringLiteral("new"), 0.0)
            || !pictura::layer_mask_add(*view, QStringLiteral("reveal-selection"))) {
            return nullptr;
        }
        *maskPath = pictura::mask_edit_target_get(*view);
        view->deselect();
    }
    if (depth != 8 && !pictura::convert_image_depth(*window_->activeView(), depth)) {
        return nullptr;
    }
    QCoreApplication::processEvents();
    return window_->activeView();
}

// [me_no_document]
void MenuEnablementTest::noDocumentGreysDocumentCommands()
{
    for (const char* id : {pictura::command_ids::FileNew, pictura::command_ids::FileOpen,
                           pictura::command_ids::EditPreferencesGeneral}) {
        QVERIFY2(enabled(id), id);
    }
    for (const char* id : {pictura::command_ids::ImageImageSize, pictura::command_ids::SelectAll,
                           pictura::command_ids::LayerNewLayer,
                           kDefinePattern,
                           pictura::command_ids::ViewZoomIn}) {
        QVERIFY2(!enabled(id), id);
    }
}

// [me_combined]
void MenuEnablementTest::rowAndProviderBothApply()
{
    pictura::CommandRegistry registry;
    pictura::CommandSpec plain{QStringLiteral("test.free"), {QStringLiteral("Test"), QStringLiteral("Free")},
                              QStringLiteral("Free")};
    plain.implemented = true;
    pictura::CommandSpec needsDocument{QStringLiteral("test.document"),
                                       {QStringLiteral("Test"), QStringLiteral("Document")},
                                       QStringLiteral("Document")};
    needsDocument.implemented = true;
    needsDocument.needs.document = true;
    registry.add(plain);
    registry.add(needsDocument);
    QMenuBar bar;
    registry.buildMenuBar(&bar);
    for (const QString& id : {plain.id, needsDocument.id}) {
        registry.setHandler(id, [] {});
    }
    registry.setDocumentStateProvider([] { return pictura::CommandDocumentState{}; });
    registry.setEnabledProvider(plain.id, [] { return false; });
    registry.setEnabledProvider(needsDocument.id, [] { return true; });
    registry.refresh();
    QVERIFY(!registry.action(plain.id)->isEnabled());
    QVERIFY(!registry.action(needsDocument.id)->isEnabled());

    registry.setEnabledProvider(plain.id, [] { return true; });
    registry.refresh();
    QVERIFY(registry.action(plain.id)->isEnabled());
}

// [me_snapshot]
void MenuEnablementTest::stateIsReadOncePerRefresh()
{
    QVERIFY(open(QStringLiteral("rgb"), 8));
    pictura::CommandRegistry* registry = window_->registry();
    auto calls = std::make_shared<int>(0);
    registry->setDocumentStateProvider([calls, window = window_.get()] {
        ++*calls;
        pictura::PictureView* view = window->activeView();
        if (!view) {
            return pictura::CommandDocumentState{};
        }
        const pictura::EnablementState state = pictura::enablement_state(*view);
        return pictura::CommandDocumentState{true, state.mode, state.depth,
                                             state.selection, int(state.layers)};
    });
    registry->refresh();
    QCOMPARE(*calls, 1);
    QVERIFY(registry->describe().size() > 500);
    QCOMPARE(*calls, 2);
}

// [me_filter_32] [me_adjust_32]
void MenuEnablementTest::thirtyTwoBitGreysFiltersAndAdjustments()
{
    QString mask;
    pictura::PictureView* view = open(QStringLiteral("rgb"), 32, &mask);
    QVERIFY(view);
    QVERIFY(enabled(kLevels));
    QVERIFY(enabled(kVibranceLayer));
    QVERIFY(!enabled(kCurves));
    QVERIFY(!enabled(kVibrance));
    QVERIFY(pictura::mask_edit_target_set(*view, mask));
    QVERIFY(enabled(kGaussian));
    QVERIFY(!enabled(kCutout));
    QVERIFY(!enabled(kMedian));
}

// [me_filter_16]
void MenuEnablementTest::sixteenBitGreysEightBitFilters()
{
    QString mask;
    pictura::PictureView* view = open(QStringLiteral("rgb"), 16, &mask);
    QVERIFY(view);
    QVERIFY(enabled(kCurves));
    QVERIFY(pictura::mask_edit_target_set(*view, mask));
    QVERIFY(enabled(kMedian));
    QVERIFY(!enabled(kCutout));
    QVERIFY(!enabled(pictura::command_ids::FilterFilterGallery));
}

// [me_filter_indexed]
void MenuEnablementTest::indexedColorGreysFilters()
{
    pictura::PictureView* view = open(QStringLiteral("rgb"), 8);
    QVERIFY(view);
    QVERIFY(enabled(kGaussian));
    QVERIFY(pictura::convert_to_indexed(*view, 0, 256, 0, 0));
    QCOMPARE(QString(pictura::image_mode(*view)), QStringLiteral("indexed"));
    QVERIFY(!enabled(kGaussian));
}

// [me_selection]
void MenuEnablementTest::selectionCommandsFollowTheSelection()
{
    QVERIFY(open(QStringLiteral("rgb"), 8));
    const char* ids[] = {pictura::command_ids::SelectDeselect, pictura::command_ids::SelectInverse,
                         pictura::command_ids::SelectModifyFeather};
    for (const char* id : ids) {
        QVERIFY2(!enabled(id), id);
    }
    QVERIFY(window_->registry()->dispatch(QString::fromLatin1(pictura::command_ids::SelectAll)));
    for (const char* id : ids) {
        QVERIFY2(enabled(id), id);
    }
}

// [me_merge_down]
void MenuEnablementTest::mergeNeedsTwoLayers()
{
    pictura::PictureView* view = open(QStringLiteral("rgb"), 8);
    QVERIFY(view);
    QCOMPARE(view->layer_count(), 1);
    QVERIFY(!enabled(pictura::command_ids::LayerMergeLayers));
}

// [me_greyed]
void MenuEnablementTest::disabledStaysInMenuAndShortcutIsDead()
{
    const QString imageSize = QString::fromLatin1(pictura::command_ids::ImageImageSize);
    QMenu* image = window_->registry()->menu({QStringLiteral("Image")});
    QVERIFY(image);
    QAction* action = window_->registry()->action(imageSize);
    QVERIFY(action);
    QVERIFY(image->actions().contains(action));
    QVERIFY(action->isVisible());

    int ran = 0;
    window_->registry()->setHandler(imageSize, [&ran] { ++ran; });
    window_->registry()->refresh();
    QVERIFY(!action->isEnabled());
    window_->show();
    QVERIFY(QTest::qWaitForWindowActive(window_.get()));
    QTest::keyClick(window_.get(), Qt::Key_I, Qt::ControlModifier | Qt::AltModifier);
    QCOMPARE(ran, 0);
}

PICTURA_QT_TEST_MAIN(MenuEnablementTest)
#include "tst_menu_enablement.moc"
