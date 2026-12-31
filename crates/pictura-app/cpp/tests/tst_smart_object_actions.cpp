#include <QtTest/QtTest>
#include "api/layers_api.h"

#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QPoint>
#include <QtCore/QStringList>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtGui/QAction>
#include <QtWidgets/QDialog>
#include <QtWidgets/QMenu>
#include <QtWidgets/QToolButton>

#include "api/document_bridge.h"
#include "api/engine_bridge.h"
#include "commands.h"
#include "dialogs.h"
#include "frame.h"
#include "import_save_coordinator.h"
#include "panels/layers_panel_test_access.h"
#include "panels/panel_column.h"
#include "panels/panel_group.h"
#include "api/layers_bridge.h"

#include "qt_test_support.h"
#include "vector_pdf_fixture.h"

namespace {

QString id(const char* command)
{
    return QString::fromLatin1(command);
}

} // namespace

// The advanced Smart Object actions: Reset Transform, Convert to Layers, and
// New Smart Object via Copy. The engine behavior is unit-tested in
// pictura-render; these cover the command/menu wiring and the one-undo-state
// contract.
class SmartObjectActionsTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void rowMenuOffersSmartRows();
    void rowMenuOffersSmartObjectContents();
    void editContentsDispatchesBySourceKind();
    void embeddedThumbnailContents();
    void embeddedThumbnailCloseChoices();
    void embeddedThumbnailCancelledUpdate();
    void commandsRequireASmartObject();
    void backgroundRowConvertsToSmartObject();
    void resetTransformRecordsOneState();
    void convertToLayersConsumesObject();
    void newViaCopyAddsIndependentLayer();
    void stackModeMenuRows();
    void stackModeStateFollowsTheLayer();
    void stackModeRecordsOneState();
    void stackModeRefusalRecordsNothing();
    void layerSmartObjectsMenuOrder();
    void smartObjectsMenuStatesAndRasterize();
    void rowMenuSmartObjectOrder();
    void panelMenuOffersFullLayersMenu();

private:
    QString makeSmartLayer(pictura::PictureView* view, pictura::LayersPanel* panel);
    QString makeStackLayer(pictura::LayersPanel* panel, const QString& dir);

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void SmartObjectActionsTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    window_->show();
    QCoreApplication::processEvents();
}

void SmartObjectActionsTest::cleanup()
{
    if (window_) {
        while (window_->activeDocumentIndex() >= 0) {
            window_->closeDocument(window_->activeDocumentIndex(), false);
        }
    }
}

QString SmartObjectActionsTest::makeSmartLayer(pictura::PictureView* view,
                                               pictura::LayersPanel* panel)
{
    view->add_layer(-1);
    panel->refresh();
    const QString path = pictura::layers_api::rowAt(*view, 0).path;
    panel->selectPaths({path}, path);
    window_->registry()->refresh();
    if (!view->convert_to_smart_object(path)) {
        return QString();
    }
    panel->refresh();
    window_->registry()->refresh();
    return path;
}

void SmartObjectActionsTest::rowMenuOffersSmartRows()
{
    auto* panel = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(panel != nullptr);
    // Presence is kind-based: a `pixel` row carrying the smart flag offers them.
    const QStringList smart = layersTest(*panel).smartRowMenuTextsForTest();
    QVERIFY2(smart.contains(QStringLiteral("Reset Transform")), "Reset Transform row");
    QVERIFY2(smart.contains(QStringLiteral("Convert to Layers")), "Convert to Layers row");
    QVERIFY2(smart.contains(QStringLiteral("New Smart Object via Copy")),
             "New Smart Object via Copy row");
    QVERIFY2(smart.contains(QStringLiteral("Edit Contents")), "Edit Contents row");
    QVERIFY2(smart.contains(QStringLiteral("Replace Contents…")), "Replace Contents row");
    QVERIFY2(smart.contains(QStringLiteral("Export Contents…")), "Export Contents row");
    QVERIFY2(smart.contains(QStringLiteral("Relink to File…")), "Relink to File row");
    QVERIFY2(smart.contains(QStringLiteral("Relink to Library Graphic…")),
             "Relink to Library Graphic row");
    QVERIFY2(smart.contains(QStringLiteral("Convert to Linked…")), "Convert to Linked row");
    QVERIFY2(!layersTest(*panel).rowMenuEnabledForTest(QStringLiteral("pixel"),
                                           QStringLiteral("Relink to Library Graphic…")),
             "Relink to Library Graphic is a disabled placeholder");

    const QStringList pixel = layersTest(*panel).rowMenuTextsForTest(QStringLiteral("pixel"));
    QVERIFY2(!pixel.contains(QStringLiteral("Reset Transform")), "plain pixel omits Reset");
    QVERIFY2(!pixel.contains(QStringLiteral("Convert to Layers")), "plain pixel omits Convert");
    QVERIFY2(!pixel.contains(QStringLiteral("New Smart Object via Copy")),
             "plain pixel omits via Copy");
    QVERIFY2(!pixel.contains(QStringLiteral("Edit Contents")), "plain pixel omits Edit Contents");
    QVERIFY2(!pixel.contains(QStringLiteral("Replace Contents…")),
             "plain pixel omits Replace Contents");
    QVERIFY2(!pixel.contains(QStringLiteral("Export Contents…")),
             "plain pixel omits Export Contents");
    QVERIFY2(!pixel.contains(QStringLiteral("Relink to File…")), "plain pixel omits Relink");
    QVERIFY2(!pixel.contains(QStringLiteral("Relink to Library Graphic…")),
             "plain pixel omits Relink to Library Graphic");
    QVERIFY2(!pixel.contains(QStringLiteral("Convert to Linked…")),
             "plain pixel omits Convert to Linked");
    QVERIFY2(pixel.contains(QStringLiteral("Convert to Smart Object")),
             "plain pixel offers Convert to Smart Object");

    // Enablement follows the target: disabled on a plain layer, enabled once the
    // layer is a smart object.
    QVERIFY(window_->newDocument(QStringLiteral("SmartRows"), 16, 16, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view != nullptr);
    view->add_layer(-1);
    panel->refresh();
    const QString path = pictura::layers_api::rowAt(*view, 0).path;
    QVERIFY2(!layersTest(*panel).rowMenuEnabledForPathForTest(path, QStringLiteral("Reset Transform")),
             "a plain layer disables Reset Transform");
    QVERIFY2(layersTest(*panel).rowMenuEnabledForPathForTest(path, QStringLiteral("Convert to Smart Object")),
             "a plain layer enables Convert to Smart Object");
    QVERIFY2(view->convert_to_smart_object(path), "convert to smart object");
    panel->refresh();
    QVERIFY2(layersTest(*panel).rowMenuEnabledForPathForTest(path, QStringLiteral("Reset Transform")),
             "a smart layer enables Reset Transform");
    QVERIFY2(layersTest(*panel).rowMenuEnabledForPathForTest(path, QStringLiteral("Convert to Layers")),
             "a smart layer enables Convert to Layers");
    QVERIFY2(layersTest(*panel).rowMenuEnabledForPathForTest(path, QStringLiteral("New Smart Object via Copy")),
             "a smart layer enables New Smart Object via Copy");
    QVERIFY2(!layersTest(*panel).rowMenuEnabledForPathForTest(path, QStringLiteral("Convert to Smart Object")),
             "an existing smart object disables Convert to Smart Object");
    QVERIFY2(!layersTest(*panel).rowMenuEnabledForPathForTest(path,
                                                  QStringLiteral("Relink to Library Graphic…")),
             "Relink to Library Graphic is a disabled placeholder");
    QVERIFY(layersTest(*panel).rowMenuToolTipForPathForTest(path,
                                                 QStringLiteral("Relink to Library Graphic…"))
                .contains(QStringLiteral("not implemented yet")));
}

// The contents rows: Convert to Smart Object acts on the row directly, the
// Edit/Replace/Export rows run on the row's path through the frame, and the
// linked rows are present but disabled until #113 lands.
void SmartObjectActionsTest::rowMenuOffersSmartObjectContents()
{
    QVERIFY(window_->newDocument(QStringLiteral("SmartContents"), 16, 16, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    pictura::PictureView* view = window_->activeView();
    auto* panel = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(view && panel);

    // Convert to Smart Object from the row menu converts the row and selects the
    // new object, recording one state.
    view->add_layer(-1);
    panel->refresh();
    const QString path = pictura::layers_api::rowAt(*view, 0).path;
    const int before = view->history_count();
    QVERIFY2(layersTest(*panel).performRowActionForTest(QStringLiteral("convertToSmartObject"), path),
             "the row menu converts the layer");
    QCOMPARE(view->history_count(), before + 1);
    QVERIFY2(!view->layer_smart_object_state(path).isEmpty(), "the row became a smart object");

    const QStringList rows = layersTest(*panel).rowMenuTextsForPathForTest(path);
    QVERIFY2(rows.contains(QStringLiteral("Edit Contents")), "edit contents row present");
    QVERIFY2(rows.contains(QStringLiteral("Replace Contents…")), "replace contents row present");
    QVERIFY2(rows.contains(QStringLiteral("Export Contents…")), "export contents row present");
    QVERIFY2(rows.contains(QStringLiteral("Relink to File…")), "relink row present");
    QVERIFY2(rows.contains(QStringLiteral("Convert to Linked…")), "convert to linked row present");

    QVERIFY2(layersTest(*panel).rowMenuEnabledForPathForTest(path, QStringLiteral("Edit Contents")),
             "an editable source enables Edit Contents");
    QVERIFY2(layersTest(*panel).rowMenuEnabledForPathForTest(path, QStringLiteral("Replace Contents…")),
             "a replaceable object enables Replace Contents");
    QVERIFY2(layersTest(*panel).rowMenuEnabledForPathForTest(path, QStringLiteral("Export Contents…")),
             "a payload enables Export Contents");
    QVERIFY2(!layersTest(*panel).rowMenuEnabledForPathForTest(path, QStringLiteral("Relink to File…")),
             "Relink to File requires an eligible external source");
    QVERIFY2(!layersTest(*panel).rowMenuEnabledForPathForTest(path, QStringLiteral("Convert to Linked…")),
             "this object does not yet have a preserved source record");

    // The contents rows carry the row's path to the frame through the signal,
    // and the frame acts on it: Edit Contents opens a new untitled editor tab
    // (no file dialog), which proves the signal is connected end to end.
    const int tabsBefore = window_->documentCount();
    QVERIFY(layersTest(*panel).performRowActionForTest(QStringLiteral("editContents"), path));
    QCOMPARE(window_->documentCount(), tabsBefore + 1);
}

void SmartObjectActionsTest::editContentsDispatchesBySourceKind()
{
    using namespace pictura;
    QVERIFY(window_->newDocument(QStringLiteral("Edit source kinds"), 100, 50,
                                  QStringLiteral("rgb"), 8, QStringLiteral("white")));
    PictureView& view = *window_->activeView();
    auto* panel = window_->findChild<LayersPanel*>(QStringLiteral("layersPanel"));
    auto* files = window_->findChild<ImportSaveCoordinator*>();
    QVERIFY(panel && files);
    auto* registry = window_->registry();
    const QString editId = id(command_ids::LayerSmartObjectEditContents);
    QVERIFY(registry->action(editId));
    window_->selectLayerPath(layers_api::rowAt(view, 0).path);
    registry->refresh();
    QVERIFY(!registry->action(editId)->isEnabled());
    const int initialTabs = window_->documentCount();
    registry->dispatch(editId);
    QCOMPARE(window_->documentCount(), initialTabs);

    const QString psd = makeSmartLayer(&view, panel);
    QVERIFY(!psd.isEmpty());
    const int internalHistory = view.history_count();
    QVERIFY(layersTest(*panel).performRowActionForTest(QStringLiteral("editContents"), psd));
    QCOMPARE(window_->documentCount(), initialTabs + 1);
    QVERIFY(window_->activeFilePath().isEmpty());
    QCOMPARE(window_->activeView()->layer_count(), 1);
    QCOMPARE(view.history_count(), internalHistory);
    QVERIFY(window_->closeDocument(window_->activeDocumentIndex(), false));

    if (!test::haveVectorRasterizer()) {
        return;
    }
    const QByteArray bytes = test::vectorPdf();
    const auto* data = reinterpret_cast<const std::uint8_t*>(bytes.constData());
    const ::rust::Slice<const std::uint8_t> pdf(data, static_cast<std::size_t>(bytes.size()));
    const auto rendered = prepare_vector_pdf(pdf, 1, 2, 100, 50, true);
    QVERIFY2(rendered.error.isEmpty(), qPrintable(rendered.error));
    const QString vector = place_prepared_pdf(view, rendered, pdf, QStringLiteral("source.ai"),
                                              true, QStringLiteral("Paste"));
    QVERIFY(!vector.isEmpty());
    window_->selectLayerPath(vector);
    registry->refresh();
    QVERIFY(registry->action(editId)->isEnabled());
    QString launch;
    files->setVectorEditorLauncherForTest([&launch](const QString& file) {
        launch = file;
        return true;
    });
    const int vectorHistory = view.history_count();
    const bool dispatched = registry->dispatch(editId);
    files->setVectorEditorLauncherForTest({});
    QVERIFY(dispatched);
    QCOMPARE(window_->documentCount(), initialTabs);
    QCOMPARE(view.history_count(), vectorHistory);
    QVERIFY(launch.endsWith(QStringLiteral(".ai")));
    QCOMPARE(test::fixtureBytes(launch), bytes);
    auto* editor = window_->findChild<QDialog*>(QStringLiteral("vectorEditContents"));
    QVERIFY(editor);
    editor->reject();
}

void SmartObjectActionsTest::embeddedThumbnailContents()
{
    using namespace pictura;
    QVERIFY(window_->newDocument(QStringLiteral("Embedded thumbnail"), 16, 16,
                                 QStringLiteral("rgb"), 8, QStringLiteral("white")));
    auto* origin = window_->activeView();
    auto* panel = window_->findChild<LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(origin && panel);
    const QString path = origin->add_solid_fill(0xff2244aau);
    QVERIFY(origin->rasterize_fill_content(path));
    QVERIFY(origin->convert_to_smart_object(path));
    QVERIFY(origin->set_layer_name_path(path, QStringLiteral("Clipped / Source?")));
    window_->selectLayerPath(path);
    if (!layer_mask_present_path(*origin, path)) {
        QVERIFY(layer_mask_add_path(*origin, path, QStringLiteral("reveal-all")));
    }
    QVERIFY(layer_mask_present_path(*origin, path));
    panel->refresh();
    QCOMPARE(origin->sample_argb(0, 0), 0xff2244aau);
    const auto checkThumbnail = [&](QRgb expected) {
        for (const bool positioned : {false, true}) {
            const auto snapshot = layers_api::snapshot(*origin, 16, positioned);
            QImage thumbnail;
            for (const auto& row : snapshot.rows) {
                if (row.path == path) {
                    thumbnail = row.thumbnail;
                    break;
                }
            }
            QVERIFY(!thumbnail.isNull());
            QCOMPARE(thumbnail.pixel(8, 8), expected);
        }
    };
    checkThumbnail(0xff2244aau);
    const int history = origin->history_count();
    const int tabs = window_->documentCount();

    bool styleOpened = false;
    layersTest(*panel).setDialogDriverForTest([&styleOpened](QDialog&) {
        styleOpened = true;
        return false;
    });
    const bool maskClicked = layersTest(*panel).doubleClickMaskForTest(path);
    const int tabsAfterMask = window_->documentCount();
    const bool thumbnailClicked = layersTest(*panel).doubleClickThumbnailForTest(path);
    layersTest(*panel).setDialogDriverForTest(nullptr);
    QVERIFY(maskClicked);
    QCOMPARE(tabsAfterMask, tabs);
    QVERIFY(thumbnailClicked);
    QVERIFY(!styleOpened);
    QCOMPARE(window_->documentCount(), tabs + 1);
    QVERIFY(window_->activeFilePath().isEmpty());
    auto* editor = window_->activeView();
    QVERIFY(editor && editor != origin);
    const QString file = editor->file_path();
    const QString name = QStringLiteral("Clipped _ Source_.psb");
    QCOMPARE(window_->documentName(window_->activeDocumentIndex()), name);
    QCOMPARE(QFileInfo(file).fileName(), name);
    QVERIFY(test::fixtureBytes(file).startsWith(QByteArray("8BPS\0\x02", 6)));
    QVERIFY(!editor->is_dirty());
    QCOMPARE(origin->history_count(), history);

    const QString fill = editor->add_solid_fill(0xff22cc44u);
    QVERIFY(editor->rasterize_fill_content(fill));
    QCOMPARE(editor->layer_count(), 2);
    QVERIFY(window_->saveActive(false));
    QCOMPARE(origin->sample_argb(0, 0), 0xff22cc44u);
    checkThumbnail(0xff22cc44u);
    QCOMPARE(origin->history_count(), history + 1);
    QVERIFY(!editor->is_dirty());
    QVERIFY(test::fixtureBytes(file).startsWith(QByteArray("8BPS\0\x02", 6)));
    QTemporaryDir replacementDir;
    QVERIFY(replacementDir.isValid());
    const QString replacement = replacementDir.filePath(QStringLiteral("replacement.psb"));
    QVERIFY(QFile::copy(file, replacement));
    QVERIFY(window_->closeDocument(window_->activeDocumentIndex(), false));
    QVERIFY(!QFileInfo::exists(file));
    QCOMPARE(window_->activeView(), origin);
    window_->selectLayerPath(path);
    auto* registry = window_->registry();
    for (const int opacity : {200, 125, 255}) {
        QCOMPARE(origin->set_layers_opacity({path}, opacity), 1);
        registry->refresh();
        for (const char* command : {command_ids::LayerSmartObjectEditContents,
                                    command_ids::LayerSmartObjectResetTransform,
                                    command_ids::LayerSmartObjectConvertToLayers,
                                    command_ids::LayerSmartObjectsStackModeMean}) {
            const auto* action = registry->action(id(command));
            QVERIFY(action && action->isEnabled());
        }
    }
    QCOMPARE(origin->sample_argb(0, 0), 0xff22cc44u);
    QVERIFY(origin->replace_smart_object_contents(path, replacement));
    QCOMPARE(origin->history_label(origin->history_index()), QStringLiteral("Replace Contents"));
}

void SmartObjectActionsTest::embeddedThumbnailCloseChoices()
{
    using namespace pictura;
    QVERIFY(window_->newDocument(QStringLiteral("Embedded close"), 16, 16,
                                 QStringLiteral("rgb"), 8, QStringLiteral("white")));
    auto* origin = window_->activeView();
    QVERIFY(origin);
    const int original = window_->activeDocumentIndex();
    const QString path = origin->add_solid_fill(0xff2244aau);
    QVERIFY(origin->rasterize_fill_content(path));
    QVERIFY(origin->convert_to_smart_object(path));
    const int history = origin->history_count();
    for (const auto choice : {UnsavedChoice::Save, UnsavedChoice::Discard}) {
        QVERIFY(window_->editSmartObjectContents(path));
        auto* editor = window_->activeView();
        QVERIFY(editor && editor != origin);
        const QString file = editor->file_path();
        const quint32 colour = choice == UnsavedChoice::Save ? 0xff22cc44u : 0xffcc4444u;
        const QString fill = editor->add_solid_fill(colour);
        QVERIFY(editor->rasterize_fill_content(fill));
        setRequestUnsavedChoice(&choice);
        const bool closed = window_->closeDocument(window_->activeDocumentIndex(), true);
        setRequestUnsavedChoice(nullptr);
        QVERIFY(closed);
        QCOMPARE(window_->activeView(), origin);
        QVERIFY(!QFileInfo::exists(file));
        QCOMPARE(origin->sample_argb(0, 0), 0xff22cc44u);
        QCOMPARE(origin->history_count(), history + 1);
    }

    QVERIFY(window_->editSmartObjectContents(path));
    auto* orphan = window_->activeView();
    QVERIFY(orphan && orphan != origin);
    const QString file = orphan->file_path();
    const QString fill = orphan->add_solid_fill(0xffcc4444u);
    QVERIFY(orphan->rasterize_fill_content(fill));
    QVERIFY(window_->closeDocument(original, false));
    QCOMPARE(window_->activeView(), orphan);
    QVERIFY(orphan->is_dirty());
    QVERIFY(orphan->file_path().isEmpty());
    QVERIFY(window_->documentName(window_->activeDocumentIndex()).startsWith(QStringLiteral("Untitled")));
    QVERIFY(!QFileInfo::exists(file));
    bool saveAsOffered = false;
    setSaveFileNameProviderForTest([&](QWidget*, const QString&, const QString&,
                                      const QStringList&, QString*) {
        saveAsOffered = true;
        return QString();
    });
    const bool saved = window_->saveActive();
    setSaveFileNameProviderForTest({});
    QVERIFY(!saved);
    QVERIFY(saveAsOffered);
    QVERIFY(!QFileInfo::exists(file));

    auto other = test::makeMainWindow();
    QVERIFY(other);
    QVERIFY(other->newDocument(QStringLiteral("Embedded shutdown"), 4, 4,
                               QStringLiteral("rgb"), 8, QStringLiteral("white")));
    auto* otherOrigin = other->activeView();
    QVERIFY(otherOrigin);
    const QString otherPath = otherOrigin->add_solid_fill(0xff2244aau);
    QVERIFY(otherOrigin->rasterize_fill_content(otherPath));
    QVERIFY(otherOrigin->convert_to_smart_object(otherPath));
    QVERIFY(other->editSmartObjectContents(otherPath));
    const QString shutdownFile = other->activeView()->file_path();
    QVERIFY(QFileInfo::exists(shutdownFile));
    other.reset();
    QVERIFY(!QFileInfo::exists(shutdownFile));
}

void SmartObjectActionsTest::embeddedThumbnailCancelledUpdate()
{
    using namespace pictura;
    QVERIFY(window_->newDocument(QStringLiteral("Embedded cancel"), 16, 16,
                                 QStringLiteral("rgb"), 8, QStringLiteral("white")));
    auto* origin = window_->activeView();
    QVERIFY(origin);
    const QString path = origin->add_solid_fill(0xff2244aau);
    QVERIFY(origin->rasterize_fill_content(path));
    QVERIFY(origin->convert_to_smart_object(path));
    const int history = origin->history_count();
    QVERIFY(window_->editSmartObjectContents(path));
    auto* editor = window_->activeView();
    QVERIFY(editor && editor != origin);
    const QString fill = editor->add_solid_fill(0xff22cc44u);
    QVERIFY(editor->rasterize_fill_content(fill));

    document_job_set_delay(*origin, 3000);
    bool cancelled = false;
    QTimer cancel;
    QObject::connect(&cancel, &QTimer::timeout, &cancel, [&] {
        if (document_job_pending(*origin)) {
            document_job_cancel(*origin);
            cancel.stop();
            cancelled = true;
        }
    });
    cancel.start(10);
    const bool saved = window_->saveActive(false);
    cancel.stop();
    document_job_set_delay(*origin, 0);
    QVERIFY(cancelled);
    QVERIFY(!saved);
    QCOMPARE(window_->activeView(), editor);
    QVERIFY(editor->is_dirty());
    QCOMPARE(origin->sample_argb(0, 0), 0xff2244aau);
    QCOMPARE(origin->history_count(), history);

    QVERIFY(window_->saveActive(false));
    QCOMPARE(origin->sample_argb(0, 0), 0xff22cc44u);
    QCOMPARE(origin->history_count(), history + 1);
    QVERIFY(!editor->is_dirty());
}

void SmartObjectActionsTest::commandsRequireASmartObject()
{
    QVERIFY(window_->newDocument(QStringLiteral("SmartCmds"), 16, 16, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    pictura::PictureView* view = window_->activeView();
    auto* panel = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    pictura::CommandRegistry* registry = window_->registry();
    QVERIFY(view && panel && registry);

    // A transparent pixel layer is not yet a smart object, so reset/convert are
    // disabled while convert-to-smart-object is enabled.
    view->add_layer(-1);
    panel->refresh();
    const QString path = pictura::layers_api::rowAt(*view, 0).path;
    panel->selectPaths({path}, path);
    registry->refresh();
    QVERIFY(registry->action(id(pictura::command_ids::LayerSmartObjectConvertTo))->isEnabled());
    QVERIFY(!registry->action(id(pictura::command_ids::LayerSmartObjectResetTransform))->isEnabled());
    QVERIFY(
        !registry->action(id(pictura::command_ids::LayerSmartObjectConvertToLayers))->isEnabled());
    QVERIFY(!registry->action(id(pictura::command_ids::LayerSmartObjectNewViaCopy))->isEnabled());

    QVERIFY(view->convert_to_smart_object(path));
    panel->refresh();
    registry->refresh();
    QVERIFY(registry->action(id(pictura::command_ids::LayerSmartObjectResetTransform))->isEnabled());
    QVERIFY(
        registry->action(id(pictura::command_ids::LayerSmartObjectConvertToLayers))->isEnabled());
    QVERIFY(
        registry->action(id(pictura::command_ids::LayerSmartObjectNewViaCopy))->isEnabled());
}

void SmartObjectActionsTest::resetTransformRecordsOneState()
{
    QVERIFY(window_->newDocument(QStringLiteral("SmartReset"), 16, 16, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    pictura::PictureView* view = window_->activeView();
    auto* panel = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    pictura::CommandRegistry* registry = window_->registry();
    QVERIFY(view && panel && registry);
    const QString path = makeSmartLayer(view, panel);
    QVERIFY2(!path.isEmpty(), "smart layer prepared");

    const int before = view->history_count();
    QVERIFY(registry->dispatch(id(pictura::command_ids::LayerSmartObjectResetTransform)));
    QCOMPARE(view->history_count(), before + 1);
    QVERIFY2(!view->layer_smart_object_state(path).isEmpty(), "stays a smart object");
}

void SmartObjectActionsTest::convertToLayersConsumesObject()
{
    QVERIFY(window_->newDocument(QStringLiteral("SmartLayers"), 16, 16, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    pictura::PictureView* view = window_->activeView();
    auto* panel = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    pictura::CommandRegistry* registry = window_->registry();
    QVERIFY(view && panel && registry);
    const QString path = makeSmartLayer(view, panel);
    QVERIFY2(!path.isEmpty(), "smart layer prepared");

    const int before = view->history_count();
    QVERIFY(registry->dispatch(id(pictura::command_ids::LayerSmartObjectConvertToLayers)));
    QCOMPARE(view->history_count(), before + 1);
    QVERIFY2(view->layer_smart_object_state(path).isEmpty(), "object consumed into layers");
    QVERIFY(!registry->action(id(pictura::command_ids::LayerSmartObjectConvertToLayers))
                 ->isEnabled());
}

void SmartObjectActionsTest::newViaCopyAddsIndependentLayer()
{
    QVERIFY(window_->newDocument(QStringLiteral("SmartCopy"), 16, 16, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    pictura::PictureView* view = window_->activeView();
    auto* panel = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    pictura::CommandRegistry* registry = window_->registry();
    QVERIFY(view && panel && registry);
    const QString path = makeSmartLayer(view, panel);
    QVERIFY2(!path.isEmpty(), "smart layer prepared");

    const int layersBefore = pictura::layers_api::rowCount(*view);
    const int before = view->history_count();
    QVERIFY(registry->dispatch(id(pictura::command_ids::LayerSmartObjectNewViaCopy)));
    QCOMPARE(view->history_count(), before + 1);
    QCOMPARE(pictura::layers_api::rowCount(*view), layersBefore + 1);
    QVERIFY2(!view->layer_smart_object_state(path).isEmpty(), "original keeps its source");
    const QString copy = pictura::layers_api::rowAt(*view, 0).path;
    QCOMPARE(pictura::selected_layer_paths(*view), QStringList{copy});
    QCOMPARE(pictura::layer_selection_anchor(*view), copy);
}

// A Background is a convertible target: the row menu and the command offer
// Convert to Smart Object, the conversion unlocks it (no longer a Background)
// and records one state, and a group row still omits the row.
void SmartObjectActionsTest::backgroundRowConvertsToSmartObject()
{
    QVERIFY(window_->newDocument(QStringLiteral("SmartBackground"), 16, 16,
                                 QStringLiteral("rgb"), 8, QStringLiteral("white")));
    pictura::PictureView* view = window_->activeView();
    auto* panel = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    pictura::CommandRegistry* registry = window_->registry();
    QVERIFY(view && panel && registry);

    // The bridge newDocument makes a plain layer; flag it as the Background.
    const QString path = pictura::layers_api::rowAt(*view, 0).path;
    QVERIFY2(view->background_from_layer(path), "the layer becomes the Background");
    panel->refresh();
    QCOMPARE(view->layer_kind(path.toInt()), QStringLiteral("background"));

    QVERIFY2(layersTest(*panel).rowMenuEnabledForPathForTest(path, QStringLiteral("Convert to Smart Object")),
             "a Background row enables Convert to Smart Object");
    panel->selectPaths({path}, path);
    registry->refresh();
    QVERIFY(registry->action(id(pictura::command_ids::LayerSmartObjectConvertTo))->isEnabled());

    // A group row shows the command disabled, because the engine refuses a
    // group conversion.
    const QString group = view->add_group_in(QString());
    panel->refresh();
    QVERIFY2(layersTest(*panel).rowMenuTextsForPathForTest(group)
                  .contains(QStringLiteral("Convert to Smart Object")),
             "a group row shows Convert to Smart Object");
    QVERIFY2(!layersTest(*panel).rowMenuEnabledForPathForTest(group,
                                                  QStringLiteral("Convert to Smart Object")),
             "a group row disables Convert to Smart Object");

    panel->selectPaths({path}, path);
    registry->refresh();
    const int before = view->history_count();
    QVERIFY2(layersTest(*panel).performRowActionForTest(QStringLiteral("convertToSmartObject"), path),
             "the Background row converts");
    QCOMPARE(view->history_count(), before + 1);
    QCOMPARE(view->history_label(before), QStringLiteral("Convert to Smart Object"));
    QVERIFY2(view->layer_kind(path.toInt()) != QStringLiteral("background"),
             "the row is no longer a Background");
    QVERIFY2(!view->layer_smart_object_state(path).isEmpty(), "the Background became a smart object");
    panel->refresh();
    QVERIFY2(!layersTest(*panel).rowMenuEnabledForPathForTest(path, QStringLiteral("Convert to Smart Object")),
             "an existing smart object disables Convert to Smart Object");
}

void SmartObjectActionsTest::layerSmartObjectsMenuOrder()
{
    QMenu* menu = window_->registry()->menu(
        {QStringLiteral("Layer"), QStringLiteral("Smart Objects")});
    QVERIFY(menu != nullptr);
    QStringList rows;
    bool hasStackMode = false;
    for (QAction* action : menu->actions()) {
        if (action->isSeparator()) {
            rows << QStringLiteral("---");
        } else if (action->menu()) {
            rows << action->text();
            if (action->text() == QStringLiteral("Stack Mode")) {
                hasStackMode = true;
            }
        } else {
            rows << action->text();
        }
    }
    QStringList expected = {
        QStringLiteral("Convert to Smart Object"),
        QStringLiteral("New Smart Object via Copy"),
        QStringLiteral("---"),
        QStringLiteral("Reveal in File Manager"),
        QStringLiteral("Update Modified Content"),
        QStringLiteral("Update All Modified Content"),
        QStringLiteral("Inspect Linked Source…"),
        QStringLiteral("Edit Contents"),
        QStringLiteral("Reset Transform"),
        QStringLiteral("Relink to File…"),
        QStringLiteral("Relink to Library Graphic…"),
        QStringLiteral("Replace Contents…"),
        QStringLiteral("Export Contents…"),
        QStringLiteral("---"),
        QStringLiteral("Embed Linked"),
        QStringLiteral("Embed All Linked"),
        QStringLiteral("Convert to Linked…"),
        QStringLiteral("Convert to Layers"),
    };
    if (hasStackMode) {
        expected << QStringLiteral("---") << QStringLiteral("Stack Mode");
    }
    expected << QStringLiteral("Rasterize");
    QCOMPARE(rows, expected);
}

void SmartObjectActionsTest::smartObjectsMenuStatesAndRasterize()
{
    QVERIFY(window_->newDocument(QStringLiteral("SmartMenuState"), 16, 16,
                                 QStringLiteral("rgb"), 8, QStringLiteral("white")));
    pictura::PictureView* view = window_->activeView();
    auto* panel = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    pictura::CommandRegistry* registry = window_->registry();
    QVERIFY(view && panel && registry);
    const QString path = makeSmartLayer(view, panel);
    QVERIFY(!path.isEmpty());
    panel->selectPaths({path}, path);
    registry->refresh();

    const auto enabled = [&](const char* command) {
        QAction* action = registry->action(id(command));
        return action && action->isEnabled();
    };
    QVERIFY2(!enabled(pictura::command_ids::LayerSmartObjectConvertTo),
             "an existing smart object cannot convert again");
    QVERIFY(enabled(pictura::command_ids::LayerSmartObjectNewViaCopy));
    QVERIFY(enabled(pictura::command_ids::LayerSmartObjectEditContents));
    QVERIFY(enabled(pictura::command_ids::LayerSmartObjectResetTransform));
    QVERIFY(enabled(pictura::command_ids::LayerSmartObjectReplaceContents));
    QVERIFY(enabled(pictura::command_ids::LayerSmartObjectExportContents));
    QVERIFY(enabled(pictura::command_ids::LayerSmartObjectConvertToLayers));
    QVERIFY(enabled(pictura::command_ids::LayerSmartObjectsRasterize));
    QVERIFY2(!enabled(pictura::command_ids::LayerSmartObjectRevealInFileManager),
             "embedded objects have no recorded source path");
    QVERIFY2(!enabled(pictura::command_ids::LayerSmartObjectUpdateModified),
             "embedded objects have no linked source to update");
    QVERIFY2(!enabled(pictura::command_ids::LayerSmartObjectUpdateAllModified),
             "embedded objects have no linked source to update");
    QVERIFY2(!enabled(pictura::command_ids::LayerSmartObjectRelinkToFile),
             "embedded objects have no external link to relink");
    QVERIFY(!enabled(pictura::command_ids::LayerSmartObjectRelinkToLibrary));
    QVERIFY(!enabled(pictura::command_ids::LayerSmartObjectEmbedLinked));
    QVERIFY(!enabled(pictura::command_ids::LayerSmartObjectEmbedAllLinked));

    const int before = view->history_count();
    QVERIFY(registry->dispatch(id(pictura::command_ids::LayerSmartObjectsRasterize)));
    QCOMPARE(view->history_count(), before + 1);
    QVERIFY2(view->layer_smart_object_state(path).isEmpty(), "Rasterize consumes the object");
}

void SmartObjectActionsTest::rowMenuSmartObjectOrder()
{
    auto* panel = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(panel != nullptr);
    const QStringList rows = layersTest(*panel).smartRowMenuTextsForTest();
    const QStringList expectedOrder = {
        QStringLiteral("Convert to Smart Object"),
        QStringLiteral("New Smart Object via Copy"),
        QStringLiteral("Edit Contents"),
        QStringLiteral("Reset Transform"),
        QStringLiteral("Relink to File…"),
        QStringLiteral("Relink to Library Graphic…"),
        QStringLiteral("Replace Contents…"),
        QStringLiteral("Export Contents…"),
        QStringLiteral("Inspect Linked Source…"),
        QStringLiteral("Convert to Linked…"),
        QStringLiteral("Convert to Layers"),
    };
    int previous = -1;
    for (const QString& text : expectedOrder) {
        const int index = rows.indexOf(text);
        QVERIFY2(index >= 0, qPrintable(text));
        QVERIFY2(index > previous, qPrintable(text));
        previous = index;
    }
}

void SmartObjectActionsTest::panelMenuOffersFullLayersMenu()
{
    const QStringList expected = {
        QStringLiteral("New Layer…"),
        QStringLiteral("Copy CSS"),
        QStringLiteral("Copy SVG"),
        QStringLiteral("Duplicate Layer…"),
        QStringLiteral("Delete Layer"),
        QStringLiteral("Delete Hidden Layers"),
        QStringLiteral("Quick Export as PNG"),
        QStringLiteral("Export As…"),
        QStringLiteral("New Group…"),
        QStringLiteral("New Group from Layers…"),
        QStringLiteral("Collapse All Groups"),
        QStringLiteral("New Artboard…"),
        QStringLiteral("Artboard from Group…"),
        QStringLiteral("Artboard from Layers…"),
        QStringLiteral("Frame from Layers…"),
        QStringLiteral("Convert to Frame"),
        QStringLiteral("Lock Layers…"),
        QStringLiteral("Convert to Smart Object"),
        QStringLiteral("Edit Contents"),
        QStringLiteral("Reset Transform"),
        QStringLiteral("Convert to Layers"),
        QStringLiteral("Blending Options…"),
        QStringLiteral("Edit Adjustment…"),
        QStringLiteral("Create Clipping Mask"),
        QStringLiteral("Link Layers"),
        QStringLiteral("Select Linked Layers"),
        QStringLiteral("Merge Down"),
        QStringLiteral("Merge Visible"),
        QStringLiteral("Flatten Image"),
        QStringLiteral("Animation Options"),
        QStringLiteral("Panel Options…"),
    };
    QCOMPARE(pictura::PanelGroup::menuTextsForPanel(QStringLiteral("layersPanel")), expected);

    QVERIFY(window_->newDocument(QStringLiteral("SmartPanelMenu"), 16, 16,
                                 QStringLiteral("rgb"), 8, QStringLiteral("white")));
    pictura::PictureView* view = window_->activeView();
    auto* panel = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    pictura::CommandRegistry* registry = window_->registry();
    pictura::PanelColumn* column = window_->columnForPanel(QStringLiteral("layersPanel"));
    pictura::PanelGroup* group = column ? column->groupForPanel(QStringLiteral("layersPanel"))
                                        : nullptr;
    QVERIFY(view && panel && registry && group);
    column->showPanel(QStringLiteral("layersPanel"), true);
    QCoreApplication::processEvents();
    const QString smart = makeSmartLayer(view, panel);
    QVERIFY(!smart.isEmpty());
    panel->selectPaths({smart}, smart);
    panel->refresh();
    registry->refresh();

    QToolButton* header = group->headerMenuButtonForTest();
    QVERIFY(header && header->menu());
    QMenu* menu = header->menu();
    menu->popup(QPoint(0, 0));
    QCoreApplication::processEvents();
    const QStringList live = group->panelMenuTextsForTest();
    QVERIFY(live.contains(QStringLiteral("Close")));
    QVERIFY(live.contains(QStringLiteral("Close Tab Group")));
    QVERIFY2(!group->panelMenuEnabledForTest(QStringLiteral("Convert to Smart Object")),
             "an existing smart object disables Convert to Smart Object");
    QVERIFY2(group->panelMenuEnabledForTest(QStringLiteral("Edit Contents")),
             "a smart object enables Edit Contents");
    QVERIFY2(group->panelMenuEnabledForTest(QStringLiteral("Reset Transform")),
             "a smart object enables Reset Transform");
    QVERIFY2(group->panelMenuEnabledForTest(QStringLiteral("Convert to Layers")),
             "a smart object enables Convert to Layers");
    QVERIFY2(group->panelMenuEnabledForTest(QStringLiteral("Blending Options…")),
             "a smart object enables Blending Options");
    QVERIFY2(!group->panelMenuEnabledForTest(QStringLiteral("Edit Adjustment…")),
             "a smart object is not an adjustment layer");
    QVERIFY2(!group->panelMenuEnabledForTest(QStringLiteral("Copy SVG")),
             "Copy SVG remains an unimplemented placeholder");
    QVERIFY(group->panelMenuToolTipForTest(QStringLiteral("Copy SVG"))
                .contains(QStringLiteral("not implemented yet")));
    menu->close();

    view->add_layer(-1);
    panel->refresh();
    const QString plain = pictura::layers_api::rowAt(*view, 0).path;
    panel->selectPaths({plain}, plain);
    registry->refresh();
    menu->popup(QPoint(0, 0));
    QCoreApplication::processEvents();
    QVERIFY2(group->panelMenuEnabledForTest(QStringLiteral("Convert to Smart Object")),
             "a plain layer enables Convert to Smart Object");
    QVERIFY2(!group->panelMenuEnabledForTest(QStringLiteral("Edit Contents")),
             "a plain layer disables Edit Contents");
    menu->close();
}

QString SmartObjectActionsTest::makeStackLayer(pictura::LayersPanel* panel,
                                                  const QString& dir)
{
    if (!window_->newDocument(QStringLiteral("StackSource"), 16, 16, QStringLiteral("rgb"), 8,
                              QStringLiteral("white"))) {
        return QString();
    }
    pictura::PictureView* source = window_->activeView();
    if (!source) {
        return QString();
    }
    source->add_layer(-1);
    const QString file = dir + QStringLiteral("/source.psd");
    if (!source->save(file)) {
        return QString();
    }
    if (!window_->newDocument(QStringLiteral("StackHost"), 16, 16, QStringLiteral("rgb"), 8,
                              QStringLiteral("white"))) {
        return QString();
    }
    pictura::PictureView* host = window_->activeView();
    if (!host) {
        return QString();
    }
    const QString path = host->place_smart_object(file);
    if (path.isEmpty()) {
        return QString();
    }
    panel->refresh();
    panel->selectPaths({path}, path);
    window_->registry()->refresh();
    return path;
}

void SmartObjectActionsTest::stackModeMenuRows()
{
    pictura::CommandRegistry* registry = window_->registry();
    QVERIFY(registry != nullptr);
    QStringList labels;
    for (const pictura::CommandInfo& info : registry->describe()) {
        if (info.path.size() == 4 && info.path.at(2) == QStringLiteral("Stack Mode")) {
            labels << info.label;
        }
    }
    if (labels.isEmpty()) {
        QSKIP("Stack Mode is an Extended-only surface");
    }
    const QStringList expected = {
        QStringLiteral("None"),       QStringLiteral("Entropy"),
        QStringLiteral("Kurtosis"),   QStringLiteral("Maximum"),
        QStringLiteral("Mean"),       QStringLiteral("Median"),
        QStringLiteral("Minimum"),    QStringLiteral("Range"),
        QStringLiteral("Skewness"),   QStringLiteral("Standard Deviation"),
        QStringLiteral("Summation"),  QStringLiteral("Variance"),
    };
    QCOMPARE(labels, expected);
    for (const char* command : {
             pictura::command_ids::LayerSmartObjectsStackModeNone,
             pictura::command_ids::LayerSmartObjectsStackModeEntropy,
             pictura::command_ids::LayerSmartObjectsStackModeKurtosis,
             pictura::command_ids::LayerSmartObjectsStackModeMaximum,
             pictura::command_ids::LayerSmartObjectsStackModeMean,
             pictura::command_ids::LayerSmartObjectsStackModeMedian,
             pictura::command_ids::LayerSmartObjectsStackModeMinimum,
             pictura::command_ids::LayerSmartObjectsStackModeRange,
             pictura::command_ids::LayerSmartObjectsStackModeSkewness,
             pictura::command_ids::LayerSmartObjectsStackModeStandardDeviation,
             pictura::command_ids::LayerSmartObjectsStackModeSummation,
             pictura::command_ids::LayerSmartObjectsStackModeVariance,
         }) {
        QAction* action = registry->action(id(command));
        QVERIFY2(action != nullptr, command);
        QVERIFY2(action->isCheckable(), command);
    }
}

void SmartObjectActionsTest::stackModeStateFollowsTheLayer()
{
    if (!window_->registry()->action(
            id(pictura::command_ids::LayerSmartObjectsStackModeNone))) {
        QSKIP("Stack Mode is an Extended-only surface");
    }
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    auto* panel = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    pictura::CommandRegistry* registry = window_->registry();
    QVERIFY(panel && registry);
    const QString path = makeStackLayer(panel, dir.path());
    QVERIFY2(!path.isEmpty(), "stack layer prepared");
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view);

    auto* median = registry->action(id(pictura::command_ids::LayerSmartObjectsStackModeMedian));
    auto* none = registry->action(id(pictura::command_ids::LayerSmartObjectsStackModeNone));
    auto* maximum = registry->action(id(pictura::command_ids::LayerSmartObjectsStackModeMaximum));
    QVERIFY(median && none && maximum);
    QVERIFY2(median->isEnabled(), "an eligible object enables Median");
    QVERIFY2(!none->isEnabled(), "None needs an active mode");
    QVERIFY2(!median->isChecked(), "no mode is checked initially");
    QVERIFY2(none->isChecked(), "None is checked when no mode is active");

    QVERIFY(registry->dispatch(id(pictura::command_ids::LayerSmartObjectsStackModeMedian)));
    registry->refresh();
    QVERIFY2(median->isChecked(), "Median is checked");
    QVERIFY2(none->isEnabled(), "None clears an active mode");
    QVERIFY2(!median->isEnabled(), "the active mode is not re-applied");
    QVERIFY2(maximum->isEnabled(), "another mode stays enabled");
    QCOMPARE(pictura::layer_smart_object_stack_mode(*view, path), 4);

    QVERIFY(registry->dispatch(id(pictura::command_ids::LayerSmartObjectsStackModeNone)));
    registry->refresh();
    QCOMPARE(pictura::layer_smart_object_stack_mode(*view, path), 0);
    QVERIFY2(!median->isChecked(), "the mode is cleared");
    QVERIFY2(none->isChecked(), "None is checked again");
}

void SmartObjectActionsTest::stackModeRecordsOneState()
{
    if (!window_->registry()->action(
            id(pictura::command_ids::LayerSmartObjectsStackModeNone))) {
        QSKIP("Stack Mode is an Extended-only surface");
    }
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    auto* panel = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(panel != nullptr);
    const QString path = makeStackLayer(panel, dir.path());
    QVERIFY2(!path.isEmpty(), "stack layer prepared");
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view != nullptr);

    const int before = view->history_count();
    QVERIFY(window_->registry()->dispatch(
        id(pictura::command_ids::LayerSmartObjectsStackModeMedian)));
    QCOMPARE(view->history_count(), before + 1);
    QCOMPARE(view->history_label(before), QStringLiteral("Stack Mode: Median"));
}

void SmartObjectActionsTest::stackModeRefusalRecordsNothing()
{
    if (!window_->registry()->action(
            id(pictura::command_ids::LayerSmartObjectsStackModeNone))) {
        QSKIP("Stack Mode is an Extended-only surface");
    }
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    auto* panel = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(panel != nullptr);
    const QString path = makeStackLayer(panel, dir.path());
    QVERIFY2(!path.isEmpty(), "stack layer prepared");
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view != nullptr);

    const int before = view->history_count();
    QVERIFY(window_->registry()->dispatch(
        id(pictura::command_ids::LayerSmartObjectsStackModeMedian)));
    QCOMPARE(view->history_count(), before + 1);

    // Re-selecting the active mode records nothing.
    window_->registry()->dispatch(id(pictura::command_ids::LayerSmartObjectsStackModeMedian));
    QCOMPARE(view->history_count(), before + 1);
    QCOMPARE(pictura::layer_smart_object_stack_mode(*view, path), 4);

    // A plain layer refuses without a state.
    view->add_layer(-1);
    panel->refresh();
    const QString plain = pictura::layers_api::rowAt(*view, 0).path;
    panel->selectPaths({plain}, plain);
    window_->registry()->refresh();
    QVERIFY2(!window_->registry()
                  ->action(id(pictura::command_ids::LayerSmartObjectsStackModeMedian))
                  ->isEnabled(),
             "a plain layer disables the mode");
    const int afterPlain = view->history_count();
    window_->registry()->dispatch(id(pictura::command_ids::LayerSmartObjectsStackModeMedian));
    QCOMPARE(view->history_count(), afterPlain);
    QCOMPARE(pictura::layer_smart_object_stack_mode(*view, plain), 0);
}

PICTURA_QT_TEST_MAIN(SmartObjectActionsTest)
#include "tst_smart_object_actions.moc"
