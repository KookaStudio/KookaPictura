#include "selftest_layers_round3.h"
#include "icons.h"
#include "selftest_report.h"
#include "api/layers_api.h"

#include "frame.h"
#include "layer_new_dialog.h"
#include "panels/layers_panel_test_access.h"

#include "api/view_bridge.h"

#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtGui/QColor>
#include <QtGui/QImage>
#include <QtGui/QRegion>

namespace pictura {

namespace {

int rowForPath(PictureView* view, const QString& path)
{
    for (int i = 0; i < pictura::layers_api::rowCount(*view); ++i) {
        if (pictura::layers_api::rowAt(*view, i).path == path) {
            return i;
        }
    }
    return -1;
}

bool nearWhite(const QColor& color)
{
    return color.red() > 0xF0 && color.green() > 0xF0 && color.blue() > 0xF0;
}

} // namespace

int runLayersRound3Checks(PicturaMainWindow& frame)
{
    ST_BEGIN("lpr_rename_band");
    auto* panel = frame.findChild<LayersPanel*>(QStringLiteral("layersPanel"));
    if (!panel) {
        return pictura::selfTest().fail(pictura::selftest_codes::kCode352, "round3 panel fixture");
    }

    // lpr_rename_band (352): a double-click inside the rendered name label
    // opens the editor; the eye and chevron controls do not; a short label still
    // has a non-zero hit rect when thumbnails are off.
    {
        const bool created = frame.newDocument(QStringLiteral("RenameBand"), 8, 8,
                                               QStringLiteral("rgb"), 8,
                                               QStringLiteral("white"));
        PictureView* view = frame.activeView();
        if (!created || !view) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode352, "rename band fixture");
        }
        const int doc = frame.activeDocumentIndex();
        panel->setView(view);
        layersTest(*panel).setOptionsForTest(2, 1, false);
        const QString namePath = view->add_layer_in(QString());
        view->set_layer_name_path(namePath, QStringLiteral("Rename"));
        const QString group = view->add_group_in(QString());
        view->add_layer_in(group);
        panel->refresh();
        const bool nameOpens = layersTest(*panel).doubleClickAtForTest(namePath, true);
        const bool eyeNo = !layersTest(*panel).doubleClickAtForTest(namePath, false);
        const bool chevronNo = !layersTest(*panel).doubleClickChevronForTest(group);
        layersTest(*panel).setOptionsForTest(0, 1, false);
        panel->refresh();
        const bool zeroWidth = layersTest(*panel).rowNameRectForTest(namePath).width() > 0;
        const bool zeroWidthOpens = layersTest(*panel).doubleClickAtForTest(namePath, true);
        ST_PASS("lpr_rename_band name=%d eye=%d chevron=%d zero=%d zeroopen=%d",
                nameOpens ? 1 : 0, eyeNo ? 1 : 0, chevronNo ? 1 : 0, zeroWidth ? 1 : 0,
                zeroWidthOpens ? 1 : 0);
        if (!nameOpens || !eyeNo || !chevronNo || !zeroWidth || !zeroWidthOpens) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode352, "rename content band");
        }
        frame.closeDocument(doc, false);
    }

    // lpr_drop_root (353): the invalid parent index is drop-enabled and a
    // top-level below-gap resolves to a real above/below indicator.
    {
        ST_BEGIN("lpr_drop_root");
        const bool created = frame.newDocument(QStringLiteral("DropRoot"), 8, 8,
                                               QStringLiteral("rgb"), 8,
                                               QStringLiteral("white"));
        PictureView* view = frame.activeView();
        if (!created || !view) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode353, "root drop fixture");
        }
        const int doc = frame.activeDocumentIndex();
        panel->setView(view);
        const QString a = view->add_layer_in(QString());
        const QString b = view->add_layer_in(QString());
        view->set_layer_name_path(a, QStringLiteral("A"));
        view->set_layer_name_path(b, QStringLiteral("B"));
        panel->refresh();
        const bool rootEnabled = layersTest(*panel).rootDropEnabledForTest();
        const int mode = layersTest(*panel).dragMoveModeAtForTest(a, b, false);
        const bool indicator = layersTest(*panel).dropIndicatorShownForTest();
        ST_PASS("lpr_drop_root enabled=%d mode=%d indicator=%d", rootEnabled ? 1 : 0, mode,
                indicator ? 1 : 0);
        if (!rootEnabled || (mode != 0 && mode != 1) || !indicator) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode353, "top-level drop indicator");
        }
        frame.closeDocument(doc, false);
    }

    // lpr_drag_cursor (354): a drag shows the closed hand and restores the
    // previous cursor when it ends.
    {
        const QCursor before = layersTest(*panel).dragCursorForTest();
        layersTest(*panel).beginDragCursorForTest();
        const QCursor during = layersTest(*panel).dragCursorForTest();
        layersTest(*panel).endDragCursorForTest();
        const QCursor after = layersTest(*panel).dragCursorForTest();
        const QCursor closed = pictura::cursor(Qt::ClosedHandCursor);
        const bool ok = before != closed && during == closed && after == before;
        ST_BEGIN("lpr_drag_cursor");
        ST_PASS("lpr_drag_cursor before=%d during=%d after=%d",
                int(before.shape()), int(during.shape()), int(after.shape()));
        if (!ok) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode354, "drag closed-hand cursor");
        }
    }

    // lpr_background_dialog (355): the name-and-color factory is name/color only;
    // accepting the dialog converts in place to the next free `Layer N` with the
    // chosen label, in one undo state.
    {
        ST_BEGIN("lpr_background_dialog");
        const bool created = frame.newDocument(QStringLiteral("BgConvertDialog"), 8, 8,
                                               QStringLiteral("rgb"), 8,
                                               QStringLiteral("transparent"));
        PictureView* view = frame.activeView();
        if (!created || !view) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode355, "background dialog fixture");
        }
        const int doc = frame.activeDocumentIndex();
        panel->setView(view);
        view->background_from_layer(QStringLiteral("0"));
        panel->refresh();
        LayerNewDialog shape(QStringLiteral("Layer 1"), nullptr);
        const bool nameColorOnly = shape.nameColorOnlyForTest()
            && !shape.clippingVisibleForTest()
            && shape.spec().name == QStringLiteral("Layer 1") && shape.spec().opacity == 255;
        const QString expected = view->next_layer_name(QStringLiteral("Layer"));
        const bool wasBackground =
            pictura::layers_api::rowAt(*view, rowForPath(view, QStringLiteral("0"))).kind == QStringLiteral("background");
        const int base = view->history_count();
        layersTest(*panel).setBackgroundConvertForTest(true, expected, 3);
        layersTest(*panel).doubleClickAtForTest(QStringLiteral("0"), true);
        const int row = rowForPath(view, QStringLiteral("0"));
        const bool converted = row >= 0 && pictura::layers_api::rowAt(*view, row).kind == QStringLiteral("pixel");
        const bool named = row >= 0 && pictura::layers_api::rowAt(*view, row).name == expected;
        const bool labeled = row >= 0 && pictura::layers_api::rowAt(*view, row).color == 3;
        const bool unlocked = view->layer_lock(0) == 0;
        const bool oneStep = view->history_count() == base + 1;
        ST_PASS("lpr_background_dialog factory=%d expected=%s kind=%s name=%s color=%d history=%d",
                nameColorOnly ? 1 : 0, qPrintable(expected),
                qPrintable(pictura::layers_api::rowAt(*view, row).kind), qPrintable(pictura::layers_api::rowAt(*view, row).name),
                pictura::layers_api::rowAt(*view, row).color, view->history_count() - base);
        if (!nameColorOnly || !wasBackground || !converted || !named || !labeled || !unlocked
            || !oneStep) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode355, "background conversion dialog");
        }
        frame.closeDocument(doc, false);
    }

    // lpr_background_cancel (356): cancelling the dialog leaves the Background
    // flag, lock, name, pixels, and history untouched.
    {
        ST_BEGIN("lpr_background_cancel");
        const bool created = frame.newDocument(QStringLiteral("BgConvertCancel"), 8, 8,
                                               QStringLiteral("rgb"), 8,
                                               QStringLiteral("transparent"));
        PictureView* view = frame.activeView();
        if (!created || !view) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode356, "background cancel fixture");
        }
        const int doc = frame.activeDocumentIndex();
        panel->setView(view);
        view->background_from_layer(QStringLiteral("0"));
        panel->refresh();
        const int row = rowForPath(view, QStringLiteral("0"));
        const QString beforeName = pictura::layers_api::rowAt(*view, row).name;
        const int beforeLock = view->layer_lock(0);
        const unsigned beforePixel = view->sample_argb(0, 0);
        const int base = view->history_count();
        layersTest(*panel).setBackgroundConvertForTest(false, QString(), 0);
        layersTest(*panel).doubleClickAtForTest(QStringLiteral("0"), true);
        const bool unchanged = pictura::layers_api::rowAt(*view, row).kind == QStringLiteral("background")
            && pictura::layers_api::rowAt(*view, row).name == beforeName && view->layer_lock(0) == beforeLock
            && view->sample_argb(0, 0) == beforePixel && view->history_count() == base;
        ST_PASS("lpr_background_cancel kind=%s name=%s lock=%d history=%d",
                qPrintable(pictura::layers_api::rowAt(*view, row).kind), qPrintable(pictura::layers_api::rowAt(*view, row).name),
                view->layer_lock(0), view->history_count() - base);
        if (!unchanged) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode356, "background conversion cancel");
        }
        frame.closeDocument(doc, false);
    }

    // The color-label fill check (retired, was exit code 357) now lives in
    // the Qt Test suite (`tst_layers_panel::layerSurfaceCompleteness`), which
    // asserts the full visibility-column fill and no chip.

    // lpr_highlight_clip (358): the selection highlight changes the content and
    // the eye cell follows it; an unselected eye cell stays one shade lighter
    // than its row.
    {
        ST_BEGIN("lpr_highlight_clip");
        const bool created = frame.newDocument(QStringLiteral("HighlightClip"), 8, 8,
                                               QStringLiteral("rgb"), 8,
                                               QStringLiteral("white"));
        PictureView* view = frame.activeView();
        if (!created || !view) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode358, "highlight clip fixture");
        }
        const int doc = frame.activeDocumentIndex();
        panel->setView(view);
        layersTest(*panel).setOptionsForTest(2, 1, false);
        const QString path = view->add_layer_in(QString());
        view->set_layer_name_path(path, QStringLiteral("Clip"));
        panel->refresh();
        panel->selectPaths(QStringList{path}, path);
        const QImage selected = layersTest(*panel).rowImageForTest(path);
        const QRect eye = layersTest(*panel).rowEyeRectForTest(path);
        panel->selectPaths(QStringList{}, QString());
        const QImage unselected = layersTest(*panel).rowImageForTest(path);
        bool contentDiffers = false;
        for (int y = 0; y < selected.height() && !contentDiffers; ++y) {
            for (int x = 0; x < selected.width(); ++x) {
                if (!eye.contains(x, y) && selected.pixel(x, y) != unselected.pixel(x, y)) {
                    contentDiffers = true;
                    break;
                }
            }
        }
        const QColor selectedEye = selected.pixelColor(eye.left() + 2, eye.top() + 1);
        const QColor selectedRow = selected.pixelColor(selected.width() - 4, 1);
        const QColor unselectedEye = unselected.pixelColor(eye.left() + 2, eye.top() + 1);
        const QColor unselectedRow = unselected.pixelColor(unselected.width() - 4, 1);
        const bool eyeSelected = selectedEye == selectedRow;
        const bool eyeLighter = unselectedEye.lightness() > unselectedRow.lightness();
        ST_PASS("lpr_highlight_clip contentDiffers=%d eyeSelected=%d eyeLighter=%d",
                contentDiffers ? 1 : 0, eyeSelected ? 1 : 0, eyeLighter ? 1 : 0);
        if (!contentDiffers || !eyeSelected || !eyeLighter) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode358, "selected-row eye clip");
        }
        frame.closeDocument(doc, false);
    }

    // lpr_thumb_frame (359): regular thumbnails show a two-tone checkerboard
    // under a 1 px black outline, the singular active layer adds white corner
    // brackets one pixel outside, and zero selection drops them; a group keeps
    // the folder glyph and draws no checkerboard.
    {
        ST_BEGIN("lpr_thumb_frame");
        const bool created = frame.newDocument(QStringLiteral("ThumbFrame"), 16, 16,
                                               QStringLiteral("rgb"), 8,
                                               QStringLiteral("white"));
        PictureView* view = frame.activeView();
        if (!created || !view) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode359, "thumbnail frame fixture");
        }
        const int doc = frame.activeDocumentIndex();
        panel->setView(view);
        layersTest(*panel).setOptionsForTest(2, 1, false);
        const QString path = view->add_layer_in(QString());
        view->set_layer_name_path(path, QStringLiteral("Frame"));
        panel->refresh();
        panel->selectPaths(QStringList{path}, path);
        const QImage image = layersTest(*panel).rowImageForTest(path);
        const QRect thumb = layersTest(*panel).rowThumbRectForTest(path);
        const QColor checkerA = image.pixelColor(thumb.left() + 2, thumb.top() + 2);
        const QColor checkerB = image.pixelColor(thumb.left() + 5, thumb.top() + 2);
        const bool checker = checkerA.red() >= 0xB0 && checkerA.green() >= 0xB0
            && checkerB.red() >= 0xB0 && checkerB.green() >= 0xB0 && checkerA != checkerB;
        const QColor outline = image.pixelColor(thumb.left(), thumb.top() + thumb.height() / 2);
        const bool outlined = outline.red() < 0x40 && outline.green() < 0x40;
        const QColor bracket = image.pixelColor(thumb.left() + 2, thumb.top() - 1);
        const bool bracketed = nearWhite(bracket);
        panel->selectPaths(QStringList{}, QString());
        const QImage none = layersTest(*panel).rowImageForTest(path);
        const bool noBrackets = !nearWhite(none.pixelColor(thumb.left() + 2, thumb.top() - 1));
        const QString group = view->add_group_in(QString());
        panel->refresh();
        const QImage groupImage = layersTest(*panel).rowImageForTest(group);
        const QRect groupThumb = layersTest(*panel).rowThumbRectForTest(group);
        const bool groupNoChecker =
            !nearWhite(groupImage.pixelColor(groupThumb.left() + 2, groupThumb.top() + 2));
        ST_PASS("lpr_thumb_frame checker=%d outline=%d bracket=%d none=%d group=%d",
                checker ? 1 : 0, outlined ? 1 : 0, bracketed ? 1 : 0, noBrackets ? 1 : 0,
                groupNoChecker ? 1 : 0);
        if (!checker || !outlined || !bracketed || !noBrackets || !groupNoChecker) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode359, "thumbnail checker/frame/brackets");
        }
        frame.closeDocument(doc, false);
    }

    // lpr_row_fonts (360): the Background name is italic, ordinary names normal,
    // and a linked row is underlined through its role.
    {
        ST_BEGIN("lpr_row_fonts");
        const bool created = frame.newDocument(QStringLiteral("RowFonts"), 8, 8,
                                               QStringLiteral("rgb"), 8,
                                               QStringLiteral("transparent"));
        PictureView* view = frame.activeView();
        if (!created || !view) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode360, "row fonts fixture");
        }
        const int doc = frame.activeDocumentIndex();
        panel->setView(view);
        view->background_from_layer(QStringLiteral("0"));
        panel->refresh();
        const bool bgItalic = layersTest(*panel).rowNameItalicForTest(QStringLiteral("0"));
        const bool bgNoUnderline = !layersTest(*panel).rowNameUnderlineForTest(QStringLiteral("0"));
        const QString plain = view->add_layer_in(QString());
        view->set_layer_name_path(plain, QStringLiteral("Plain"));
        const bool linked = view->link_layers(QStringList{plain}, true) > 0;
        panel->refresh();
        const bool plainNormal = !layersTest(*panel).rowNameItalicForTest(plain);
        const bool linkedRole = layersTest(*panel).rowLinkedForTest(plain);
        const bool linkedUnderline = layersTest(*panel).rowNameUnderlineForTest(plain);
        const bool placedRole = !layersTest(*panel).rowPlacedForTest(plain);
        ST_PASS("lpr_row_fonts bgItalic=%d bgPlain=%d plainNormal=%d linked=%d underline=%d placed=%d",
                bgItalic ? 1 : 0, bgNoUnderline ? 1 : 0, plainNormal ? 1 : 0, linked ? 1 : 0,
                linkedUnderline ? 1 : 0, placedRole ? 1 : 0);
        if (!bgItalic || !bgNoUnderline || !plainNormal || !linked || !linkedRole
            || !linkedUnderline || !placedRole) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode360, "row typography roles");
        }
        frame.closeDocument(doc, false);
    }

    // lpr_row_height (361): the row height honours the named 28 px floor.
    {
        const int height = layersTest(*panel).rowHeightForTest();
        ST_BEGIN("lpr_row_height");
        ST_PASS("lpr_row_height height=%d", height);
        if (height < 28) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode361, "row height floor");
        }
    }

    // lpr_nesting_hidden (362): the panel hides the nesting-lock button while the
    // other lock controls remain.
    {
        const bool hidden = layersTest(*panel).lockNestingHiddenForTest();
        const bool others = layersTest(*panel).lockButtonCountForTest() == 5
            && layersTest(*panel).lockIconsPresentForTest();
        ST_BEGIN("lpr_nesting_hidden");
        ST_PASS("lpr_nesting_hidden hidden=%d others=%d", hidden ? 1 : 0, others ? 1 : 0);
        if (!hidden || !others) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode362, "nesting button hidden");
        }
    }

    // lpr_eye_gutter (387): the eye glyph is centred in its fixed gutter with
    // equal left/right padding, and a 1 px darker separator sits at the gutter's
    // right edge. lpr_thumb_gap (388): a non-expandable row's thumbnail starts
    // closer than a group's at the same depth. lpr_thumb_aspect (389): a wide
    // document's thumbnail is letterboxed, not stretched. lpr_drop_indicator
    // (390): a sibling gap yields a line and a drop-into a group an outline; an
    // invalid target yields none.
    {
        ST_BEGIN("lpr_eye_gutter");
        const bool created = frame.newDocument(QStringLiteral("FollowupCosmetics"), 20, 10,
                                               QStringLiteral("rgb"), 8,
                                               QStringLiteral("white"));
        PictureView* view = frame.activeView();
        if (!created || !view) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode387, "follow-up cosmetics fixture");
        }
        const int doc = frame.activeDocumentIndex();
        panel->setView(view);
        layersTest(*panel).setOptionsForTest(2, 1, false);
        const QString group = view->add_group_in(QString());
        view->add_layer_in(group);
        const QString a = view->add_layer_in(QString());
        const QString b = view->add_layer_in(QString());
        view->set_layer_name_path(a, QStringLiteral("A"));
        view->set_layer_name_path(b, QStringLiteral("B"));
        panel->refresh();

        const bool centred = layersTest(*panel).eyeGutterCentredForTest(a);
        const bool separator = layersTest(*panel).eyeSeparatorPresentForTest(a);
        ST_PASS("lpr_eye_gutter centred=%d separator=%d", centred ? 1 : 0, separator ? 1 : 0);
        if (!centred || !separator) {
            frame.closeDocument(doc, false);
            return pictura::selfTest().fail(pictura::selftest_codes::kCode387, "eye gutter centring/separator");
        }

        const int regularLeft = layersTest(*panel).rowThumbRectForTest(a).left();
        const int groupLeft = layersTest(*panel).rowThumbRectForTest(group).left();
        const bool closer = regularLeft >= 0 && groupLeft > regularLeft;
        ST_BEGIN("lpr_thumb_gap");
        ST_PASS("lpr_thumb_gap regular=%d group=%d", regularLeft, groupLeft);
        if (!closer) {
            frame.closeDocument(doc, false);
            return pictura::selfTest().fail(pictura::selftest_codes::kCode388, "non-group thumbnail gap");
        }

        const QRect thumb = layersTest(*panel).rowThumbRectForTest(a);
        const bool wide = thumb.width() > thumb.height() && thumb.height() > 0;
        const bool ratio = thumb.height() * 2 == thumb.width();
        ST_BEGIN("lpr_thumb_aspect");
        ST_PASS("lpr_thumb_aspect w=%d h=%d", thumb.width(), thumb.height());
        if (!wide || !ratio) {
            frame.closeDocument(doc, false);
            return pictura::selfTest().fail(pictura::selftest_codes::kCode389, "thumbnail aspect letterbox");
        }

        const int sibling = layersTest(*panel).dropIndicatorForTest(a, b, 1);
        const int into = layersTest(*panel).dropIndicatorForTest(a, group, 2);
        const int invalid = layersTest(*panel).dropIndicatorForTest(group, group, 2);
        ST_BEGIN("lpr_drop_indicator");
        ST_PASS("lpr_drop_indicator sibling=%d into=%d invalid=%d", sibling, into, invalid);
        if (sibling != 1 || into != 2 || invalid != 0) {
            frame.closeDocument(doc, false);
            return pictura::selfTest().fail(pictura::selftest_codes::kCode390, "custom drop indicator");
        }
        frame.closeDocument(doc, false);
    }

    // lpr_row_height_raised (391): a Medium-thumbnail row is at least 34 px tall,
    // from the single named floor shared by sizeHint and the delegate.
    {
        layersTest(*panel).setOptionsForTest(2, 1, false);
        const int height = layersTest(*panel).rowHeightForTest();
        ST_BEGIN("lpr_row_height_raised");
        ST_PASS("lpr_row_height_raised height=%d", height);
        if (height < 34) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode391, "raised row height");
        }
    }

    return 0;
}

} // namespace pictura
