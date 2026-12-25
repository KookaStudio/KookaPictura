#include "selftest_layers_filter.h"
#include "selftest_report.h"
#include "api/layers_api.h"

#include "frame.h"
#include "panels/layers_panel_test_access.h"

#include "api/view_bridge.h"

#include <QtCore/QSet>
#include <QtCore/QString>
#include <QtCore/QStringList>

namespace {

QSet<QString> pathSet(const QStringList& paths)
{
    return QSet<QString>(paths.begin(), paths.end());
}

QString pathForKind(pictura::PictureView* view, const QString& kind)
{
    for (int i = 0; i < pictura::layers_api::rowCount(*view); ++i) {
        if (pictura::layers_api::rowAt(*view, i).kind == kind) {
            return pictura::layers_api::rowAt(*view, i).path;
        }
    }
    return QString();
}

QStringList allPaths(pictura::PictureView* view)
{
    QStringList paths;
    for (int i = 0; i < pictura::layers_api::rowCount(*view); ++i) {
        paths.push_back(pictura::layers_api::rowAt(*view, i).path);
    }
    return paths;
}

} // namespace

int pictura::runLayersFilterChecks(pictura::PicturaMainWindow& frame)
{
    // lfs_name (201): Name is a case-insensitive substring; a match is shown and
    // every non-matching row (including the background) is hidden.
    {
        ST_BEGIN("lfs_name");
        const bool created = frame.newDocument(QStringLiteral("FilterName"), 16, 16,
                                               QStringLiteral("rgb"), 8,
                                               QStringLiteral("white"));
        pictura::PictureView* view = frame.activeView();
        auto* panel = frame.findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
        if (!created || !view || !panel) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode201, "name fixture");
        }
        const int doc = frame.activeDocumentIndex();
        panel->setView(view);
        const QString sky = view->add_layer_in(QString());
        const QString ground = view->add_layer_in(QString());
        view->set_layer_name_path(sky, QStringLiteral("sky"));
        view->set_layer_name_path(ground, QStringLiteral("ground"));
        panel->refresh();
        const int full = layersTest(*panel).visiblePathsForTest().size();
        layersTest(*panel).setFilterNameForTest(QStringLiteral("sky"), true);
        const bool named = pathSet(layersTest(*panel).visiblePathsForTest()) == QSet<QString>{sky};
        layersTest(*panel).setFilterNameForTest(QStringLiteral("SKY"), true);
        const bool cased = pathSet(layersTest(*panel).visiblePathsForTest()) == QSet<QString>{sky};
        ST_PASS("lfs_name full=%d named=%d cased=%d", full, named ? 1 : 0, cased ? 1 : 0);
        if (full < 3 || !named || !cased) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode201, "name filter");
        }
        frame.closeDocument(doc, false);
    }

    // lfs_kind (202): pixel and adjustment selected shows exactly those two;
    // group and background are hidden.
    {
        ST_BEGIN("lfs_kind");
        const bool created = frame.newDocument(QStringLiteral("FilterKind"), 16, 16,
                                               QStringLiteral("rgb"), 8,
                                               QStringLiteral("white"));
        pictura::PictureView* view = frame.activeView();
        auto* panel = frame.findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
        if (!created || !view || !panel) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode202, "kind fixture");
        }
        const int doc = frame.activeDocumentIndex();
        panel->setView(view);
        const QString pixel = view->add_layer_in(QString());
        view->set_layer_name_path(pixel, QStringLiteral("raster"));
        view->add_adjustment(QStringLiteral("invert"));
        view->add_group_in(QString());
        view->background_from_layer(QStringLiteral("0"));
        panel->refresh();
        const QString adjustment = pathForKind(view, QStringLiteral("adjustment"));
        layersTest(*panel).setFilterKindForTest({QStringLiteral("pixel"), QStringLiteral("adjustment")}, true);
        const QSet<QString> visible = pathSet(layersTest(*panel).visiblePathsForTest());
        const bool kindOk =
            visible == QSet<QString>{pixel, adjustment} && !adjustment.isEmpty();
        ST_PASS("lfs_kind visible=%d", visible.size());
        if (!kindOk) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode202, "kind filter");
        }
        frame.closeDocument(doc, false);
    }

    // lfs_mode (203): Multiply narrows to Multiply layers, and a second Name
    // criterion ANDs with it.
    {
        ST_BEGIN("lfs_mode");
        const bool created = frame.newDocument(QStringLiteral("FilterMode"), 16, 16,
                                               QStringLiteral("rgb"), 8,
                                               QStringLiteral("white"));
        pictura::PictureView* view = frame.activeView();
        auto* panel = frame.findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
        if (!created || !view || !panel) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode203, "mode fixture");
        }
        const int doc = frame.activeDocumentIndex();
        panel->setView(view);
        const QString shadowMul = view->add_layer_in(QString());
        const QString shadowNorm = view->add_layer_in(QString());
        const QString otherMul = view->add_layer_in(QString());
        view->set_layer_name_path(shadowMul, QStringLiteral("shadow"));
        view->set_layer_name_path(shadowNorm, QStringLiteral("shadow"));
        view->set_layer_name_path(otherMul, QStringLiteral("other"));
        view->set_layers_blend({shadowMul}, QStringLiteral("mul "));
        view->set_layers_blend({otherMul}, QStringLiteral("mul "));
        panel->refresh();
        layersTest(*panel).setFilterModeForTest(QStringLiteral("mul "), true);
        const QSet<QString> modeOnly = pathSet(layersTest(*panel).visiblePathsForTest());
        layersTest(*panel).setFilterNameForTest(QStringLiteral("shadow"), true);
        const QSet<QString> modeAndName = pathSet(layersTest(*panel).visiblePathsForTest());
        const bool modeOk = modeOnly == QSet<QString>{shadowMul, otherMul};
        const bool andOk = modeAndName == QSet<QString>{shadowMul};
        ST_PASS("lfs_mode mode=%d and=%d", modeOk ? 1 : 0, andOk ? 1 : 0);
        if (!modeOk || !andOk) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode203, "mode filter");
        }
        frame.closeDocument(doc, false);
    }

    // lfs_color (204): the Red label matches exactly the red-labelled row.
    {
        ST_BEGIN("lfs_color");
        const bool created = frame.newDocument(QStringLiteral("FilterColor"), 16, 16,
                                               QStringLiteral("rgb"), 8,
                                               QStringLiteral("white"));
        pictura::PictureView* view = frame.activeView();
        auto* panel = frame.findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
        if (!created || !view || !panel) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode204, "color fixture");
        }
        const int doc = frame.activeDocumentIndex();
        panel->setView(view);
        const QString red = view->add_layer_in(QString());
        const QString plain = view->add_layer_in(QString());
        view->set_layer_name_path(red, QStringLiteral("red-one"));
        view->set_layer_name_path(plain, QStringLiteral("plain-one"));
        view->set_layers_color({red}, 1);
        panel->refresh();
        layersTest(*panel).setFilterColorForTest(1, true);
        const bool colorOk = pathSet(layersTest(*panel).visiblePathsForTest()) == QSet<QString>{red};
        ST_PASS("lfs_color ok=%d", colorOk ? 1 : 0);
        if (!colorOk) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode204, "color filter");
        }
        frame.closeDocument(doc, false);
    }

    // lfs_none (205): a no-match filter empties the view without touching the
    // document; toggling it off restores every row.
    {
        ST_BEGIN("lfs_none");
        const bool created = frame.newDocument(QStringLiteral("FilterNone"), 16, 16,
                                               QStringLiteral("rgb"), 8,
                                               QStringLiteral("white"));
        pictura::PictureView* view = frame.activeView();
        auto* panel = frame.findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
        if (!created || !view || !panel) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode205, "none fixture");
        }
        const int doc = frame.activeDocumentIndex();
        panel->setView(view);
        view->add_layer_in(QString());
        view->add_layer_in(QString());
        panel->refresh();
        const int rows = pictura::layers_api::rowCount(*view);
        layersTest(*panel).setFilterNameForTest(QStringLiteral("no-such-layer-xyz"), true);
        const bool empty = layersTest(*panel).visiblePathsForTest().isEmpty();
        const bool unchanged = pictura::layers_api::rowCount(*view) == rows;
        layersTest(*panel).setFilterNameForTest(QString(), false);
        const bool restored = layersTest(*panel).visiblePathsForTest().size() == rows;
        ST_PASS("lfs_none empty=%d unchanged=%d restored=%d", empty ? 1 : 0,
                unchanged ? 1 : 0, restored ? 1 : 0);
        if (!empty || !unchanged || !restored) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode205, "none filter");
        }
        frame.closeDocument(doc, false);
    }

    // lfs_ancestor (206): a group with one matching child is promoted and
    // expanded; its non-matching sibling stays hidden.
    {
        ST_BEGIN("lfs_ancestor");
        const bool created = frame.newDocument(QStringLiteral("FilterAncestor"), 16, 16,
                                               QStringLiteral("rgb"), 8,
                                               QStringLiteral("white"));
        pictura::PictureView* view = frame.activeView();
        auto* panel = frame.findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
        if (!created || !view || !panel) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode206, "ancestor fixture");
        }
        const int doc = frame.activeDocumentIndex();
        panel->setView(view);
        const QString group = view->add_group_in(QString());
        const QString match = view->add_layer_in(group);
        const QString sibling = view->add_layer_in(group);
        view->set_layer_name_path(match, QStringLiteral("match"));
        view->set_layer_name_path(sibling, QStringLiteral("sibling"));
        panel->refresh();
        layersTest(*panel).setFilterNameForTest(QStringLiteral("match"), true);
        const QSet<QString> visible = pathSet(layersTest(*panel).visiblePathsForTest());
        const bool ancestorOk = visible == QSet<QString>{group, match};
        ST_PASS("lfs_ancestor visible=%d ok=%d", visible.size(), ancestorOk ? 1 : 0);
        if (!ancestorOk) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode206, "ancestor promotion");
        }
        frame.closeDocument(doc, false);
    }

    // lfs_toggle (207): enabling, changing, and disabling the filter adds no
    // history and does not dirty the document.
    {
        ST_BEGIN("lfs_toggle");
        const bool created = frame.newDocument(QStringLiteral("FilterToggle"), 16, 16,
                                               QStringLiteral("rgb"), 8,
                                               QStringLiteral("white"));
        pictura::PictureView* view = frame.activeView();
        auto* panel = frame.findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
        if (!created || !view || !panel) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode207, "toggle fixture");
        }
        const int doc = frame.activeDocumentIndex();
        panel->setView(view);
        view->add_layer_in(QString());
        panel->refresh();
        const int history = view->history_count();
        const bool dirty = view->is_dirty();
        layersTest(*panel).setFilterNameForTest(QStringLiteral("layer"), true);
        layersTest(*panel).setFilterKindForTest({QStringLiteral("pixel")}, true);
        layersTest(*panel).setFilterAttributeForTest(QStringLiteral("visible"), true);
        layersTest(*panel).setFilterNameForTest(QString(), false);
        const bool historyOk = view->history_count() == history;
        const bool dirtyOk = view->is_dirty() == dirty;
        ST_PASS("lfs_toggle history=%d dirty=%d", historyOk ? 1 : 0, dirtyOk ? 1 : 0);
        if (!historyOk || !dirtyOk) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode207, "filter history");
        }
        frame.closeDocument(doc, false);
    }

    // lfs_live (208): renaming a layer to match the active Name filter makes it
    // appear on the next refresh without re-entering the filter.
    {
        ST_BEGIN("lfs_live");
        const bool created = frame.newDocument(QStringLiteral("FilterLive"), 16, 16,
                                               QStringLiteral("rgb"), 8,
                                               QStringLiteral("white"));
        pictura::PictureView* view = frame.activeView();
        auto* panel = frame.findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
        if (!created || !view || !panel) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode208, "live fixture");
        }
        const int doc = frame.activeDocumentIndex();
        panel->setView(view);
        const QString layer = view->add_layer_in(QString());
        view->set_layer_name_path(layer, QStringLiteral("ground"));
        panel->refresh();
        layersTest(*panel).setFilterNameForTest(QStringLiteral("sky"), true);
        const bool hidden = layersTest(*panel).visiblePathsForTest().isEmpty();
        view->set_layer_name_path(layer, QStringLiteral("sky"));
        panel->refresh();
        const bool shown = pathSet(layersTest(*panel).visiblePathsForTest()) == QSet<QString>{layer};
        ST_PASS("lfs_live hidden=%d shown=%d", hidden ? 1 : 0, shown ? 1 : 0);
        if (!hidden || !shown) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode208, "live filter");
        }
        frame.closeDocument(doc, false);
    }

    // lfs_reset (209): switching documents returns the filter to Kind/off and
    // shows the new document's full tree.
    {
        ST_BEGIN("lfs_reset");
        const bool createdA = frame.newDocument(QStringLiteral("FilterResetA"), 16, 16,
                                                QStringLiteral("rgb"), 8,
                                                QStringLiteral("white"));
        pictura::PictureView* viewA = frame.activeView();
        auto* panel = frame.findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
        if (!createdA || !viewA || !panel) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode209, "reset fixture A");
        }
        const int docA = frame.activeDocumentIndex();
        panel->setView(viewA);
        const QString target = viewA->add_layer_in(QString());
        viewA->set_layer_name_path(target, QStringLiteral("target"));
        panel->refresh();
        layersTest(*panel).setFilterNameForTest(QStringLiteral("target"), true);
        const bool filtered = pathSet(layersTest(*panel).visiblePathsForTest()) == QSet<QString>{target};

        const bool createdB = frame.newDocument(QStringLiteral("FilterResetB"), 16, 16,
                                                QStringLiteral("rgb"), 8,
                                                QStringLiteral("white"));
        pictura::PictureView* viewB = frame.activeView();
        if (!createdB || !viewB) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode209, "reset fixture B");
        }
        const int docB = frame.activeDocumentIndex();
        panel->setView(viewB);
        panel->refresh();
        const bool minimal = pathSet(layersTest(*panel).visiblePathsForTest()) == pathSet(allPaths(viewB));
        const bool dimensionOk = layersTest(*panel).filterDimensionForTest() == 1;
        ST_PASS("lfs_reset filtered=%d dimension=%d minimal=%d", filtered ? 1 : 0,
                dimensionOk ? 1 : 0, minimal ? 1 : 0);
        if (!filtered || !dimensionOk || !minimal) {
            return pictura::selfTest().fail(pictura::selftest_codes::kCode209, "filter reset");
        }
        frame.closeDocument(docB, false);
        frame.closeDocument(docA, false);
    }

    return 0;
}
