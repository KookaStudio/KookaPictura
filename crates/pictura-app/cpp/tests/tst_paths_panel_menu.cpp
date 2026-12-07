// The Paths panel's Make Work Path, Clipping Path, panel menu and Panel Options
// (#521).

#include <QtTest/QtTest>

#include "panels/panel_group.h"
#include "panels/paths_panel.h"
#include "selftest_paint_fixture.h"
#include "session.h"

#include "api/layers_bridge.h"

#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMenu>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QToolButton>

#include <functional>

#include "qt_test_support.h"

namespace {

using paint_fixture::Fixture;

void square(pictura::PictureView& v, double l, double t, double r, double b)
{
    for (const QPointF& p : {QPointF(l, t), QPointF(r, t), QPointF(r, b), QPointF(l, b)}) {
        pictura::path_append_corner(v, p.x(), p.y(), false);
        pictura::path_commit_anchor(v);
    }
    pictura::path_close(v);
}

QStringList rowNames(QListWidget* list)
{
    QStringList names;
    for (int i = 0; i < list->count(); ++i) {
        names << list->item(i)->text();
    }
    return names;
}

// Runs `drive` on the dialog named `name` once `open` shows it; false when it
// never appeared. A dialog `drive` leaves open is rejected.
bool withDialog(const QString& name, const std::function<void()>& open,
                const std::function<void(QDialog*)>& drive)
{
    bool driven = false;
    QTimer poll;
    poll.setInterval(10);
    QObject::connect(&poll, &QTimer::timeout, [&]() {
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            auto* dialog = qobject_cast<QDialog*>(widget);
            if (!driven && dialog && dialog->isVisible() && dialog->objectName() == name) {
                driven = true;
                poll.stop();
                drive(dialog);
                if (dialog->isVisible()) {
                    dialog->reject();
                }
                return;
            }
        }
    });
    poll.start();
    open();
    poll.stop();
    return driven;
}

void clickOk(QDialog* dialog)
{
    dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
}

QString menuText(const char* utf8) { return QString::fromUtf8(utf8); }

QImage whiteSeed()
{
    QImage seed(100, 100, QImage::Format_RGB32);
    seed.fill(Qt::white);
    return seed;
}

// A standalone panel on `v`, so its tolerance and rows start fresh.
struct Standalone {
    explicit Standalone(pictura::PictureView& v) { panel.setView(&v); }
    pictura::PathsPanel panel;
};

} // namespace

class PathsPanelMenuTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void makeWorkPathButton();
    void makeWorkPathUndo();
    void makeWorkPathNeedsSelection();
    void makeWorkPathDialog();
    void menuFollowsPanelState();
    void menuNewPathAsksForName();
    void nameDialogAcceptsReturn();
    void thumbnailSizes();
    void thumbnailSizePersists();
    void clippingPathDesignates();
    void clippingPathFlatnessRange();
    void clippingPathFollowsRenameAndDelete();

private:
    pictura::PathsPanel* panel() const
    {
        return window_->findChild<pictura::PathsPanel*>(QStringLiteral("pathsPanel"));
    }
    pictura::PanelGroup* pathsGroup() const
    {
        for (auto* group : window_->findChildren<pictura::PanelGroup*>()) {
            if (group->containsPanel(QStringLiteral("pathsPanel"))) {
                return group;
            }
        }
        return nullptr;
    }

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void PathsPanelMenuTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    QVERIFY(panel());
}

void PathsPanelMenuTest::cleanup()
{
    pictura::SessionState state = pictura::loadSession();
    state.pathsThumbSize = 2;
    pictura::saveSession(state);
}

// mwp_command
void PathsPanelMenuTest::makeWorkPathButton()
{
    Fixture f(*window_, whiteSeed(), QStringLiteral("pictura_mwp_button_seed"));
    QVERIFY2(f.ok(), "fixture");
    pictura::PictureView& v = *f.view;
    Standalone s(v);
    v.select_rect(10, 20, 50, 30, QStringLiteral("new"), 0.0);
    s.panel.refresh();
    QToolButton* button = s.panel.makeWorkPathButtonForTest();
    QVERIFY(button->isEnabled());
    button->click();
    QCOMPARE(rowNames(s.panel.listForTest()), QStringList{QStringLiteral("Work Path")});
    QCOMPARE(pictura::paths_active(v), -1);
    QVERIFY(!v.has_selection());
    QCOMPARE(v.history_label(v.history_index()), QStringLiteral("Make Work Path"));
    QCOMPARE(pictura::path_subpath_count(v), 1);
    QCOMPARE(pictura::path_point_count(v, 0), 4);
}

// mwp_undo
void PathsPanelMenuTest::makeWorkPathUndo()
{
    Fixture f(*window_, whiteSeed(), QStringLiteral("pictura_mwp_undo_seed"));
    QVERIFY2(f.ok(), "fixture");
    pictura::PictureView& v = *f.view;
    Standalone s(v);
    square(v, 60, 60, 90, 90);
    const ::rust::Vec<double> before = pictura::paths_outline(v, -1);
    v.select_rect(10, 10, 30, 30, QStringLiteral("new"), 0.0);
    QVERIFY(s.panel.makeWorkPath(2.0));
    QVERIFY(!v.has_selection());
    QVERIFY(v.undo());
    QVERIFY(v.has_selection());
    const ::rust::Vec<double> after = pictura::paths_outline(v, -1);
    QVERIFY(std::equal(before.begin(), before.end(), after.begin(), after.end()));
}

// mwp_no_selection
void PathsPanelMenuTest::makeWorkPathNeedsSelection()
{
    Fixture f(*window_, whiteSeed(), QStringLiteral("pictura_mwp_none_seed"));
    QVERIFY2(f.ok(), "fixture");
    pictura::PictureView& v = *f.view;
    Standalone s(v);
    QVERIFY(!v.has_selection());
    s.panel.refresh();
    QVERIFY(!s.panel.makeWorkPathButtonForTest()->isEnabled());
    const int index = v.history_index();
    QVERIFY(!s.panel.makeWorkPath(2.0));
    QCOMPARE(v.history_index(), index);
}

// mwp_dialog
void PathsPanelMenuTest::makeWorkPathDialog()
{
    Fixture f(*window_, whiteSeed(), QStringLiteral("pictura_mwp_dialog_seed"));
    QVERIFY2(f.ok(), "fixture");
    pictura::PictureView& v = *f.view;
    Standalone s(v);
    v.select_rect(10, 10, 40, 40, QStringLiteral("new"), 0.0);
    double shown = -1.0;
    QVERIFY(withDialog(QStringLiteral("makeWorkPathDialog"),
                       [&]() { s.panel.openMakeWorkPathDialog(); },
                       [&](QDialog* d) {
                           auto* spin =
                               d->findChild<QDoubleSpinBox*>(QStringLiteral("workPathTolerance"));
                           shown = spin->value();
                           spin->setValue(6.5);
                           clickOk(d);
                       }));
    QCOMPARE(shown, 2.0);
    QVERIFY(pictura::paths_has_work_path(v));
    QCOMPARE(s.panel.workPathTolerance(), 6.5);

    v.select_rect(10, 10, 40, 40, QStringLiteral("new"), 0.0);
    QVERIFY(withDialog(QStringLiteral("makeWorkPathDialog"),
                       [&]() { s.panel.openMakeWorkPathDialog(); },
                       [&](QDialog* d) {
                           shown = d->findChild<QDoubleSpinBox*>(
                                        QStringLiteral("workPathTolerance"))
                                       ->value();
                       }));
    QCOMPARE(shown, 6.5);
}

// menu_states, clip_disabled
void PathsPanelMenuTest::menuFollowsPanelState()
{
    Fixture f(*window_, whiteSeed(), QStringLiteral("pictura_paths_menu_seed"));
    QVERIFY2(f.ok(), "fixture");
    pictura::PictureView& v = *f.view;
    square(v, 10, 10, 50, 50);
    v.select_rect(60, 60, 20, 20, QStringLiteral("new"), 0.0);
    pictura::PathsPanel* p = panel();
    p->refresh();
    p->listForTest()->setCurrentRow(0);
    QCOMPARE(rowNames(p->listForTest()), QStringList{QStringLiteral("Work Path")});

    pictura::PanelGroup* group = pathsGroup();
    QVERIFY(group);
    QVERIFY(group->setCurrentPanel(QStringLiteral("pathsPanel")));
    QMenu* menu = group->headerMenuButtonForTest()->menu();
    QVERIFY(menu);
    emit menu->aboutToShow();
    for (const char* on : {"Save Path…", "Delete Path", "Make Work Path…", "Make Selection…",
                           "Fill Path…", "Stroke Path…", "New Path…", "Panel Options…"}) {
        QVERIFY2(group->panelMenuEnabledForTest(menuText(on)), on);
    }
    for (const char* off : {"Duplicate Path…", "Clipping Path…", "Fill Subpath…"}) {
        QVERIFY2(!group->panelMenuEnabledForTest(menuText(off)), off);
    }

    // A saved path enables Clipping Path; without a selection Make Work Path
    // is off again.
    QVERIFY(p->saveWorkPath(QStringLiteral("Outline")));
    v.deselect();
    p->refresh();
    emit menu->aboutToShow();
    QVERIFY(group->panelMenuEnabledForTest(menuText("Clipping Path…")));
    QVERIFY(group->panelMenuEnabledForTest(menuText("Duplicate Path…")));
    QVERIFY(!group->panelMenuEnabledForTest(menuText("Make Work Path…")));
    QVERIFY(!group->panelMenuEnabledForTest(menuText("Save Path…")));
}

// menu_new_path
void PathsPanelMenuTest::menuNewPathAsksForName()
{
    Fixture f(*window_, whiteSeed(), QStringLiteral("pictura_paths_menu_new_seed"));
    QVERIFY2(f.ok(), "fixture");
    pictura::PictureView& v = *f.view;
    pictura::PathsPanel* p = panel();
    p->refresh();
    pictura::PanelGroup* group = pathsGroup();
    QVERIFY(group);
    QVERIFY(group->setCurrentPanel(QStringLiteral("pathsPanel")));
    QMenu* menu = group->headerMenuButtonForTest()->menu();
    emit menu->aboutToShow();
    QString offered;
    QVERIFY(withDialog(QStringLiteral("newPathDialog"),
                       [&]() { QVERIFY(group->triggerPanelMenuForTest(menuText("New Path…"))); },
                       [&](QDialog* d) {
                           auto* name = d->findChild<QLineEdit*>(QStringLiteral("pathName"));
                           offered = name->text();
                           name->setText(QStringLiteral("Outline"));
                           clickOk(d);
                       }));
    QCOMPARE(offered, QStringLiteral("Path 1"));
    QCOMPARE(rowNames(p->listForTest()), QStringList{QStringLiteral("Outline")});
    QCOMPARE(pictura::paths_active(v), 0);
}

// menu_new_path from the keyboard: the app's value-input rule makes the first
// Return commit the name field and leave it; the second reaches OK.
void PathsPanelMenuTest::nameDialogAcceptsReturn()
{
    Fixture f(*window_, whiteSeed(), QStringLiteral("pictura_paths_name_return_seed"));
    QVERIFY2(f.ok(), "fixture");
    pictura::PictureView& v = *f.view;
    Standalone s(v);
    bool keptOpen = false;
    bool closed = false;
    QVERIFY(withDialog(QStringLiteral("newPathDialog"), [&]() { s.panel.openNewPathDialog(); },
                       [&](QDialog* d) {
                           d->activateWindow();
                           QVERIFY(QTest::qWaitForWindowActive(d));
                           auto* name = d->findChild<QLineEdit*>(QStringLiteral("pathName"));
                           QTRY_VERIFY(name->hasFocus());
                           QTest::keyClick(name, Qt::Key_A, Qt::ControlModifier);
                           QTest::keyClicks(name, QStringLiteral("Typed"));
                           QTest::keyClick(name, Qt::Key_Return);
                           keptOpen = d->isVisible() && !name->hasFocus();
                           QTest::keyClick(d, Qt::Key_Return);
                           closed = !d->isVisible();
                       }));
    QVERIFY(keptOpen);
    QVERIFY(closed);
    QCOMPARE(rowNames(s.panel.listForTest()), QStringList{QStringLiteral("Typed")});
}

// thumb_sizes
void PathsPanelMenuTest::thumbnailSizes()
{
    Fixture f(*window_, whiteSeed(), QStringLiteral("pictura_paths_thumbs_seed"));
    QVERIFY2(f.ok(), "fixture");
    pictura::PictureView& v = *f.view;
    Standalone s(v);
    square(v, 10, 10, 50, 50);
    s.panel.refresh();
    QListWidget* list = s.panel.listForTest();
    QVERIFY(!list->item(0)->icon().isNull());
    QCOMPARE(list->iconSize().height(), 32);
    const auto choose = [&](int index) {
        return withDialog(QStringLiteral("pathsPanelOptionsDialog"),
                          [&]() { s.panel.openPanelOptions(); },
                          [&](QDialog* d) {
                              d->findChild<QComboBox*>(QStringLiteral("pathsThumbnailSize"))
                                  ->setCurrentIndex(index);
                              clickOk(d);
                          });
    };
    QVERIFY(choose(0));
    QVERIFY(list->item(0)->icon().isNull());
    QVERIFY(s.panel.loadSelection());
    QVERIFY(choose(3));
    QVERIFY(!list->item(0)->icon().isNull());
    QCOMPARE(list->iconSize().height(), 48);
}

// thumb_persist
void PathsPanelMenuTest::thumbnailSizePersists()
{
    pictura::PathsPanel first;
    first.setThumbnailSizeIndex(1);
    QCOMPARE(pictura::loadSession().pathsThumbSize, 1);
    pictura::PathsPanel second;
    QCOMPARE(second.thumbnailSizeIndex(), 1);
    QCOMPARE(second.listForTest()->iconSize().height(), 16);
}

// clip_designate
void PathsPanelMenuTest::clippingPathDesignates()
{
    Fixture f(*window_, whiteSeed(), QStringLiteral("pictura_clip_designate_seed"));
    QVERIFY2(f.ok(), "fixture");
    pictura::PictureView& v = *f.view;
    Standalone s(v);
    square(v, 10, 10, 50, 50);
    QVERIFY(s.panel.saveWorkPath(QStringLiteral("Outline")));
    QVERIFY(withDialog(QStringLiteral("clippingPathDialog"),
                       [&]() { s.panel.openClippingPathDialog(); },
                       [&](QDialog* d) {
                           auto* choice =
                               d->findChild<QComboBox*>(QStringLiteral("clippingPathChoice"));
                           QCOMPARE(choice->itemText(0), QStringLiteral("None"));
                           choice->setCurrentIndex(choice->findText(QStringLiteral("Outline")));
                           d->findChild<QLineEdit*>(QStringLiteral("clippingFlatness"))
                               ->setText(QStringLiteral("8"));
                           clickOk(d);
                       }));
    QCOMPARE(pictura::paths_clipping_index(v), 0);
    QCOMPARE(pictura::paths_clipping_flatness(v), 8.0);
    QVERIFY(s.panel.listForTest()->item(0)->font().bold());
    QCOMPARE(v.history_label(v.history_index()), QStringLiteral("Clipping Path"));
    QVERIFY(!pictura::paths_set_clipping(v, 0, 8.0));
    QVERIFY(v.undo());
    s.panel.refresh();
    QCOMPARE(pictura::paths_clipping_index(v), -1);
    QVERIFY(!s.panel.listForTest()->item(0)->font().bold());
}

// clip_flatness_range
void PathsPanelMenuTest::clippingPathFlatnessRange()
{
    Fixture f(*window_, whiteSeed(), QStringLiteral("pictura_clip_range_seed"));
    QVERIFY2(f.ok(), "fixture");
    pictura::PictureView& v = *f.view;
    Standalone s(v);
    square(v, 10, 10, 50, 50);
    QVERIFY(s.panel.saveWorkPath(QStringLiteral("Outline")));
    bool refused = false;
    QVERIFY(withDialog(QStringLiteral("clippingPathDialog"),
                       [&]() { s.panel.openClippingPathDialog(); },
                       [&](QDialog* d) {
                           // The selected saved path is offered first.
                           auto* choice =
                               d->findChild<QComboBox*>(QStringLiteral("clippingPathChoice"));
                           QCOMPARE(choice->currentText(), QStringLiteral("Outline"));
                           auto* flatness =
                               d->findChild<QLineEdit*>(QStringLiteral("clippingFlatness"));
                           flatness->setText(QStringLiteral("0.1"));
                           clickOk(d);
                           refused = d->isVisible()
                                     && d->findChild<QLabel*>(
                                             QStringLiteral("clippingFlatnessError"))
                                            ->isVisibleTo(d);
                           flatness->clear();
                           clickOk(d);
                       }));
    QVERIFY(refused);
    QCOMPARE(pictura::paths_clipping_index(v), 0);
    QCOMPARE(pictura::paths_clipping_flatness(v), 0.0);
}

// clip_rename_delete
void PathsPanelMenuTest::clippingPathFollowsRenameAndDelete()
{
    Fixture f(*window_, whiteSeed(), QStringLiteral("pictura_clip_follow_seed"));
    QVERIFY2(f.ok(), "fixture");
    pictura::PictureView& v = *f.view;
    Standalone s(v);
    square(v, 10, 10, 50, 50);
    QVERIFY(s.panel.saveWorkPath(QStringLiteral("Outline")));
    QVERIFY(pictura::paths_set_clipping(v, 0, 0.0));
    QVERIFY(pictura::paths_rename(v, 0, QStringLiteral("Cutout")));
    QCOMPARE(pictura::paths_clipping_index(v), 0);
    s.panel.refresh();
    QVERIFY(s.panel.listForTest()->item(0)->font().bold());
    s.panel.listForTest()->setCurrentRow(0);
    QVERIFY(s.panel.deletePath());
    QCOMPARE(pictura::paths_clipping_index(v), -1);
    square(v, 10, 10, 50, 50);
    QVERIFY(s.panel.saveWorkPath(QStringLiteral("Cutout")));
    QCOMPARE(pictura::paths_clipping_index(v), -1);
}

PICTURA_QT_TEST_MAIN(PathsPanelMenuTest)
#include "tst_paths_panel_menu.moc"
