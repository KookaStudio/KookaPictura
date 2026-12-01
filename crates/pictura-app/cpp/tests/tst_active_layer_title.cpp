#include <QtTest/QtTest>
#include <QtCore/QCoreApplication>
#include <QtCore/QItemSelectionModel>
#include <QtGui/QAction>
#include <QtWidgets/QTreeView>
#include <QtWidgets/QTabBar>

#include "api/layers_bridge.h"
#include "command_ids.h"
#include "commands.h"
#include "document_float_window.h"
#include "document_tile_host.h"
#include "frame.h"
#include "panels/layers_panel.h"
#include "qt_test_support.h"

#include <memory>

using namespace pictura;

class ActiveLayerTitleTest : public QObject {
    Q_OBJECT
private slots:
    void init();
    void cleanup();
    void selectionChanges();
    void rename();
    void documentSwitch();
    void noActiveLayer();
    void proof();
    void multipleSelection();
    void documentWindows();
    void undoRedo();
private:
    bool newDoc(const QString& name);
    void select(const QStringList& paths, const QString& anchor);
    test::ScopedStateHome stateHome_;
    std::unique_ptr<PicturaMainWindow> window_;
    PictureView* view_ = nullptr;
    LayersPanel* panel_ = nullptr;
};

void ActiveLayerTitleTest::init()
{
    QVERIFY(stateHome_.isValid());
    window_ = test::makeMainWindow();
    QVERIFY(window_);
}

void ActiveLayerTitleTest::cleanup()
{
    while (window_ && window_->activeDocumentIndex() >= 0) {
        window_->closeActiveDocument(false);
    }
    window_.reset();
}

bool ActiveLayerTitleTest::newDoc(const QString& name)
{
    if (!window_->newDocument(name, 16, 16, QStringLiteral("rgb"), 8,
                              QStringLiteral("transparent"))) return false;
    view_ = window_->activeView();
    panel_ = window_->findChild<LayersPanel*>(QStringLiteral("layersPanel"));
    if (!view_ || !panel_) return false;
    if (view_->add_layer_in(QString()).isEmpty()) return false;
    if (!view_->set_layer_name_path(QStringLiteral("0"), QStringLiteral("First"))) return false;
    if (!view_->set_layer_name_path(QStringLiteral("1"), QStringLiteral("Second"))) return false;
    panel_->refresh();
    QCoreApplication::processEvents();
    return true;
}

void ActiveLayerTitleTest::select(const QStringList& paths, const QString& anchor)
{
    panel_->selectPaths(paths, anchor);
    QCoreApplication::processEvents();
}

void ActiveLayerTitleTest::selectionChanges()
{
    QVERIFY(newDoc(QStringLiteral("One")));
    select({QStringLiteral("0")}, QStringLiteral("0"));
    QVERIFY(window_->windowTitle().contains(QStringLiteral("First")));
    select({QStringLiteral("1")}, QStringLiteral("1"));
    QVERIFY(window_->windowTitle().contains(QStringLiteral("Second")));
    QVERIFY(!window_->windowTitle().contains(QStringLiteral("First")));
    const QString group = view_->add_group_in(QString());
    QVERIFY(!group.isEmpty());
    QVERIFY(view_->set_layer_name_path(group, QStringLiteral("Group")));
    const QString child = view_->add_layer_in(group);
    QVERIFY(!child.isEmpty());
    QVERIFY(view_->set_layer_name_path(child, QStringLiteral("Nested")));
    panel_->refresh();
    select({group}, group);
    QVERIFY(window_->windowTitle().contains(QStringLiteral("Group")));
    select({child}, child);
    QVERIFY(window_->windowTitle().contains(QStringLiteral("Nested")));
}

void ActiveLayerTitleTest::rename()
{
    QVERIFY(newDoc(QStringLiteral("One")));
    select({QStringLiteral("0")}, QStringLiteral("0"));
    QVERIFY(view_->set_layer_name_path(QStringLiteral("0"), QStringLiteral("Renamed")));
    QTRY_VERIFY(window_->windowTitle().contains(QStringLiteral("Renamed")));
}

void ActiveLayerTitleTest::documentSwitch()
{
    QVERIFY(newDoc(QStringLiteral("One")));
    select({QStringLiteral("0")}, QStringLiteral("0"));
    QVERIFY(newDoc(QStringLiteral("Two")));
    select({QStringLiteral("1")}, QStringLiteral("1"));
    const QString firstName = window_->documentName(0);
    const QString secondName = window_->documentName(1);
    QVERIFY(firstName != secondName);
    window_->setActiveDocumentIndex(0);
    QTRY_VERIFY(window_->windowTitle().contains(firstName));
    QVERIFY(window_->windowTitle().contains(QStringLiteral("First")));
    window_->setActiveDocumentIndex(1);
    QTRY_VERIFY(window_->windowTitle().contains(secondName));
    QVERIFY(window_->windowTitle().contains(QStringLiteral("Second")));
}

void ActiveLayerTitleTest::noActiveLayer()
{
    QVERIFY(newDoc(QStringLiteral("One")));
    select({}, {});
    QVERIFY(!window_->windowTitle().contains(QStringLiteral("First")));
    QVERIFY(!window_->windowTitle().contains(QStringLiteral("Second")));
    window_->closeActiveDocument(false);
    QVERIFY(!window_->windowTitle().contains(QStringLiteral("First")));
}

void ActiveLayerTitleTest::proof()
{
    QVERIFY(newDoc(QStringLiteral("One")));
    select({QStringLiteral("0")}, QStringLiteral("0"));
    auto* setup = window_->registry()->action(command_ids::ViewProofSetupWorkingGray);
    auto* colors = window_->registry()->action(command_ids::ViewProofColors);
    QVERIFY(setup && colors);
    setup->trigger();
    if (!colors->isChecked()) colors->trigger();
    QVERIFY(window_->windowTitle().contains(QStringLiteral("First")));
    QVERIFY(window_->windowTitle().contains(QStringLiteral("Working Gray")));
}

void ActiveLayerTitleTest::multipleSelection()
{
    QVERIFY(newDoc(QStringLiteral("One")));
    select({QStringLiteral("0"), QStringLiteral("1")}, QStringLiteral("1"));
    QVERIFY(window_->windowTitle().contains(QStringLiteral("Second")));
    auto* tree = panel_->findChild<QTreeView*>();
    QVERIFY(tree && tree->selectionModel());
    const auto selected = tree->selectionModel()->selectedRows();
    QCOMPARE(selected.size(), 2);
    for (const QModelIndex& index : selected) {
        if (index.data().toString() == QStringLiteral("First")) {
            tree->selectionModel()->setCurrentIndex(index, QItemSelectionModel::NoUpdate);
            QTRY_VERIFY(window_->windowTitle().contains(QStringLiteral("First")));
            QCOMPARE(tree->selectionModel()->selectedRows().size(), 2);
            return;
        }
    }
    QFAIL("First selected row not found");
}

void ActiveLayerTitleTest::documentWindows()
{
    QVERIFY(newDoc(QStringLiteral("One")));
    select({QStringLiteral("0")}, QStringLiteral("0"));
    PictureView* first = view_;
    QVERIFY(newDoc(QStringLiteral("Two")));
    select({QStringLiteral("1")}, QStringLiteral("1"));
    auto* tabs = window_->findChild<QTabBar*>(QStringLiteral("documentTabBar"));
    QVERIFY(tabs);
    QVERIFY(!tabs->tabText(0).contains(QStringLiteral("First")));
    QVERIFY(window_->floatDocumentForTest(0));
    auto* floating = window_->floatWindowForTest(0);
    QVERIFY(floating);
    QVERIFY(floating->headerText().contains(QStringLiteral("First")));
    window_->setActiveDocumentIndex(1);
    QCOMPARE(window_->activeDocumentIndex(), 1);
    const QString activeTitle = window_->windowTitle();
    QVERIFY(first->set_layer_name_path(QStringLiteral("0"), QStringLiteral("Inactive")));
    QTRY_VERIFY(floating->headerText().contains(QStringLiteral("Inactive")));
    QCOMPARE(window_->windowTitle(), activeTitle);
    window_->setActiveDocumentIndex(0);
    select({QStringLiteral("1")}, QStringLiteral("1"));
    QTRY_VERIFY(floating->headerText().contains(QStringLiteral("Second")));
    window_->setActiveDocumentIndex(1);
    QVERIFY(window_->registry()->dispatch(QStringLiteral("window.arrange.tile")));
    QCoreApplication::processEvents();
    auto* pane = window_->tilePaneForTest(1);
    QVERIFY(pane);
    QVERIFY(pane->headerText().contains(QStringLiteral("Second")));
    select({QStringLiteral("0")}, QStringLiteral("0"));
    QTRY_VERIFY(pane->headerText().contains(QStringLiteral("First")));
}

void ActiveLayerTitleTest::undoRedo()
{
    QVERIFY(newDoc(QStringLiteral("One")));
    select({QStringLiteral("0")}, QStringLiteral("0"));
    QVERIFY(view_->set_layer_name_path(QStringLiteral("0"), QStringLiteral("Renamed")));
    QVERIFY(view_->undo());
    QTRY_VERIFY(window_->windowTitle().contains(QStringLiteral("First")));
    QVERIFY(view_->redo());
    QTRY_VERIFY(window_->windowTitle().contains(QStringLiteral("Renamed")));
    select({QStringLiteral("1")}, QStringLiteral("1"));
    QCOMPARE(view_->delete_layers({QStringLiteral("1")}), 1);
    QTRY_VERIFY(window_->windowTitle().contains(QStringLiteral("Renamed")));
    QVERIFY(view_->undo());
    QTRY_VERIFY(window_->windowTitle().contains(QStringLiteral("Second")));
    QVERIFY(view_->redo());
    QTRY_VERIFY(window_->windowTitle().contains(QStringLiteral("Renamed")));
}

PICTURA_QT_TEST_MAIN(ActiveLayerTitleTest)
#include "tst_active_layer_title.moc"
