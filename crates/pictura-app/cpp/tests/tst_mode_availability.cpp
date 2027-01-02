#include <QtTest/QtTest>
#include <QtCore/QTimer>
#include <QtCore/QAbstractItemModel>
#include <QtGui/QAction>
#include <QtWidgets/QApplication>
#include <QtWidgets/QComboBox>

#include "api/document_bridge.h"
#include "api/filters_bridge.h"
#include "api/layers_bridge.h"
#include "api/paint_bridge.h"
#include "api/selection_bridge.h"
#include "commands.h"
#include "filter_commands.h"
#include "filter_param_controls.h"
#include "filter_preview_dialog.h"
#include "frame.h"
#include "tools.h"
#include "qt_test_support.h"

class ModeAvailabilityTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void filterBitmapIndexed();
    void filterGalleryDepth();
    void smartSharpenHdr();
    void selectionColorRestrictions();
    void selectionSaveLoadHdr();
    void magneticLassoDepth();
    void healingDepth();
    void healingSixteen();
    void differenceCloudsHdr();
    void nativeFilter();
    void toolRestrictions();
    void hdrTools();
    void hdrFillLayers();
    void switchDocuments();
    void adjustmentMatrix();
    void adjustmentMask();
    void matchColorMode();
    void operationOrigin();
    void operationStale();
    void operationReplacement();

private:
    pictura::PictureView* newDoc(const QString& name)
    {
        if (!window_->newDocument(name, 20, 16, QStringLiteral("rgb"), 8,
                                  QStringLiteral("white"))) {
            return nullptr;
        }
        window_->refresh();
        return window_->activeView();
    }

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void ModeAvailabilityTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_);
}

void ModeAvailabilityTest::cleanup()
{
    window_->setActiveTool(pictura::ToolId::Move);
    while (window_->activeDocumentIndex() >= 0) {
        window_->closeDocument(window_->activeDocumentIndex(), false);
    }
}

void ModeAvailabilityTest::filterBitmapIndexed()
{
    for (bool bitmap : {false, true}) {
        auto* view = newDoc(bitmap ? QStringLiteral("Bitmap") : QStringLiteral("Indexed"));
        QVERIFY(view);
        if (bitmap) {
            QVERIFY(pictura::convert_image_mode(*view, QStringLiteral("grayscale")));
            QVERIFY(pictura::convert_to_bitmap(*view, 0));
        } else {
            QVERIFY(pictura::convert_to_indexed(*view, 0, 256, 0, 0));
        }
        window_->refresh();
        const auto before = view->history_index();
        QVERIFY(!pictura::filter_document_takes(*view, QStringLiteral("gaussian-blur")));
        const QString command = pictura::commandIdForPath({QStringLiteral("Filter"), QStringLiteral("Blur"), QStringLiteral("Gaussian Blur")});
        auto* action = window_->registry()->action(command);
        QVERIFY(action);
        QVERIFY(!action->isEnabled());
        QVERIFY(!pictura::apply_filter_params(*view, QStringLiteral("gaussian-blur"), {2.0}));
        QCOMPARE(view->history_index(), before);
        window_->closeDocument(window_->activeDocumentIndex(), false);
    }
}

void ModeAvailabilityTest::filterGalleryDepth()
{
    for (int depth : {16, 32}) {
        auto* view = newDoc(QStringLiteral("Depth"));
        QVERIFY(view);
        QVERIFY(pictura::convert_image_depth(*view, depth));
        window_->refresh();
        auto* action = window_->registry()->action(QString::fromLatin1(pictura::command_ids::FilterFilterGallery));
        QVERIFY(action);
        QVERIFY(!action->isEnabled());
        const auto before = view->history_index();
        QVERIFY(!pictura::apply_filter_stack(*view, {QStringLiteral("cutout")}, {4.0, 4.0, 2.0}));
        QCOMPARE(view->history_index(), before);
        window_->closeDocument(window_->activeDocumentIndex(), false);
    }
}

void ModeAvailabilityTest::smartSharpenHdr()
{
    auto* view = newDoc(QStringLiteral("HDR sharpen"));
    QVERIFY(view);
    QVERIFY(pictura::convert_image_depth(*view, 32));
    const auto* spec = pictura::filterCommandForKind(QStringLiteral("smart-sharpen"));
    QVERIFY(spec);
    pictura::FilterPreviewDialog dialog(view, *spec);
    auto* controls = dialog.findChild<pictura::FilterParamControls*>();
    QVERIFY(controls);
    const auto rows = controls->rows();
    QCOMPARE(rows.size(), 12);
    for (int i = 6; i < 12; ++i) QVERIFY(!rows.at(i)->isEnabled());
    const int before = view->history_count();
    QVERIFY(!pictura::apply_filter_params(*view, QStringLiteral("smart-sharpen"),
                                          {100, 1, 0, 0, 0, 0, 25, 50, 1, 0, 50, 1}));
    QCOMPARE(view->history_count(), before);
}

void ModeAvailabilityTest::selectionColorRestrictions()
{
    auto* view = newDoc(QStringLiteral("HDR selection"));
    QVERIFY(view);
    QVERIFY(pictura::convert_image_depth(*view, 32));
    QVERIFY(view->select_rect(2, 2, 6, 6, QStringLiteral("new"), 0.0));
    window_->refresh();
    for (const char* id : {pictura::command_ids::SelectGrow, pictura::command_ids::SelectSimilar, pictura::command_ids::SelectColorRange}) {
        auto* action = window_->registry()->action(QString::fromLatin1(id));
        QVERIFY(action);
        QVERIFY(!action->isEnabled());
    }
    const auto before = view->history_index();
    QVERIFY(!view->magic_wand(1, 1, 20, true, QStringLiteral("new")));
    QVERIFY(!view->grow_selection(20));
    QVERIFY(!view->similar_selection(20));
    QVERIFY(!pictura::color_range_available(*view));
    QCOMPARE(view->history_index(), before);
    window_->closeDocument(window_->activeDocumentIndex(), false);
    view = newDoc(QStringLiteral("Bitmap selection"));
    QVERIFY(view);
    QVERIFY(pictura::convert_image_mode(*view, QStringLiteral("grayscale")));
    QVERIFY(pictura::convert_to_bitmap(*view, 0));
    QVERIFY(view->select_rect(2, 2, 6, 6, QStringLiteral("new"), 0.0));
    const auto bitmapBefore = view->history_index();
    QVERIFY(!view->magic_wand(1, 1, 20, true, QStringLiteral("new")));
    QVERIFY(!view->grow_selection(20));
    QVERIFY(!view->similar_selection(20));
    QVERIFY(!pictura::color_range_available(*view));
    QCOMPARE(view->history_index(), bitmapBefore);
    window_->closeDocument(window_->activeDocumentIndex(), false);
    view = newDoc(QStringLiteral("Indexed selection"));
    QVERIFY(view);
    QVERIFY(pictura::convert_to_indexed(*view, 0, 256, 0, 0));
    QVERIFY(!pictura::color_range_available(*view));
}

void ModeAvailabilityTest::selectionSaveLoadHdr()
{
    auto* view = newDoc(QStringLiteral("HDR selection channel"));
    QVERIFY(view);
    QVERIFY(pictura::convert_image_depth(*view, 32));
    QVERIFY(view->select_rect(2, 2, 6, 6, QStringLiteral("new"), 0.0));
    QVERIFY(pictura::save_selection_to(*view, QStringLiteral("new"), QStringLiteral("Saved"), QStringLiteral("replace")));
    view->deselect();
    QVERIFY(pictura::load_selection_target(*view, QStringLiteral("alpha:0"), false, QStringLiteral("new")));
    QCOMPARE(view->selection_coverage(3, 3), 255);
    QCOMPARE(view->selection_coverage(0, 0), 0);
}

void ModeAvailabilityTest::magneticLassoDepth()
{
    auto* view = newDoc(QStringLiteral("HDR lasso"));
    QVERIFY(view);
    QVERIFY(pictura::convert_image_depth(*view, 32));
    QVERIFY(!pictura::toolAllowedForDocument(pictura::ToolId::MagneticLasso, view));
    QVERIFY(pictura::toolAllowedForDocument(pictura::ToolId::Lasso, view));
    QVERIFY(pictura::toolAllowedForDocument(pictura::ToolId::PolygonalLasso, view));
}

void ModeAvailabilityTest::healingDepth()
{
    auto* view = newDoc(QStringLiteral("HDR healing"));
    QVERIFY(view);
    QVERIFY(pictura::convert_image_depth(*view, 32));
    QVERIFY(!pictura::toolAllowedForDocument(pictura::ToolId::HealingBrush, view));
    QVERIFY(!pictura::toolAllowedForDocument(pictura::ToolId::SpotHealingBrush, view));
    const auto before = view->history_index();
    QVERIFY(!pictura::healing_begin(*view, 8, 100));
    QCOMPARE(view->history_index(), before);
}

void ModeAvailabilityTest::healingSixteen()
{
    auto* view = newDoc(QStringLiteral("16-bit healing"));
    QVERIFY(view);
    QVERIFY(pictura::convert_image_depth(*view, 16));
    QVERIFY(pictura::toolAllowedForDocument(pictura::ToolId::HealingBrush, view));
    QVERIFY(pictura::toolAllowedForDocument(pictura::ToolId::SpotHealingBrush, view));
    const auto before = view->history_index();
    QVERIFY(!pictura::healing_begin(*view, 8, 100));
    QCOMPARE(view->history_index(), before);
    QVERIFY(view->select_rect(2, 2, 6, 6, QStringLiteral("new"), 0.0));
    const auto selected = view->history_index();
    QVERIFY(!pictura::content_aware_move(*view, 1, 1, false, 2));
    QCOMPARE(view->history_index(), selected);
}

void ModeAvailabilityTest::differenceCloudsHdr()
{
    auto* view = newDoc(QStringLiteral("HDR clouds"));
    QVERIFY(view);
    QVERIFY(pictura::convert_image_depth(*view, 32));
    const int before = view->history_count();
    QVERIFY(!pictura::filter_document_takes(*view, QStringLiteral("difference-clouds")));
    QVERIFY(!pictura::apply_filter_params(*view, QStringLiteral("difference-clouds"), {}));
    QCOMPARE(view->history_count(), before);
}

void ModeAvailabilityTest::nativeFilter()
{
    for (int depth : {16, 32}) {
        auto* view = newDoc(QStringLiteral("Native filter"));
        QVERIFY(view);
        QVERIFY(pictura::convert_image_depth(*view, depth));
        const auto pixel = view->composite_argb(0, 0);
        const int before = view->history_count();
        QVERIFY(!pictura::filter_document_takes(*view, QStringLiteral("gaussian-blur")));
        QVERIFY(!pictura::apply_filter_params(*view, QStringLiteral("gaussian-blur"), {2.0}));
        QCOMPARE(view->composite_argb(0, 0), pixel);
        QCOMPARE(view->history_count(), before);
        window_->closeDocument(window_->activeDocumentIndex(), false);

        view = newDoc(QStringLiteral("Native mask filter"));
        QVERIFY(view);
        view->add_layer(-1);
        QVERIFY(view->select_rect(2, 2, 6, 6, QStringLiteral("new"), 0.0));
        QVERIFY(pictura::layer_mask_add(*view, QStringLiteral("reveal-selection")));
        const auto maskPath = pictura::mask_edit_target_get(*view);
        QVERIFY(!maskPath.isEmpty());
        view->deselect();
        QVERIFY(pictura::convert_image_depth(*view, depth));
        QVERIFY(pictura::mask_edit_target_set(*view, maskPath));
        int width = 0, height = 0;
        const auto beforeMask = pictura::channels_active_mask_thumbnail(*view, 20, width, height);
        const QByteArray beforeBytes(reinterpret_cast<const char*>(beforeMask.data()), qsizetype(beforeMask.size()));
        QVERIFY(!beforeBytes.isEmpty());
        const auto pixelBefore = view->composite_argb(0, 0);
        QVERIFY(pictura::filter_document_takes(*view, QStringLiteral("gaussian-blur")));
        QVERIFY(pictura::apply_filter_params(*view, QStringLiteral("gaussian-blur"), {2.0}));
        const auto afterMask = pictura::channels_active_mask_thumbnail(*view, 20, width, height);
        const QByteArray afterBytes(reinterpret_cast<const char*>(afterMask.data()), qsizetype(afterMask.size()));
        QVERIFY(afterBytes != beforeBytes);
        QCOMPARE(view->composite_argb(0, 0), pixelBefore);
        window_->closeDocument(window_->activeDocumentIndex(), false);
    }
}

void ModeAvailabilityTest::toolRestrictions()
{
    auto* view = newDoc(QStringLiteral("HDR tools"));
    QVERIFY(view);
    QVERIFY(pictura::convert_image_depth(*view, 32));
    for (auto id : {pictura::ToolId::PaintBucket, pictura::ToolId::ArtHistoryBrush,
                    pictura::ToolId::RedEye, pictura::ToolId::MagicEraser,
                    pictura::ToolId::BackgroundEraser, pictura::ToolId::Dodge,
                    pictura::ToolId::Burn, pictura::ToolId::Sponge, pictura::ToolId::Patch}) {
        QVERIFY(!pictura::toolAllowedForDocument(id, view));
        window_->setActiveTool(pictura::ToolId::Move);
        window_->setActiveTool(id);
        QCOMPARE(window_->activeTool(), pictura::ToolId::Move);
    }
    const auto hdrHistory = view->history_index();
    const pictura::PaintTip tip {};
    QVERIFY(!pictura::begin_art_history_brush(*view, tip, 100, 0, 10, 0));
    QVERIFY(!pictura::begin_background_eraser(*view, 0xff000000u, 0xffffffffu, tip, 0, 0, 10, false, 0, 0));
    QVERIFY(!pictura::begin_tone(*view, tip, 0, 50, 0, false, 0, false, false));
    QVERIFY(!pictura::magic_erase_at(*view, 0, 0, 10, false, true, false, 100, 0xffffffffu));
    QVERIFY(!pictura::begin_brush(*view, 0xff000000u, 0xffffffffu, tip, 100, 100,
                                  QStringLiteral("behind"), false, false, false, false));
    QVERIFY(!pictura::begin_brush(*view, 0xff000000u, 0xffffffffu, tip, 100, 100,
                                  QStringLiteral("clear"), true, false, false, false));
    QVERIFY(!pictura::draw_gradient(*view, 0, QString(), 0xff000000u, 0xffffffffu, 0,
                                    QStringLiteral("behind"), 100, false, false, true, 0, 0, 10, 10));
    QVERIFY(!pictura::bucket_fill_at(*view, 0, 0, 0xff000000u, -1, QStringLiteral("normal"),
                                    100, 0, false, true, false));
    QVERIFY(!view->begin_paint(0xff000000u, 0xffffffffu, 10, 100, 100, 0, 100, 100, 25,
                               QStringLiteral("behind"), false, false));
    QCOMPARE(view->history_index(), hdrHistory);
    window_->refresh();
    for (const auto& name : {QStringLiteral("optionsBrushMode"), QStringLiteral("optionsGradientMode")}) {
        const auto combos = window_->findChildren<QComboBox*>(name);
        QVERIFY(!combos.isEmpty());
        for (auto* combo : combos) {
            const int behind = combo->findData(QStringLiteral("behind"));
            QVERIFY(behind >= 0);
            QVERIFY(!(combo->model()->flags(combo->model()->index(behind, 0)) & Qt::ItemIsEnabled));
            const int normal = combo->findData(QStringLiteral("normal"));
            QVERIFY(combo->model()->flags(combo->model()->index(normal, 0)) & Qt::ItemIsEnabled);
            const int dissolve = combo->findData(QStringLiteral("dissolve"));
            QVERIFY(dissolve >= 0);
            QVERIFY(combo->model()->flags(combo->model()->index(dissolve, 0)) & Qt::ItemIsEnabled);
            const int clear = combo->findData(QStringLiteral("clear"));
            if (clear >= 0) {
                QVERIFY(!(combo->model()->flags(combo->model()->index(clear, 0)) & Qt::ItemIsEnabled));
            }
        }
    }
    view->add_layer(-1);
    QVERIFY(pictura::layer_mask_add(*view, QStringLiteral("reveal-all")));
    const auto maskPath = pictura::mask_edit_target_get(*view);
    QVERIFY(!maskPath.isEmpty());
    QVERIFY(pictura::mask_edit_target_set(*view, maskPath));
    const auto maskHistory = view->history_index();
    QVERIFY(!view->begin_paint(0xff000000u, 0xffffffffu, 10, 100, 100, 0, 100, 100, 25,
                               QStringLiteral("clear"), false, false));
    QCOMPARE(view->history_index(), maskHistory);
    window_->closeDocument(window_->activeDocumentIndex(), false);
    view = newDoc(QStringLiteral("16-bit tools"));
    QVERIFY(view);
    QVERIFY(pictura::convert_image_depth(*view, 16));
    QVERIFY(!pictura::toolAllowedForDocument(pictura::ToolId::ArtHistoryBrush, view));
    const pictura::PaintTip sixteenTip {};
    QVERIFY(!pictura::begin_art_history_brush(*view, sixteenTip, 100, 0, 10, 0));
    window_->closeDocument(window_->activeDocumentIndex(), false);
    view = newDoc(QStringLiteral("Bitmap tools"));
    QVERIFY(view);
    QVERIFY(pictura::convert_image_mode(*view, QStringLiteral("grayscale")));
    QVERIFY(pictura::convert_to_bitmap(*view, 0));
    QVERIFY(!pictura::toolAllowedForDocument(pictura::ToolId::Gradient, view));
    QVERIFY(!pictura::toolAllowedForDocument(pictura::ToolId::PaintBucket, view));
    const auto bitmapHistory = view->history_index();
    QVERIFY(!pictura::draw_gradient(*view, 0, QString(), 0xff000000u, 0xffffffffu, 0,
                                    QStringLiteral("normal"), 100, false, false, true, 0, 0, 10, 10));
    QVERIFY(!pictura::bucket_fill_at(*view, 0, 0, 0xff000000u, -1, QStringLiteral("normal"),
                                    100, 0, false, true, false));
    QCOMPARE(view->history_index(), bitmapHistory);
    window_->closeDocument(window_->activeDocumentIndex(), false);
    view = newDoc(QStringLiteral("Indexed tools"));
    QVERIFY(view);
    QVERIFY(pictura::convert_to_indexed(*view, 0, 256, 0, 0));
    QVERIFY(!pictura::toolAllowedForDocument(pictura::ToolId::Gradient, view));
    const auto indexedHistory = view->history_index();
    QVERIFY(!pictura::draw_gradient(*view, 0, QString(), 0xff000000u, 0xffffffffu, 0,
                                    QStringLiteral("normal"), 100, false, false, true, 0, 0, 10, 10));
    QCOMPARE(view->history_index(), indexedHistory);
}

void ModeAvailabilityTest::hdrTools()
{
    for (int depth : {16, 32}) {
        auto* view = newDoc(QStringLiteral("Deep retouch"));
        QVERIFY(view);
        QVERIFY(pictura::convert_image_depth(*view, depth));
        for (auto id : {pictura::ToolId::Blur, pictura::ToolId::Sharpen, pictura::ToolId::Smudge}) {
            QVERIFY(pictura::toolAllowedForDocument(id, view));
        }
        const auto pixel = view->composite_argb(0, 0);
        const auto before = view->history_index();
        const pictura::PaintTip tip {};
        QVERIFY(pictura::begin_focus(*view, tip, false, 50, 0, true, false));
        view->cancel_paint();
        QVERIFY(pictura::begin_focus(*view, tip, true, 50, 0, false, false));
        view->cancel_paint();
        QVERIFY(pictura::begin_smudge(*view, 0xff000000u, tip, 50, 0, true, false));
        view->cancel_paint();
        QCOMPARE(view->composite_argb(0, 0), pixel);
        QCOMPARE(view->history_index(), before);
    }
}

void ModeAvailabilityTest::hdrFillLayers()
{
    auto* view = newDoc(QStringLiteral("HDR fills"));
    QVERIFY(view);
    QVERIFY(pictura::convert_image_depth(*view, 32));
    const QByteArray saved = qgetenv("PICTURA_EDITION");
    const bool present = qEnvironmentVariableIsSet("PICTURA_EDITION");
    bool eligible = true;
    for (const char* edition : {"standard", "extended"}) {
        qputenv("PICTURA_EDITION", edition);
        for (const char* kind : {"solid-color", "gradient", "pattern"}) {
            eligible = eligible && pictura::adjustment_document_takes(*view, QString::fromLatin1(kind), true);
        }
        eligible = eligible && !view->add_solid_fill(0xff8899aau).isEmpty();
    }
    if (present) qputenv("PICTURA_EDITION", saved); else qunsetenv("PICTURA_EDITION");
    QVERIFY(eligible);
}

void ModeAvailabilityTest::switchDocuments()
{
    auto* first = newDoc(QStringLiteral("Eight"));
    QVERIFY(first);
    auto* second = newDoc(QStringLiteral("HDR"));
    QVERIFY(second);
    QVERIFY(pictura::convert_image_depth(*second, 32));
    window_->refresh();
    QVERIFY(!pictura::toolAllowedForDocument(pictura::ToolId::MagneticLasso, window_->activeView()));
    window_->setActiveTool(pictura::ToolId::MagneticLasso);
    QCOMPARE(window_->activeTool(), pictura::ToolId::Move);
    window_->setActiveDocumentIndex(0);
    window_->refresh();
    QCOMPARE(window_->activeView(), first);
    QVERIFY(pictura::toolAllowedForDocument(pictura::ToolId::MagneticLasso, window_->activeView()));
    window_->setActiveTool(pictura::ToolId::MagneticLasso);
    QCOMPARE(window_->activeTool(), pictura::ToolId::MagneticLasso);
}

void ModeAvailabilityTest::adjustmentMatrix()
{
    auto* view = newDoc(QStringLiteral("HDR adjustments"));
    QVERIFY(view);
    QVERIFY(pictura::convert_image_depth(*view, 32));
    const int before = view->history_index();
    window_->refresh();
    for (const QString& name : {QStringLiteral("Curves"), QStringLiteral("Shadows/Highlights"), QStringLiteral("Vibrance")}) {
        const QString id = pictura::commandIdForPath({QStringLiteral("Image"), QStringLiteral("Adjustments"), name});
        auto* action = window_->registry()->action(id);
        QVERIFY(action);
        QVERIFY(!action->isEnabled());
    }
    for (const char* kind : {"curves", "shadows-highlights", "vibrance"}) {
        const auto block = pictura::image_adjustment_default(QString::fromLatin1(kind), 0, 0xffffffu, false);
        QVERIFY(block.size() > 0);
        const ::rust::Slice<const std::uint8_t> slice(block.data(), block.size());
        QVERIFY(!pictura::image_adjust_apply(*view, slice, QString::fromLatin1(kind)));
        QCOMPARE(view->history_index(), before);
    }
    const QByteArray saved = qgetenv("PICTURA_EDITION");
    const bool present = qEnvironmentVariableIsSet("PICTURA_EDITION");
    qputenv("PICTURA_EDITION", "standard");
    const bool standard = view->add_adjustment(QStringLiteral("vibrance"));
    qputenv("PICTURA_EDITION", "extended");
    const bool extended = view->add_adjustment(QStringLiteral("vibrance"));
    if (present) qputenv("PICTURA_EDITION", saved); else qunsetenv("PICTURA_EDITION");
    QVERIFY(!standard);
    QVERIFY(extended);
}

void ModeAvailabilityTest::matchColorMode()
{
    for (const QString& mode : {QStringLiteral("grayscale"), QStringLiteral("cmyk"), QStringLiteral("lab")}) {
        auto* view = newDoc(QStringLiteral("Match mode"));
        QVERIFY(view);
        QVERIFY(pictura::convert_image_mode(*view, mode));
        window_->refresh();
        const QString id = pictura::commandIdForPath({QStringLiteral("Image"), QStringLiteral("Adjustments"), QStringLiteral("Match Color")});
        auto* action = window_->registry()->action(id);
        QVERIFY(action);
        QVERIFY(!action->isEnabled());
        const int before = view->history_count();
        const QList<double> stats {50, 0, 0, 1, 1, 1};
        QVERIFY(!pictura::image_match_color_apply(*view, stats, stats, false, false, 100, 100, 0));
        QCOMPARE(view->history_count(), before);
        window_->closeDocument(window_->activeDocumentIndex(), false);
    }
}

void ModeAvailabilityTest::adjustmentMask()
{
    auto* view = newDoc(QStringLiteral("HDR mask"));
    QVERIFY(view);
    view->add_layer(-1);
    QVERIFY(pictura::layer_mask_add(*view, QStringLiteral("reveal-all")));
    const auto maskPath = pictura::mask_edit_target_get(*view);
    QVERIFY(!maskPath.isEmpty());
    QVERIFY(pictura::convert_image_depth(*view, 32));
    QVERIFY(pictura::mask_edit_target_set(*view, maskPath));
    QVERIFY(pictura::image_adjust_direct(*view, QStringLiteral("invert")));
    const auto block = pictura::image_adjustment_default(QStringLiteral("threshold"), 0, 0xffffffu, false);
    QVERIFY(block.size() > 0);
    const ::rust::Slice<const std::uint8_t> slice(block.data(), block.size());
    QVERIFY(pictura::image_adjust_apply(*view, slice, QStringLiteral("threshold")));
}

void ModeAvailabilityTest::operationOrigin()
{
    auto* origin = newDoc(QStringLiteral("Origin"));
    QVERIFY(origin);
    const int before = origin->history_count();
    QVERIFY(pictura::filter_commit_start(*origin, QStringLiteral("gaussian-blur"), {2.0}, QStringLiteral("Blur")));
    auto* other = newDoc(QStringLiteral("Other"));
    QVERIFY(other);
    const int otherBefore = other->history_count();
    QVERIFY(pictura::filter_commit_finish(*origin));
    QCOMPARE(origin->history_count(), before + 1);
    QCOMPARE(other->history_count(), otherBefore);
}

void ModeAvailabilityTest::operationStale()
{
    auto* view = newDoc(QStringLiteral("Stale"));
    QVERIFY(view);
    QVERIFY(pictura::filter_commit_start(*view, QStringLiteral("gaussian-blur"), {2.0}, QStringLiteral("Blur")));
    QVERIFY(view->select_rect(2, 2, 5, 5, QStringLiteral("new"), 0.0));
    const int afterSelection = view->history_count();
    QVERIFY(!pictura::filter_commit_finish(*view));
    QCOMPARE(view->history_count(), afterSelection);

    auto* other = newDoc(QStringLiteral("Other eligible"));
    QVERIFY(other);
    const int otherBefore = other->history_count();
    window_->setActiveDocumentIndex(0);
    window_->refresh();
    const int originBefore = view->history_count();
    bool accepted = false;
    QTimer::singleShot(0, [&] {
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            if (auto* dialog = qobject_cast<pictura::FilterPreviewDialog*>(widget)) {
                window_->setActiveDocumentIndex(1);
                dialog->accept();
                accepted = true;
                return;
            }
        }
    });
    const QString id = pictura::commandIdForPath({QStringLiteral("Filter"), QStringLiteral("Blur"), QStringLiteral("Gaussian Blur")});
    QVERIFY(window_->registry()->dispatch(id));
    QVERIFY(accepted);
    QCOMPARE(view->history_count(), originBefore);
    QCOMPARE(other->history_count(), otherBefore);
}

void ModeAvailabilityTest::operationReplacement()
{
    auto* view = newDoc(QStringLiteral("Original"));
    QVERIFY(view);
    bool replaced = false;
    int replacementHistory = -1;
    QTimer::singleShot(0, [&] {
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            if (auto* dialog = qobject_cast<pictura::FilterPreviewDialog*>(widget)) {
                replaced = view->new_document(20, 16, QStringLiteral("rgb"), 8, QStringLiteral("white"));
                replacementHistory = view->history_count();
                dialog->accept();
                return;
            }
        }
    });
    const QString id = pictura::commandIdForPath({QStringLiteral("Filter"), QStringLiteral("Blur"), QStringLiteral("Gaussian Blur")});
    QVERIFY(window_->registry()->dispatch(id));
    QVERIFY(replaced);
    QCOMPARE(view->history_count(), replacementHistory);
}

PICTURA_QT_TEST_MAIN(ModeAvailabilityTest)
#include "tst_mode_availability.moc"
