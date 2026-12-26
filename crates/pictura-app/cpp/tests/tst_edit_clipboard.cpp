#include <QtTest/QtTest>
#include "api/history_api.h"
#include "api/layers_api.h"

#include <QtGui/QClipboard>
#include <QtGui/QGuiApplication>
#include <QtGui/QImage>

#include "commands.h"
#include "frame.h"
#include "panels/history_panel.h"

#include "api/transform_api.h"

#include "api/document_bridge.h"
#include "api/engine_bridge.h"
#include "session.h"

#include "qt_test_support.h"

class EditClipboardTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void editClipboard();
    void purgeCommands();

private:
    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void EditClipboardTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    auto* history = window_->findChild<pictura::HistoryPanel*>(QStringLiteral("historyPanel"));
    QVERIFY(history);
    history->setOptionsForTest(false, false, false, false, false);
}

void EditClipboardTest::editClipboard()
{
    pictura::PicturaMainWindow& frame = *window_;
    const bool created = frame.newDocument(QStringLiteral("ClipboardCtl"), 8, 8,
                                           QStringLiteral("rgb"), 8, QStringLiteral("white"));
    pictura::PictureView* view = frame.activeView();
    QVERIFY2(created && view, "clipboard fixture");
    const int doc = frame.activeDocumentIndex();
    pictura::CommandRegistry* registry = frame.registry();
    QClipboard* system = QGuiApplication::clipboard();
    const auto enabled = [registry](const char* id) {
        registry->refresh();
        QAction* action = registry->action(QString::fromLatin1(id));
        return action && action->isEnabled();
    };
    const auto step = [view, registry](const char* id, const char* label) {
        const int base = view->history_count();
        registry->dispatch(QString::fromLatin1(id));
        if (!label) {
            return view->history_count() == base;
        }
        return view->history_count() == base + 1
            && view->history_label(base) == QString::fromLatin1(label);
    };
    const auto hasMask = [view]() {
        for (int row = 0; row < pictura::layers_api::rowCount(*view); ++row) {
            if (pictura::layers_api::rowAt(*view, row).hasMask) {
                return true;
            }
        }
        return false;
    };

    system->clear();
    pictura::clipboard_purge();
    const bool pasteOffEmpty = !enabled(pictura::command_ids::EditPaste);
    const quint32 white = view->sample_argb(0, 0);
    const QString path = view->add_solid_fill(0xff2244aau);
    const bool raster = view->rasterize_fill_content(path);
    frame.selectLayerPath(path);
    const quint32 fill = view->sample_argb(3, 3);
    view->select_rect(2, 2, 3, 3, QStringLiteral("new"), 0.0);

    const bool copied = step(pictura::command_ids::EditCopy, nullptr) && pictura::clipboard_has_contents()
        && system->image().size() == QSize(3, 3);
    const bool cut = step(pictura::command_ids::EditCut, "Cut") && view->sample_argb(3, 3) == white
        && view->sample_argb(1, 1) == fill;
    const int layers = view->layer_count();
    const bool inPlace = step(pictura::command_ids::EditPasteInPlace, "Paste")
        && view->layer_count() == layers + 1 && view->sample_argb(3, 3) == fill
        && view->sample_argb(1, 1) == fill;
    // Every paste drops the marquee, so Paste Into needs a fresh selection.
    view->select_rect(2, 2, 3, 3, QStringLiteral("new"), 0.0);
    const bool into = step(pictura::command_ids::EditPasteInto, "Paste Into")
        && view->layer_count() == layers + 2 && hasMask() && !view->has_selection();

    frame.selectLayerPath(path);
    view->select_rect(0, 0, 2, 2, QStringLiteral("new"), 0.0);
    const bool clear = step(pictura::command_ids::EditClear, "Clear") && view->sample_argb(0, 1) == white
        && view->sample_argb(6, 0) == fill;
    // A plain paste keeps the copied rect and drops the marquee.
    const bool paste = step(pictura::command_ids::EditPaste, "Paste")
        && view->layer_count() == layers + 3
        && pictura::transform_api::layerRect(*view, view->active_layer_path()).toString()
            == QStringLiteral("2 2 5 5")
        && !view->has_selection() && view->has_deselected_selection();

    // Another application's image replaces our copy and pastes in place at the
    // canvas origin.
    QImage foreign(2, 2, QImage::Format_ARGB32);
    foreign.fill(0xff00ff00u);
    system->setImage(foreign);
    const bool imported = step(pictura::command_ids::EditPasteInPlace, "Paste")
        && view->layer_count() == layers + 4 && view->sample_argb(0, 0) == 0xff00ff00u;

    // Purge drops our copy and our own export from the system clipboard.
    const bool merged = step(pictura::command_ids::EditCopyMerged, nullptr)
        && system->image().pixel(0, 0) == 0xff00ff00u;
    const bool purged = step(pictura::command_ids::EditPurgeClipboard, nullptr)
        && !pictura::clipboard_has_contents() && system->image().isNull()
        && !enabled(pictura::command_ids::EditPaste);

    QVERIFY2(raster, "rasterize fill content");
    QVERIFY2(pasteOffEmpty, "paste disabled on empty clipboard");
    QVERIFY2(copied, "copy");
    QVERIFY2(cut, "cut");
    QVERIFY2(inPlace, "paste in place");
    QVERIFY2(into, "paste into");
    QVERIFY2(clear, "clear");
    QVERIFY2(paste, "paste");
    QVERIFY2(imported, "import foreign image");
    QVERIFY2(merged, "copy merged");
    QVERIFY2(purged, "purge clipboard");
    frame.closeDocument(doc, false);
}

void EditClipboardTest::purgeCommands()
{
    pictura::PicturaMainWindow& frame = *window_;
    const bool created = frame.newDocument(QStringLiteral("PurgeCtl"), 8, 8,
                                           QStringLiteral("rgb"), 8, QStringLiteral("white"));
    pictura::PictureView* view = frame.activeView();
    QVERIFY2(created && view, "purge fixture");
    const int doc = frame.activeDocumentIndex();
    pictura::CommandRegistry* registry = frame.registry();
    const auto dispatch = [registry](const char* id) {
        registry->refresh();
        QVERIFY(registry->dispatch(QString::fromLatin1(id)));
    };

    QVERIFY(view->history_add_snapshot(QStringLiteral("First")));
    QVERIFY(!view->add_solid_fill(0xff2244aau).isEmpty());
    QVERIFY(view->can_undo());
    dispatch(pictura::command_ids::EditPurgeUndo);
    QCOMPARE(view->history_count(), 1);
    QVERIFY(!view->can_undo());
    QCOMPARE(pictura::history_snapshot_count(*view), 1);

    QVERIFY(frame.newDocument(QStringLiteral("Other"), 8, 8, QStringLiteral("rgb"), 8,
                              QStringLiteral("white")));
    auto* other = frame.activeView();
    QVERIFY(other && other != view);
    const int otherDoc = frame.activeDocumentIndex();
    QVERIFY(other->history_add_snapshot(QStringLiteral("Second")));
    QClipboard* system = QGuiApplication::clipboard();

    for (const char* command : {pictura::command_ids::EditPurgeHistories,
                                pictura::command_ids::EditPurgeAll}) {
        for (auto* target : {view, other}) {
            QVERIFY(!target->add_solid_fill(0xff336699u).isEmpty());
            QVERIFY(!target->add_solid_fill(0xffaa4422u).isEmpty());
            QVERIFY(pictura::history_api::undo(*target));
            QVERIFY(target->can_undo());
            QVERIFY(target->can_redo());
        }
        const auto firstPixel = view->sample_argb(0, 0);
        const auto secondPixel = other->sample_argb(0, 0);
        dispatch(pictura::command_ids::EditCopyMerged);
        QVERIFY(pictura::clipboard_has_contents());
        const QImage exported = system->image();
        QVERIFY(!exported.isNull());

        dispatch(command);
        QCOMPARE(frame.activeView(), other);
        for (auto* target : {view, other}) {
            QCOMPARE(target->history_count(), 1);
            QVERIFY(!target->can_undo());
            QVERIFY(!target->can_redo());
            QCOMPARE(pictura::history_snapshot_count(*target), 1);
        }
        QCOMPARE(pictura::history_snapshot_label(*view, 0), QStringLiteral("First"));
        QCOMPARE(pictura::history_snapshot_label(*other, 0), QStringLiteral("Second"));
        QCOMPARE(view->sample_argb(0, 0), firstPixel);
        QCOMPARE(other->sample_argb(0, 0), secondPixel);
        if (command == pictura::command_ids::EditPurgeHistories) {
            QVERIFY(pictura::clipboard_has_contents());
            QCOMPARE(system->image(), exported);
        } else {
            QVERIFY(!pictura::clipboard_has_contents());
            QVERIFY(system->image().isNull());
        }
    }
    for (auto* target : {view, other}) {
        QVERIFY(pictura::history_api::restoreSnapshot(*target, 0));
        QCOMPARE(target->sample_argb(0, 0), 0xffffffffu);
    }
    dispatch(pictura::command_ids::EditCopyMerged);
    QVERIFY(pictura::clipboard_has_contents());
    QImage foreign(2, 2, QImage::Format_ARGB32);
    foreign.fill(0xff00ff00u);
    system->setImage(foreign);
    dispatch(pictura::command_ids::EditPurgeAll);
    QVERIFY(!pictura::clipboard_has_contents());
    QCOMPARE(system->image(), foreign);
    frame.closeDocument(otherDoc, false);
    frame.closeDocument(doc, false);
}

PICTURA_QT_TEST_MAIN(EditClipboardTest)
#include "tst_edit_clipboard.moc"
