// The Layers panel's mask commands (#668): the row menu enables only the mask
// rows that apply, the mask button walks Add layer mask → Add vector mask →
// Add a mask, and the mask thumbnail's menu (whose selection commands
// tst_mask_edit covers) toggles, deletes and applies the mask, refines it, and
// sets the rubylith overlay's display options. The overlay is display only. The
// vector-mask thumbnail has its own menu, and the trash deletes a doubly-masked
// layer's vector mask after a "Delete Vector Mask?" prompt (#480).

#include <QtTest/QtTest>

#include "api/layers_api.h"

#include "commands.h"
#include "frame.h"
#include "image_view.h"
#include "mask_display_options_dialog.h"
#include "panels/layers_panel_test_access.h"
#include "panels/layer_row_delegate.h"
#include "panels/layers_panel_model.h"
#include "panels/properties_panel.h"
#include "refine_edge_dialog.h"
#include "session.h"
#include "preferences.h"

#include "api/layers_bridge.h"

#include "qt_test_support.h"

#include <QtWidgets/QCheckBox>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QTreeView>

class LayersMaskCommandsTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void rowMenuFollowsTheMaskState();
    void addMaskSubmenu();
    void addVectorMaskSubmenu();
    void layerMenuApplyAvailability();
    void maskButtonFollowsTheMasks();
    void maskButtonRespectsSelection();
    void maskButtonAltHidesAll();
    void maskMenuRows();
    void maskMenuActions();
    void applyNeedsAPixelLayer();
    void refineMask();
    void refineMaskBrushes();
    void refineMaskOnAFillLayer();
    void rubylithOverlay();
    void rubylithEndsWithItsLayer();
    void maskOptions();
    void vectorMaskMenu();
    void trashDeletesTheVectorMask();
    void trashActsOnTheSelectedRow();
    void groupMaskThumbnailActivates();
    void groupMaskPaintRoundTrip();
    void currentPathUsesTheSelectedSavedPath();
    void currentPathNeedsASelectedPath();
    void vectorThumbnailSelectsTheMaskPath();

private:
    // A white `side`² document with a rasterized fill layer selected; returns
    // the layer's path, empty on failure.
    QString fillLayer(int side);
    // Draw a closed square from (l, t) to (r, b) on the active path.
    static void square(pictura::PictureView& view, double l, double t, double r, double b);

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
    pictura::LayersPanel* panel_ = nullptr;
};

void LayersMaskCommandsTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    // Shown and wide, so a row lays out the layer, mask and vector thumbnails
    // inside the tree's viewport.
    window_->resize(1800, 1000);
    window_->show();
    QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
    panel_ = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(panel_ != nullptr);
}

void LayersMaskCommandsTest::cleanup()
{
    layersTest(*panel_).setDialogDriverForTest({});
    while (window_->activeDocumentIndex() >= 0) {
        window_->closeDocument(window_->activeDocumentIndex(), false);
    }
}

QString LayersMaskCommandsTest::fillLayer(int side)
{
    pictura::PicturaMainWindow& frame = *window_;
    if (!frame.newDocument(QStringLiteral("Masks"), side, side, QStringLiteral("rgb"), 8,
                           QStringLiteral("white"))) {
        return {};
    }
    pictura::PictureView* view = frame.activeView();
    const QString path = view ? view->add_solid_fill(0xff2244aau) : QString();
    if (path.isEmpty()) {
        return {};
    }
    // The fill's automatic default mask would make the mask-command tests
    // refuse Add Layer Mask; remove it so the fixture starts unmasked.
    pictura::layer_mask_delete_path(*view, path);
    if (!view->rasterize_fill_content(path)) {
        return {};
    }
    frame.selectLayerPath(path);
    QCoreApplication::processEvents();
    return path;
}

// lmc_row_menu_enabled_mask, lmc_row_menu_states
void LayersMaskCommandsTest::rowMenuFollowsTheMaskState()
{
    const QString path = fillLayer(16);
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    const auto expect = [&](bool add, bool del, bool enable, bool disable) {
        QCOMPARE(layersTest(*panel_).rowMenuEnabledForPathForTest(path, QStringLiteral("Add Layer Mask")), add);
        QCOMPARE(layersTest(*panel_).rowMenuEnabledForPathForTest(path, QStringLiteral("Delete Layer Mask")),
                 del);
        QCOMPARE(layersTest(*panel_).rowMenuEnabledForPathForTest(path, QStringLiteral("Enable Layer Mask")),
                 enable);
        QCOMPARE(layersTest(*panel_).rowMenuEnabledForPathForTest(path, QStringLiteral("Disable Layer Mask")),
                 disable);
    };
    expect(true, false, false, false);
    if (!pictura::layer_mask_present_path(*view, path)) {
        QVERIFY(pictura::layer_mask_add_path(*view, path, QStringLiteral("reveal-all")));
    }
    expect(false, true, false, true);
    QVERIFY(pictura::layer_mask_set_enabled_path(*view, path, false));
    expect(false, true, true, false);
    QVERIFY(pictura::layer_mask_delete_path(*view, path));
    expect(true, false, false, false);
}

// lmc_mask_button
void LayersMaskCommandsTest::maskButtonFollowsTheMasks()
{
    const QString path = fillLayer(16);
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    QCOMPARE(layersTest(*panel_).maskButtonToolTipForTest(), QStringLiteral("Add layer mask"));
    QVERIFY(layersTest(*panel_).maskButtonEnabledForTest());

    layersTest(*panel_).clickMaskButtonForTest();
    QCoreApplication::processEvents();
    QVERIFY2(pictura::layer_mask_present(*view), "the first click adds a layer mask");
    QVERIFY(!pictura::vector_mask_present(*view));
    QCOMPARE(layersTest(*panel_).maskButtonToolTipForTest(), QStringLiteral("Add vector mask"));

    layersTest(*panel_).clickMaskButtonForTest();
    QCoreApplication::processEvents();
    QVERIFY2(pictura::vector_mask_present(*view), "the second click adds a vector mask");
    QCOMPARE(layersTest(*panel_).maskButtonToolTipForTest(), QStringLiteral("Add a mask"));
    QVERIFY2(!layersTest(*panel_).maskButtonEnabledForTest(), "nothing left to add");

    QVERIFY(pictura::vector_mask_delete(*view));
    QVERIFY(pictura::layer_mask_delete(*view));
    QCoreApplication::processEvents();
    panel_->refresh();
    QCOMPARE(layersTest(*panel_).maskButtonToolTipForTest(), QStringLiteral("Add layer mask"));
    QVERIFY(layersTest(*panel_).maskButtonEnabledForTest());
}

// lmk_strip_sel: with a selection, the mask button adds a reveal-selection mask.
void LayersMaskCommandsTest::maskButtonRespectsSelection()
{
    const QString path = fillLayer(16);
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view->select_rect(4, 4, 6, 6, QStringLiteral("new"), 0.0));
    layersTest(*panel_).clickMaskButtonForTest();
    QCoreApplication::processEvents();
    QVERIFY2(pictura::layer_mask_present(*view), "the button added a mask");
    view->deselect();
    QVERIFY(layersTest(*panel_).performMaskActionForTest(QStringLiteral("maskAdd"), path));
    QVERIFY2(view->selection_coverage(5, 5) > 0, "the mask holds the selection");
    QCOMPARE(view->selection_coverage(12, 12), 0);
}

// lmk_strip_alt: Alt-clicking the mask button adds a hide-all mask.
void LayersMaskCommandsTest::maskButtonAltHidesAll()
{
    const QString path = fillLayer(16);
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    layersTest(*panel_).altClickMaskButtonForTest();
    QCoreApplication::processEvents();
    QVERIFY2(pictura::layer_mask_present(*view), "the button added a mask");
    view->deselect();
    QVERIFY(layersTest(*panel_).performMaskActionForTest(QStringLiteral("maskAdd"), path));
    QCOMPARE(view->selection_coverage(8, 8), 0);
}

// lmc_mask_menu_rows
void LayersMaskCommandsTest::maskMenuRows()
{
    const QString path = fillLayer(16);
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    if (!pictura::layer_mask_present_path(*view, path)) {
        QVERIFY(pictura::layer_mask_add_path(*view, path, QStringLiteral("reveal-all")));
    }
    QCoreApplication::processEvents();
    panel_->refresh();

    const QStringList expected = {
        QStringLiteral("Disable Layer Mask"),
        QStringLiteral("Delete Layer Mask"),
        QStringLiteral("Apply Layer Mask"),
        QStringLiteral("Add Mask To Selection"),
        QStringLiteral("Subtract Mask From Selection"),
        QStringLiteral("Intersect Mask With Selection"),
        QStringLiteral("Refine Mask…"),
        QStringLiteral("Mask Options…")};
    QCOMPARE(layersTest(*panel_).maskMenuTextsForPathForTest(path), expected);
    for (const QString& text : expected) {
        QVERIFY2(layersTest(*panel_).maskMenuEnabledForPathForTest(path, text), qPrintable(text));
    }

    QVERIFY(pictura::layer_mask_set_enabled_path(*view, path, false));
    QCoreApplication::processEvents();
    panel_->refresh();
    QCOMPARE(layersTest(*panel_).maskMenuTextsForPathForTest(path).first(),
             QStringLiteral("Enable Layer Mask"));
}

// lmc_mask_menu_actions
void LayersMaskCommandsTest::maskMenuActions()
{
    const QString path = fillLayer(16);
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    QVERIFY(pictura::layer_mask_add_path(*view, path, QStringLiteral("hide-all")));
    const quint32 hidden = view->sample_argb(8, 8);
    const int base = view->history_count();

    QVERIFY(layersTest(*panel_).performMaskActionForTest(QStringLiteral("enableLayerMask"), path));
    QVERIFY(pictura::layer_mask_disabled_path(*view, path));
    QVERIFY(layersTest(*panel_).performMaskActionForTest(QStringLiteral("enableLayerMask"), path));
    QVERIFY(!pictura::layer_mask_disabled_path(*view, path));
    QCOMPARE(view->history_count(), base + 2);

    // Apply bakes the hide-all mask into the layer's alpha.
    QVERIFY(layersTest(*panel_).performMaskActionForTest(QStringLiteral("applyLayerMask"), path));
    QVERIFY(!pictura::layer_mask_present_path(*view, path));
    QCOMPARE(view->history_label(base + 2), QStringLiteral("Apply Layer Mask"));
    QCOMPARE(view->sample_argb(8, 8), hidden);

    QVERIFY(view->undo());
    QVERIFY(pictura::layer_mask_present_path(*view, path));
    QVERIFY(layersTest(*panel_).performMaskActionForTest(QStringLiteral("deleteLayerMask"), path));
    QVERIFY(!pictura::layer_mask_present_path(*view, path));
    QVERIFY2(view->sample_argb(8, 8) != hidden, "delete discards the mask: the layer shows");
}

// lmc_refine_mask
void LayersMaskCommandsTest::refineMask()
{
    const QString path = fillLayer(64);
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view->select_rect(0, 0, 32, 64, QStringLiteral("new"), 0.0));
    QVERIFY(pictura::layer_mask_add_path(*view, path, QStringLiteral("reveal-selection")));
    view->deselect();
    const quint32 shown = view->sample_argb(8, 32);
    const quint32 hidden = view->sample_argb(56, 32);
    const int base = view->history_count();

    QString title;
    int output = -1;
    layersTest(*panel_).setDialogDriverForTest([&](QDialog& dialog) {
        title = dialog.windowTitle();
        auto* refine = qobject_cast<pictura::RefineEdgeDialog*>(&dialog);
        output = refine ? refine->outputTo() : -1;
        auto* feather = dialog.findChild<QSpinBox*>(QStringLiteral("refineFeather"));
        if (feather) {
            feather->setValue(4);
        }
        return feather != nullptr;
    });
    QVERIFY(layersTest(*panel_).performMaskActionForTest(QStringLiteral("refineMask"), path));
    QCOMPARE(title, QStringLiteral("Refine Mask"));
    QCOMPARE(output, 1);
    QCOMPARE(view->history_count(), base + 1);
    QCOMPARE(view->history_label(base), QStringLiteral("Refine Mask"));
    const quint32 edge = view->sample_argb(32, 32);
    QVERIFY2(edge != shown && edge != hidden, "the feathered edge is partial coverage");
    QCOMPARE(view->sample_argb(4, 32), shown);
    QVERIFY2(pictura::layer_mask_linked(*view), "the mask stays linked");
}

// lmc_refine_mask_brush: the Refine Mask entry point commits brush dabs.
void LayersMaskCommandsTest::refineMaskBrushes()
{
    const QString path = fillLayer(64);
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view->select_rect(0, 0, 32, 64, QStringLiteral("new"), 0.0));
    QVERIFY(pictura::layer_mask_add_path(*view, path, QStringLiteral("reveal-selection")));
    view->deselect();
    const quint32 edgeBefore = view->sample_argb(32, 32);
    const quint32 farBefore = view->sample_argb(4, 32);
    const int base = view->history_count();

    int recorded = 0;
    layersTest(*panel_).setDialogDriverForTest([&](QDialog& dialog) {
        auto* refine = qobject_cast<pictura::RefineEdgeDialog*>(&dialog);
        auto* canvas = window_->imageView();
        if (!refine || !canvas) {
            return false;
        }
        const QPoint p = canvas->imageToWidget(QPointF(32.0, 32.0)).toPoint();
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, p);
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, p);
        recorded = refine->dabsForTest().size();
        return true;
    });
    QVERIFY(layersTest(*panel_).performMaskActionForTest(QStringLiteral("refineMask"), path));
    QCOMPARE(recorded, 1);
    QCOMPARE(view->history_count(), base + 1);
    QCOMPARE(view->history_label(base), QStringLiteral("Refine Mask"));
    QVERIFY2(view->sample_argb(32, 32) != edgeBefore, "the dab refines the mask edge");
    QCOMPARE(view->sample_argb(4, 32), farBefore);
    QVERIFY2(pictura::layer_mask_linked(*view), "the mask stays linked");
}

// lmc_refine_mask_any_layer: Refine Mask replaces the mask of a layer that
// does not render from its own pixels.
void LayersMaskCommandsTest::refineMaskOnAFillLayer()
{
    pictura::PicturaMainWindow& frame = *window_;
    QVERIFY(frame.newDocument(QStringLiteral("FillMask"), 64, 64, QStringLiteral("rgb"), 8,
                              QStringLiteral("white")));
    pictura::PictureView* view = frame.activeView();
    const QString path = view->add_solid_fill(0xff2244aau);
    QVERIFY(!path.isEmpty());
    QVERIFY(pictura::layer_mask_delete_path(*view, path));
    frame.selectLayerPath(path);
    QVERIFY(view->select_rect(0, 0, 32, 64, QStringLiteral("new"), 0.0));
    QVERIFY(pictura::layer_mask_add_path(*view, path, QStringLiteral("reveal-selection")));
    view->deselect();
    const int base = view->history_count();
    layersTest(*panel_).setDialogDriverForTest([](QDialog& dialog) {
        auto* feather = dialog.findChild<QSpinBox*>(QStringLiteral("refineFeather"));
        if (feather) {
            feather->setValue(4);
        }
        return feather != nullptr;
    });
    QVERIFY(layersTest(*panel_).performMaskActionForTest(QStringLiteral("refineMask"), path));
    QCOMPARE(view->history_count(), base + 1);
    QCOMPARE(view->history_label(base), QStringLiteral("Refine Mask"));
    QVERIFY(pictura::layer_mask_present_path(*view, path));
}

// lmc_apply_pixel_only: Apply would drop the mask of a layer that renders
// from its content or children, revealing what it hid.
void LayersMaskCommandsTest::applyNeedsAPixelLayer()
{
    pictura::PicturaMainWindow& frame = *window_;
    QVERIFY(frame.newDocument(QStringLiteral("ApplyKinds"), 16, 16, QStringLiteral("rgb"), 8,
                              QStringLiteral("white")));
    pictura::PictureView* view = frame.activeView();
    const QString fill = view->add_solid_fill(0xff2244aau);
    QVERIFY(!fill.isEmpty());
    QVERIFY(pictura::layer_mask_delete_path(*view, fill));
    frame.selectLayerPath(fill);
    QVERIFY(pictura::layer_mask_add_path(*view, fill, QStringLiteral("hide-all")));
    QCoreApplication::processEvents();
    panel_->refresh();
    QVERIFY(!layersTest(*panel_).maskMenuEnabledForPathForTest(fill, QStringLiteral("Apply Layer Mask")));
    QVERIFY(layersTest(*panel_).maskMenuEnabledForPathForTest(fill, QStringLiteral("Delete Layer Mask")));
    const int history = view->history_count();
    QVERIFY2(!layersTest(*panel_).performMaskActionForTest(QStringLiteral("applyLayerMask"), fill),
             "the bridge refuses too");
    QVERIFY(pictura::layer_mask_present_path(*view, fill));
    QCOMPARE(view->history_count(), history);
}

// lmc_rubylith_toggle
void LayersMaskCommandsTest::rubylithOverlay()
{
    const QString path = fillLayer(32);
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    QVERIFY(pictura::layer_mask_add_path(*view, path, QStringLiteral("hide-all")));
    QCoreApplication::processEvents();
    panel_->refresh();
    pictura::ImageView* canvas = window_->imageView();
    QVERIFY(canvas != nullptr);
    const quint32 before = view->sample_argb(16, 16);
    const int history = view->history_count();

    QVERIFY(layersTest(*panel_).altShiftClickMaskThumbnailForTest(path));
    QCoreApplication::processEvents();
    QCOMPARE(pictura::mask_overlay_path(*view), path);
    QVERIFY2(!canvas->maskOverlayForTest().isNull(), "the canvas draws the overlay");
    QCOMPARE(view->sample_argb(16, 16), before);
    QCOMPARE(view->history_count(), history);

    QVERIFY(layersTest(*panel_).altShiftClickMaskThumbnailForTest(path));
    QCoreApplication::processEvents();
    QVERIFY(pictura::mask_overlay_path(*view).isEmpty());
    QVERIFY(canvas->maskOverlayForTest().isNull());
    QCOMPARE(view->sample_argb(16, 16), before);
}

// lmc_rubylith_follows_the_layer: the overlay's path is positional, so it
// ends when its layer stops being the current one or the stack changes,
// instead of landing on another layer's mask.
void LayersMaskCommandsTest::rubylithEndsWithItsLayer()
{
    const QString path = fillLayer(32);
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    QVERIFY(pictura::layer_mask_add_path(*view, path, QStringLiteral("hide-all")));
    QCoreApplication::processEvents();
    panel_->refresh();

    QVERIFY(layersTest(*panel_).altShiftClickMaskThumbnailForTest(path));
    QCoreApplication::processEvents();
    QCOMPARE(pictura::mask_overlay_path(*view), path);
    QVERIFY(layersTest(*panel_).performRowActionForTest(QStringLiteral("moveDown"), path));
    QCoreApplication::processEvents();
    QVERIFY2(pictura::mask_overlay_path(*view).isEmpty(), "a move ends the overlay");
    QVERIFY(window_->imageView()->maskOverlayForTest().isNull());
    panel_->refresh();
    QCoreApplication::processEvents();

    // The masked layer now sits at the other index; the old path names the
    // Background, whose rows have no mask to show.
    const QString moved = pictura::layer_mask_present_path(*view, QStringLiteral("0"))
                              ? QStringLiteral("0")
                              : QStringLiteral("1");
    QVERIFY(moved != path);
    QVERIFY(layersTest(*panel_).altShiftClickMaskThumbnailForTest(moved));
    QCoreApplication::processEvents();
    QCOMPARE(pictura::mask_overlay_path(*view), moved);
    window_->selectLayerPath(moved == QStringLiteral("0") ? QStringLiteral("1")
                                                          : QStringLiteral("0"));
    QCoreApplication::processEvents();
    QVERIFY2(pictura::mask_overlay_path(*view).isEmpty(), "another current layer ends it");
}

// lmc_rubylith_options
void LayersMaskCommandsTest::maskOptions()
{
    const QString path = fillLayer(32);
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    QVERIFY(pictura::layer_mask_add_path(*view, path, QStringLiteral("hide-all")));
    QCOMPARE(pictura::mask_display_color(*view), 0xFFFF0000u);
    QCOMPARE(pictura::mask_display_opacity(*view), 50);

    QColor shownColor;
    int shownOpacity = -1;
    layersTest(*panel_).setDialogDriverForTest([&](QDialog& dialog) {
        auto* options = qobject_cast<pictura::MaskDisplayOptionsDialog*>(&dialog);
        if (!options) {
            return false;
        }
        shownColor = options->color();
        shownOpacity = options->opacity();
        options->setColor(QColor(0, 0, 255));
        options->setOpacity(80);
        return true;
    });
    QVERIFY(layersTest(*panel_).performMaskActionForTest(QStringLiteral("maskOptions"), path));
    QCOMPARE(shownColor, QColor(255, 0, 0));
    QCOMPARE(shownOpacity, 50);
    QCOMPARE(pictura::mask_display_color(*view), 0xFF0000FFu);
    QCOMPARE(pictura::mask_display_opacity(*view), 80);

    QVERIFY(pictura::mask_overlay_toggle(*view, path));
    window_->refresh();
    const QImage overlay = window_->imageView()->maskOverlayForTest();
    QVERIFY(!overlay.isNull());
    QCOMPARE(overlay.pixelColor(0, 0), QColor(0, 0, 255, 204));
}

// lmc_vector_menu
void LayersMaskCommandsTest::vectorMaskMenu()
{
    const QString path = fillLayer(16);
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    QVERIFY(pictura::layer_mask_add(*view, QStringLiteral("reveal-all")));
    QVERIFY(pictura::vector_mask_add(*view, QStringLiteral("reveal-all")));
    QCoreApplication::processEvents();
    panel_->refresh();

    QCOMPARE(layersTest(*panel_).maskMenuTextsForPathForTest(path).first(),
             QStringLiteral("Disable Layer Mask"));
    // The vector thumbnail sits right of the layer-mask thumbnail.
    QCOMPARE(layersTest(*panel_).vectorMenuTextsForTest(path),
             (QStringList{QStringLiteral("Disable Vector Mask"),
                          QStringLiteral("Delete Vector Mask"),
                          QStringLiteral("Rasterize Vector Mask")}));

    QVERIFY(layersTest(*panel_).performMaskActionForTest(QStringLiteral("vectorToggleEnabled"), path));
    QVERIFY(pictura::vector_mask_disabled(*view));
    panel_->refresh();
    QCOMPARE(layersTest(*panel_).vectorMenuTextsForTest(path).first(), QStringLiteral("Enable Vector Mask"));
    QVERIFY(layersTest(*panel_).performMaskActionForTest(QStringLiteral("vectorToggleEnabled"), path));
    QVERIFY(!pictura::vector_mask_disabled(*view));

    QVERIFY(layersTest(*panel_).performMaskActionForTest(QStringLiteral("vectorDelete"), path));
    QVERIFY(!pictura::vector_mask_present(*view));
    QVERIFY(view->undo());
    QVERIFY(pictura::vector_mask_present(*view));
    QVERIFY(layersTest(*panel_).performMaskActionForTest(QStringLiteral("vectorRasterize"), path));
    QVERIFY(!pictura::vector_mask_present(*view));
    QCOMPARE(view->history_label(view->history_count() - 1),
             QStringLiteral("Rasterize Vector Mask"));
}

// lmc_trash_vector_prompt
void LayersMaskCommandsTest::trashDeletesTheVectorMask()
{
    const QString path = fillLayer(16);
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    QVERIFY(pictura::layer_mask_add(*view, QStringLiteral("reveal-all")));
    QVERIFY(pictura::vector_mask_add(*view, QStringLiteral("reveal-all")));
    QCoreApplication::processEvents();
    panel_->refresh();
    const int layers = view->layer_count();

    QString prompt;
    bool accept = false;
    bool dontShow = false;
    int prompts = 0;
    layersTest(*panel_).setDialogDriverForTest([&](QDialog& dialog) {
        ++prompts;
        auto* box = qobject_cast<QMessageBox*>(&dialog);
        prompt = box ? box->text() : QString();
        if (box && box->checkBox()) {
            box->checkBox()->setChecked(dontShow);
        }
        return accept;
    });

    // Cancel keeps both masks and the layer.
    layersTest(*panel_).clickDeleteButtonForTest();
    QCOMPARE(prompt, QStringLiteral("Delete Vector Mask?"));
    QVERIFY(pictura::vector_mask_present(*view));
    QVERIFY(pictura::layer_mask_present(*view));

    // OK deletes only the vector mask.
    accept = true;
    dontShow = true;
    layersTest(*panel_).clickDeleteButtonForTest();
    QCoreApplication::processEvents();
    QVERIFY(!pictura::vector_mask_present(*view));
    QVERIFY(pictura::layer_mask_present(*view));
    QCOMPARE(view->layer_count(), layers);
    QVERIFY(!pictura::loadPreferences().confirmDeleteVectorMask);

    // "Don't show again": the next one goes without asking.
    QVERIFY(pictura::vector_mask_add(*view, QStringLiteral("reveal-all")));
    QCoreApplication::processEvents();
    panel_->refresh();
    layersTest(*panel_).clickDeleteButtonForTest();
    QCOMPARE(prompts, 2);
    QVERIFY(!pictura::vector_mask_present(*view));
    QCOMPARE(view->layer_count(), layers);

    auto session = pictura::loadPreferences();
    session.confirmDeleteVectorMask = true;
    pictura::savePreferences(pictura::loadPreferences(), session);
}

// lmc_trash_selected_row: in the extended-selection tree the current row can
// sit outside the selection (Ctrl+arrow); the trash still acts on the
// selected layer, prompting for its vector mask rather than deleting it.
void LayersMaskCommandsTest::trashActsOnTheSelectedRow()
{
    const QString path = fillLayer(16);
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    QVERIFY(pictura::layer_mask_add(*view, QStringLiteral("reveal-all")));
    QVERIFY(pictura::vector_mask_add(*view, QStringLiteral("reveal-all")));
    QCoreApplication::processEvents();
    panel_->refresh();
    panel_->selectPaths({path}, path);
    const int layers = view->layer_count();

    auto* tree = panel_->findChild<QTreeView*>();
    QVERIFY(tree != nullptr);
    tree->setFocus();
    QTest::keyClick(tree, Qt::Key_Down, Qt::ControlModifier);
    QCoreApplication::processEvents();
    QCOMPARE(panel_->selectedPaths(), QStringList{path});
    QVERIFY2(panel_->currentPath() != path, "the current row left the selection");

    int prompts = 0;
    layersTest(*panel_).setDialogDriverForTest([&](QDialog&) {
        ++prompts;
        return true;
    });
    QVERIFY(layersTest(*panel_).deleteButtonEnabledForTest());
    layersTest(*panel_).clickDeleteButtonForTest();
    QCoreApplication::processEvents();
    QCOMPARE(prompts, 1);
    QCOMPARE(view->layer_count(), layers);
    QVERIFY2(!pictura::vector_mask_present_path(*view, path), "the selected layer's vector mask");
    QVERIFY(pictura::layer_mask_present_path(*view, path));
}

void LayersMaskCommandsTest::groupMaskThumbnailActivates()
{
    QVERIFY(window_->newDocument(QStringLiteral("GroupMask"), 16, 16, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view);
    const QString group = view->add_group_in(QString());
    QVERIFY(!group.isEmpty());
    const QString child = view->add_layer_in(group);
    QVERIFY(!child.isEmpty());
    panel_->setView(view);
    panel_->refresh();
    pictura::select_layer_path(*view, group);
    QVERIFY(pictura::layer_mask_add(*view, QStringLiteral("reveal-all")));
    panel_->refresh();

    const auto snap = pictura::layers_api::snapshot(*view, 24, false);
    auto row = pictura::layers_api::LayerRow{};
    for (const auto& candidate : snap.rows) {
        if (candidate.path == group) {
            row = candidate;
        }
    }
    QVERIFY(row.hasMask);
    QVERIFY2(!row.maskThumbnail.isNull(), "a group mask has a document-sized thumbnail");
    panel_->refresh();
    QCoreApplication::processEvents();
    const bool clicked = layersTest(*panel_).clickMaskThumbnailForTest(group);
    QVERIFY2(clicked, "the group mask thumbnail is clickable");
    QTRY_COMPARE(pictura::mask_edit_target_get(*view), group);
}

void LayersMaskCommandsTest::groupMaskPaintRoundTrip()
{
    QVERIFY(window_->newDocument(QStringLiteral("GroupMaskPaint"), 16, 16, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view);
    const QString group = view->add_group_in(QString());
    QVERIFY(!group.isEmpty());
    QVERIFY(!view->add_layer_in(group).isEmpty());
    panel_->setView(view);
    panel_->refresh();
    pictura::select_layer_path(*view, group);
    QVERIFY(pictura::layer_mask_add(*view, QStringLiteral("reveal-all")));
    panel_->refresh();
    QVERIFY(pictura::mask_edit_target_set(*view, group));
    QCOMPARE(pictura::mask_edit_target_get(*view), group);
    const auto snap = pictura::layers_api::snapshot(*view, 24, false);
    auto row = pictura::layers_api::LayerRow{};
    for (const auto& candidate : snap.rows) {
        if (candidate.path == group) {
            row = candidate;
        }
    }
    QVERIFY(row.hasMask);
    QVERIFY(!row.maskThumbnail.isNull());
}


void LayersMaskCommandsTest::addMaskSubmenu()
{
    const QString path = fillLayer(16);
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    view->deselect();

    const QStringList submenu =
        layersTest(*panel_).rowMenuSubmenuTextsForPathForTest(path, QStringLiteral("Add Layer Mask"));
    QCOMPARE(submenu,
             (QStringList{QStringLiteral("Reveal All"), QStringLiteral("Hide All"),
                          QStringLiteral("Reveal Selection"), QStringLiteral("Hide Selection"),
                          QStringLiteral("From Transparency")}));
    QVERIFY2(layersTest(*panel_).rowMenuSubmenuItemEnabledForPathForTest(
                 path, QStringLiteral("Add Layer Mask"), QStringLiteral("Reveal All")),
             "Reveal All is enabled without a selection");
    QVERIFY2(!layersTest(*panel_).rowMenuSubmenuItemEnabledForPathForTest(
                 path, QStringLiteral("Add Layer Mask"), QStringLiteral("Reveal Selection")),
             "Reveal Selection is disabled without a selection");
    view->select_all();
    QVERIFY2(layersTest(*panel_).rowMenuSubmenuItemEnabledForPathForTest(
                 path, QStringLiteral("Add Layer Mask"), QStringLiteral("Reveal Selection")),
             "Reveal Selection is enabled with a selection");
    view->deselect();

    pictura::CommandRegistry* registry = window_->registry();
    QVERIFY(registry != nullptr);
    QVERIFY(registry->dispatch(
        QString::fromLatin1(pictura::command_ids::LayerMaskRevealAll)));
    QVERIFY(pictura::layer_mask_present_path(*view, path));
    QVERIFY(registry->dispatch(
        QString::fromLatin1(pictura::command_ids::LayerMaskDelete)));
    QVERIFY(!pictura::layer_mask_present_path(*view, path));
}

void LayersMaskCommandsTest::addVectorMaskSubmenu()
{
    const QString path = fillLayer(16);
    pictura::CommandRegistry* registry = window_->registry();
    QVERIFY(registry != nullptr);
    QVERIFY(registry->dispatch(
        QString::fromLatin1(pictura::command_ids::LayerVectorMaskRevealAll)));
    QVERIFY(pictura::vector_mask_present_path(*window_->activeView(), path));
}

void LayersMaskCommandsTest::layerMenuApplyAvailability()
{
    QVERIFY(window_->newDocument(QStringLiteral("ApplyGate"), 16, 16, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view->add_adjustment(QStringLiteral("hue-saturation")));
    QString path;
    for (int i = 0; i < pictura::layers_api::rowCount(*view); ++i) {
        const auto row = pictura::layers_api::rowAt(*view, i);
        if (row.hasAdjustment) {
            path = row.path;
        }
    }
    QVERIFY(!path.isEmpty());
    window_->selectLayerPath(path);
    QCoreApplication::processEvents();
    if (!pictura::layer_mask_present_path(*view, path)) {
        QVERIFY(pictura::layer_mask_add_path(*view, path, QStringLiteral("reveal-all")));
    }
    pictura::CommandRegistry* registry = window_->registry();
    QVERIFY(registry != nullptr);
    registry->refresh();
    QVERIFY(!registry->action(QString::fromLatin1(pictura::command_ids::LayerMaskApply))
                 ->isEnabled());
    // The mask-thumbnail menu and the Properties panel agree with the Layer menu.
    QVERIFY2(!layersTest(*panel_).maskMenuEnabledForPathForTest(path, QStringLiteral("Apply Layer Mask")),
             "the mask-thumbnail menu greys out Apply on an adjustment");

    const QString group = view->add_group_in(QString());
    QVERIFY(!group.isEmpty());
    QVERIFY(!view->add_layer_in(group).isEmpty());
    QVERIFY(pictura::layer_mask_add_path(*view, group, QStringLiteral("reveal-all")));
    window_->selectLayerPath(group);
    QCoreApplication::processEvents();
    auto* properties =
        window_->findChild<pictura::PropertiesPanel*>(QStringLiteral("propertiesPanel"));
    QVERIFY(properties != nullptr);
    properties->refresh();
    auto* apply = properties->findChild<QToolButton*>(QStringLiteral("propertiesMaskApply"));
    QVERIFY(apply != nullptr);
    QVERIFY2(!apply->isEnabled(), "the Properties panel greys out Apply on a group");
    QVERIFY2(!layersTest(*panel_).maskMenuEnabledForPathForTest(group, QStringLiteral("Apply Layer Mask")),
             "the mask-thumbnail menu greys out Apply on a group");
}

void LayersMaskCommandsTest::square(pictura::PictureView& view, double l, double t, double r,
                                    double b)
{
    for (const QPointF& p : {QPointF(l, t), QPointF(r, t), QPointF(r, b), QPointF(l, b)}) {
        pictura::path_append_corner(view, p.x(), p.y(), false);
        pictura::path_commit_anchor(view);
    }
    pictura::path_close(view);
}

// vmask_current_saved
void LayersMaskCommandsTest::currentPathUsesTheSelectedSavedPath()
{
    const QString path = fillLayer(16);
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    square(*view, 4, 4, 12, 12);
    QVERIFY(pictura::paths_save_work(*view, QStringLiteral("Outline")) >= 0);
    QVERIFY(!pictura::paths_has_work_path(*view));
    QCOMPARE(pictura::paths_active(*view), 0);

    pictura::CommandRegistry* registry = window_->registry();
    QVERIFY(registry != nullptr);
    registry->refresh();
    const QString id = QString::fromLatin1(pictura::command_ids::LayerVectorMaskCurrentPath);
    QVERIFY2(registry->action(id)->isEnabled(), "a selected saved path enables Current Path");
    QVERIFY(registry->dispatch(id));
    auto* properties = window_->findChild<pictura::PropertiesPanel*>();
    QVERIFY(properties && properties->vectorMaskSectionVisibleForTest());
    QCOMPARE(properties->messageForTest(), QStringLiteral("Masks"));
    QVERIFY(pictura::vector_mask_present_path(*view, path));
    QCOMPARE(view->sample_argb(1, 1), QColor(Qt::white).rgba());
    QVERIFY(view->sample_argb(8, 8) != QColor(Qt::white).rgba());
    registry->refresh();
    QVERIFY2(!registry->action(id)->isEnabled(), "the layer already has a vector mask");
}

// vmask_current_none
void LayersMaskCommandsTest::currentPathNeedsASelectedPath()
{
    const QString path = fillLayer(16);
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    square(*view, 4, 4, 12, 12);
    QVERIFY(pictura::paths_has_work_path(*view));
    QVERIFY(pictura::paths_set_active(*view, -2));

    pictura::CommandRegistry* registry = window_->registry();
    QVERIFY(registry != nullptr);
    registry->refresh();
    QVERIFY(!registry->action(QString::fromLatin1(pictura::command_ids::LayerVectorMaskCurrentPath))
                 ->isEnabled());
    QVERIFY(!pictura::vector_mask_add(*view, QStringLiteral("current-path")));
    QVERIFY(!pictura::vector_mask_present_path(*view, path));
}

// vmask_thumb_selects_row
void LayersMaskCommandsTest::vectorThumbnailSelectsTheMaskPath()
{
    const QString path = fillLayer(16);
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    QVERIFY(pictura::vector_mask_add(*view, QStringLiteral("reveal-all")));
    QCoreApplication::processEvents();
    panel_->refresh();

    auto* tree = panel_->findChild<QTreeView*>();
    QVERIFY(tree && tree->model());
    const auto matches = tree->model()->match(tree->model()->index(0, 0), pictura::PathRole, path,
                                              1, Qt::MatchExactly | Qt::MatchRecursive);
    QVERIFY(!matches.isEmpty());
    const QRect visual = tree->visualRect(matches.front());
    auto* delegate = static_cast<pictura::LayerRowDelegate*>(layersTest(*panel_).itemDelegateForTest());
    const QRect thumb = delegate->vectorMaskThumbRect(
        QRect(0, 0, visual.width(), visual.height()), matches.front());
    QVERIFY(!thumb.isEmpty());
    const QPoint at = layersTest(*panel_).rowViewportRectForTest(path).topLeft() + thumb.center();

    QTest::mouseClick(tree->viewport(), Qt::LeftButton, Qt::NoModifier, at);
    QCoreApplication::processEvents();
    QCOMPARE(pictura::paths_active(*view), -4);
    QCOMPARE(pictura::path_subpath_count(*view), 1);
    QTest::mouseClick(tree->viewport(), Qt::LeftButton, Qt::NoModifier, at);
    QCoreApplication::processEvents();
    QCOMPARE(pictura::paths_active(*view), -2);
}

PICTURA_QT_TEST_MAIN(LayersMaskCommandsTest)
#include "tst_layers_mask_commands.moc"
