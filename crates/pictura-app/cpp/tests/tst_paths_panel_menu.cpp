// The Paths panel's Make Work Path, Clipping Path, panel menu and Panel Options
// (#521).

#include <QtTest/QtTest>

#include "panels/panel_group.h"
#include "panels/paths_panel.h"
#include "selftest_paint_fixture.h"
#include "session.h"

#include "api/layers_bridge.h"
#include "api/paint_bridge.h"
#include "commands.h"
#include "command_ids.h"

#include <QtWidgets/QCheckBox>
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

QImage solidSeed(const QColor& color)
{
    QImage seed(100, 100, QImage::Format_RGB32);
    seed.fill(color);
    return seed;
}

// Fixed per-pixel noise in the midtones, so every retouching tool has edges,
// midtones and saturation to change (Sharpen's Protect Detail leaves a
// two-colour pattern alone).
QImage texturedSeed()
{
    QImage seed(100, 100, QImage::Format_RGB32);
    for (int y = 0; y < 100; ++y) {
        for (int x = 0; x < 100; ++x) {
            const quint32 h = quint32(x * 73856093) ^ quint32(y * 19349663);
            seed.setPixelColor(x, y, QColor(40 + int(h % 170), 40 + int((h >> 8) % 170),
                                            40 + int((h >> 16) % 170)));
        }
    }
    return seed;
}

// A standalone panel on `v`, so its tolerance and rows start fresh.
struct Standalone {
    explicit Standalone(pictura::PictureView& v) { panel.setView(&v); }
    pictura::PathsPanel panel;
};

// The composite colour at (x, y), opaque.
QColor at(pictura::PictureView& v, int x, int y)
{
    return QColor::fromRgb(v.sample_argb(x, y)).toRgb();
}

// The composite every 2 px along the outline of the square (l, t)-(r, b).
QList<QRgb> alongSquare(pictura::PictureView& v, int l, int t, int r, int b)
{
    QList<QRgb> out;
    for (int i = l; i <= r; i += 2) {
        out << v.sample_argb(i, t) << v.sample_argb(i, b);
    }
    for (int i = t; i <= b; i += 2) {
        out << v.sample_argb(l, i) << v.sample_argb(r, i);
    }
    return out;
}

int differences(const QList<QRgb>& a, const QList<QRgb>& b)
{
    int n = 0;
    for (int i = 0; i < qMin(a.size(), b.size()); ++i) {
        n += a.at(i) != b.at(i);
    }
    return n;
}

// The selected Work Path row of the window's Paths panel.
pictura::PathsPanel* workRow(pictura::PathsPanel* p)
{
    p->refresh();
    p->listForTest()->setCurrentRow(0);
    return p;
}

// Picks the subpath whose outline passes through `onEdge` with Path Selection.
void selectSubpath(Fixture& f, const QPointF& onEdge)
{
    f.frame.setActiveTool(pictura::ToolId::PathSelection);
    f.drag({onEdge});
}

void setContents(QDialog* d, const QString& text)
{
    auto* contents = d->findChild<QComboBox*>(QStringLiteral("fillContents"));
    contents->setCurrentIndex(contents->findText(text));
}

void setStrokeTool(QDialog* d, const QString& text)
{
    auto* tool = d->findChild<QComboBox*>(QStringLiteral("strokePathTool"));
    tool->setCurrentIndex(tool->findText(text));
}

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
    void subpathRowsFollowToolSelection();
    void fillPathDialogOk();
    void fillPathDialogCancel();
    void fillButtonAltClick();
    void fillSubpathFromMenu();
    void fillPathFromHistory();
    void editFillFromHistory();
    void strokePathDialogOk();
    void strokePathDialogCancel();
    void strokeButtonAltClick();
    void strokeSubpathFromMenu();
    void strokeWithEveryTool();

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
    for (const char* off :
         {"Duplicate Path…", "Clipping Path…", "Fill Subpath…", "Stroke Subpath…"}) {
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

// menu_subpath_states
void PathsPanelMenuTest::subpathRowsFollowToolSelection()
{
    Fixture f(*window_, whiteSeed(), QStringLiteral("pictura_paths_subpath_menu_seed"));
    QVERIFY2(f.ok(), "fixture");
    pictura::PictureView& v = *f.view;
    square(v, 10, 10, 30, 30);
    square(v, 60, 60, 90, 90);
    pictura::PathsPanel* p = workRow(panel());
    pictura::PanelGroup* group = pathsGroup();
    QVERIFY(group);
    QVERIFY(group->setCurrentPanel(QStringLiteral("pathsPanel")));
    QMenu* menu = group->headerMenuButtonForTest()->menu();
    emit menu->aboutToShow();
    QVERIFY(!group->panelMenuEnabledForTest(menuText("Fill Subpath…")));
    selectSubpath(f, QPointF(75, 60));
    QCOMPARE(p->selectedSubpaths(), QList<int>{1});
    emit menu->aboutToShow();
    QVERIFY(group->panelMenuEnabledForTest(menuText("Fill Subpath…")));
    QVERIFY(group->panelMenuEnabledForTest(menuText("Stroke Subpath…")));
}

// fill_dialog_ok
void PathsPanelMenuTest::fillPathDialogOk()
{
    Fixture f(*window_, solidSeed(Qt::black), QStringLiteral("pictura_fill_path_ok_seed"));
    QVERIFY2(f.ok(), "fixture");
    pictura::PictureView& v = *f.view;
    square(v, 20, 20, 80, 80);
    pictura::PathsPanel* p = workRow(panel());
    bool feathered = false;
    QVERIFY(withDialog(QStringLiteral("fillPathDialog"), [&]() { p->openFillPathDialog(false); },
                       [&](QDialog* d) {
                           feathered = d->findChild<QDoubleSpinBox*>(QStringLiteral("fillFeather"))
                                       && d->findChild<QCheckBox*>(QStringLiteral("fillAntiAlias"))
                                              ->isChecked();
                           setContents(d, QStringLiteral("White"));
                           d->accept();
                       }));
    QVERIFY2(feathered, "the Rendering group is shown, anti-aliased");
    QCOMPARE(at(v, 50, 50), QColor(Qt::white));
    QCOMPARE(at(v, 5, 5), QColor(Qt::black));
    QCOMPARE(v.history_label(v.history_index()), QStringLiteral("Fill Path"));
}

// fill_dialog_cancel
void PathsPanelMenuTest::fillPathDialogCancel()
{
    Fixture f(*window_, solidSeed(Qt::black), QStringLiteral("pictura_fill_path_cancel_seed"));
    QVERIFY2(f.ok(), "fixture");
    pictura::PictureView& v = *f.view;
    square(v, 20, 20, 80, 80);
    pictura::PathsPanel* p = workRow(panel());
    const int count = v.history_count();
    QVERIFY(withDialog(QStringLiteral("fillPathDialog"), [&]() { p->openFillPathDialog(false); },
                       [&](QDialog* d) { setContents(d, QStringLiteral("White")); }));
    QCOMPARE(v.history_count(), count);
    QCOMPARE(at(v, 50, 50), QColor(Qt::black));
}

// fill_alt_click
void PathsPanelMenuTest::fillButtonAltClick()
{
    Fixture f(*window_, solidSeed(Qt::black), QStringLiteral("pictura_fill_alt_seed"));
    QVERIFY2(f.ok(), "fixture");
    pictura::PictureView& v = *f.view;
    square(v, 20, 20, 80, 80);
    Standalone s(v);
    s.panel.setToolServices(f.tools);
    s.panel.show();
    QVERIFY(QTest::qWaitForWindowExposed(&s.panel));
    workRow(&s.panel);
    QToolButton* fill = s.panel.fillButtonForTest();
    QVERIFY(fill->isEnabled());
    QVERIFY(withDialog(QStringLiteral("fillPathDialog"),
                       [&]() { QTest::mouseClick(fill, Qt::LeftButton, Qt::AltModifier); },
                       [&](QDialog* d) {
                           setContents(d, QStringLiteral("50% Gray"));
                           d->accept();
                       }));
    QCOMPARE(at(v, 50, 50), QColor(128, 128, 128));
    QVERIFY(v.undo());
    QCOMPARE(at(v, 50, 50), QColor(Qt::black));
    QVERIFY2(!withDialog(QStringLiteral("fillPathDialog"),
                         [&]() { QTest::mouseClick(fill, Qt::LeftButton); }, [](QDialog*) {}),
             "a plain click opens no dialog");
    QCOMPARE(at(v, 50, 50), QColor(128, 128, 128));
}

// fill_subpath_menu
void PathsPanelMenuTest::fillSubpathFromMenu()
{
    Fixture f(*window_, solidSeed(Qt::black), QStringLiteral("pictura_fill_subpath_seed"));
    QVERIFY2(f.ok(), "fixture");
    pictura::PictureView& v = *f.view;
    square(v, 10, 10, 30, 30);
    square(v, 60, 60, 90, 90);
    workRow(panel());
    selectSubpath(f, QPointF(75, 60));
    pictura::PanelGroup* group = pathsGroup();
    QVERIFY(group);
    QVERIFY(group->setCurrentPanel(QStringLiteral("pathsPanel")));
    emit group->headerMenuButtonForTest()->menu()->aboutToShow();
    QVERIFY(withDialog(
        QStringLiteral("fillPathDialog"),
        [&]() { QVERIFY(group->triggerPanelMenuForTest(menuText("Fill Subpath…"))); },
        [&](QDialog* d) {
            QCOMPARE(d->windowTitle(), QStringLiteral("Fill Subpath"));
            setContents(d, QStringLiteral("White"));
            d->accept();
        }));
    QCOMPARE(at(v, 75, 75), QColor(Qt::white));
    QCOMPARE(at(v, 20, 20), QColor(Qt::black));
    QCOMPARE(v.history_label(v.history_index()), QStringLiteral("Fill Subpath"));
}

// fill_history_path
void PathsPanelMenuTest::fillPathFromHistory()
{
    Fixture f(*window_, whiteSeed(), QStringLiteral("pictura_fill_path_history_seed"));
    QVERIFY2(f.ok(), "fixture");
    pictura::PictureView& v = *f.view;
    QVERIFY(pictura::edit_fill(v, 0xff000000u, -1, QStringLiteral("normal"), 100, false));
    square(v, 20, 20, 80, 80);
    pictura::PathsPanel* p = workRow(panel());
    pictura::PathsPanel::FillSettings history;
    history.contents = 2;
    QVERIFY(p->fillPath(history, false));
    QCOMPARE(at(v, 50, 50), QColor(Qt::white));
    QCOMPARE(at(v, 5, 5), QColor(Qt::black));
}

// fill_history_edit
void PathsPanelMenuTest::editFillFromHistory()
{
    Fixture f(*window_, whiteSeed(), QStringLiteral("pictura_edit_fill_history_seed"));
    QVERIFY2(f.ok(), "fixture");
    pictura::PictureView& v = *f.view;
    QVERIFY(pictura::edit_fill(v, 0xff000000u, -1, QStringLiteral("normal"), 100, false));
    QCOMPARE(at(v, 50, 50), QColor(Qt::black));
    bool enabled = false;
    QVERIFY(withDialog(
        QStringLiteral("fillDialog"),
        [&]() { window_->registry()->dispatch(QString::fromLatin1(pictura::command_ids::EditFill)); },
        [&](QDialog* d) {
            auto* contents = d->findChild<QComboBox*>(QStringLiteral("fillContents"));
            const int index = contents->findText(QStringLiteral("History"));
            enabled = contents->model()->flags(contents->model()->index(index, 0))
                          .testFlag(Qt::ItemIsEnabled);
            contents->setCurrentIndex(index);
            d->accept();
        }));
    QVERIFY2(enabled, "History is offered");
    QCOMPARE(at(v, 50, 50), QColor(Qt::white));
    QCOMPARE(v.history_label(v.history_index()), QStringLiteral("Fill"));
}

// stroke_dialog_ok
void PathsPanelMenuTest::strokePathDialogOk()
{
    Fixture f(*window_, whiteSeed(), QStringLiteral("pictura_stroke_path_ok_seed"));
    QVERIFY2(f.ok(), "fixture");
    pictura::PictureView& v = *f.view;
    f.tools->setForeground(Qt::black);
    square(v, 10, 10, 30, 30);
    square(v, 60, 60, 90, 90);
    pictura::PathsPanel* p = workRow(panel());
    const QList<QRgb> first = alongSquare(v, 10, 10, 30, 30);
    const QList<QRgb> second = alongSquare(v, 60, 60, 90, 90);
    const int count = v.history_count();
    QVERIFY(withDialog(QStringLiteral("strokePathDialog"),
                       [&]() { p->openStrokePathDialog(false); },
                       [&](QDialog* d) {
                           QCOMPARE(d->findChild<QComboBox*>(QStringLiteral("strokePathTool"))
                                        ->currentText(),
                                    QStringLiteral("Brush"));
                           QVERIFY(!d->findChild<QCheckBox*>(
                                         QStringLiteral("strokeSimulatePressure"))
                                        ->isChecked());
                           setStrokeTool(d, QStringLiteral("Pencil"));
                           clickOk(d);
                       }));
    QVERIFY(differences(first, alongSquare(v, 10, 10, 30, 30)) > 10);
    QVERIFY(differences(second, alongSquare(v, 60, 60, 90, 90)) > 10);
    QCOMPARE(at(v, 20, 20), QColor(Qt::white));
    QCOMPARE(v.history_count(), count + 1);
    QCOMPARE(v.history_label(v.history_index()), QStringLiteral("Stroke Path"));
}

// stroke_dialog_cancel
void PathsPanelMenuTest::strokePathDialogCancel()
{
    Fixture f(*window_, whiteSeed(), QStringLiteral("pictura_stroke_path_cancel_seed"));
    QVERIFY2(f.ok(), "fixture");
    pictura::PictureView& v = *f.view;
    square(v, 20, 20, 80, 80);
    pictura::PathsPanel* p = workRow(panel());
    const QList<QRgb> before = alongSquare(v, 20, 20, 80, 80);
    const int count = v.history_count();
    QVERIFY(withDialog(QStringLiteral("strokePathDialog"),
                       [&]() { p->openStrokePathDialog(false); }, [](QDialog*) {}));
    QCOMPARE(v.history_count(), count);
    QCOMPARE(differences(before, alongSquare(v, 20, 20, 80, 80)), 0);
}

// stroke_alt_click
void PathsPanelMenuTest::strokeButtonAltClick()
{
    Fixture f(*window_, solidSeed(Qt::red), QStringLiteral("pictura_stroke_alt_seed"));
    QVERIFY2(f.ok(), "fixture");
    pictura::PictureView& v = *f.view;
    square(v, 20, 20, 80, 80);
    Standalone s(v);
    s.panel.setToolServices(f.tools);
    s.panel.show();
    QVERIFY(QTest::qWaitForWindowExposed(&s.panel));
    workRow(&s.panel);
    QToolButton* stroke = s.panel.strokeButtonForTest();
    const QList<QRgb> before = alongSquare(v, 20, 20, 80, 80);
    QVERIFY(withDialog(QStringLiteral("strokePathDialog"),
                       [&]() { QTest::mouseClick(stroke, Qt::LeftButton, Qt::AltModifier); },
                       [&](QDialog* d) {
                           setStrokeTool(d, QStringLiteral("Eraser"));
                           clickOk(d);
                       }));
    QVERIFY(differences(before, alongSquare(v, 20, 20, 80, 80)) > 10);
    QVERIFY(v.undo());
    QCOMPARE(differences(before, alongSquare(v, 20, 20, 80, 80)), 0);
    QVERIFY2(!withDialog(QStringLiteral("strokePathDialog"),
                         [&]() { QTest::mouseClick(stroke, Qt::LeftButton); },
                         [](QDialog*) {}),
             "a plain click opens no dialog");
    QVERIFY(differences(before, alongSquare(v, 20, 20, 80, 80)) > 10);
    QCOMPARE(v.history_label(v.history_index()), QStringLiteral("Stroke Path"));
}

// stroke_subpath_menu
void PathsPanelMenuTest::strokeSubpathFromMenu()
{
    Fixture f(*window_, whiteSeed(), QStringLiteral("pictura_stroke_subpath_seed"));
    QVERIFY2(f.ok(), "fixture");
    pictura::PictureView& v = *f.view;
    f.tools->setForeground(Qt::black);
    square(v, 10, 10, 30, 30);
    square(v, 60, 60, 90, 90);
    workRow(panel());
    const QList<QRgb> first = alongSquare(v, 10, 10, 30, 30);
    const QList<QRgb> second = alongSquare(v, 60, 60, 90, 90);
    selectSubpath(f, QPointF(75, 60));
    pictura::PanelGroup* group = pathsGroup();
    QVERIFY(group);
    QVERIFY(group->setCurrentPanel(QStringLiteral("pathsPanel")));
    emit group->headerMenuButtonForTest()->menu()->aboutToShow();
    QVERIFY(withDialog(
        QStringLiteral("strokePathDialog"),
        [&]() { QVERIFY(group->triggerPanelMenuForTest(menuText("Stroke Subpath…"))); },
        [&](QDialog* d) {
            setStrokeTool(d, QStringLiteral("Pencil"));
            clickOk(d);
        }));
    QCOMPARE(differences(first, alongSquare(v, 10, 10, 30, 30)), 0);
    QVERIFY(differences(second, alongSquare(v, 60, 60, 90, 90)) > 10);
    QCOMPARE(v.history_label(v.history_index()), QStringLiteral("Stroke Subpath"));
}

// stroke_every_tool
void PathsPanelMenuTest::strokeWithEveryTool()
{
    Fixture f(*window_, texturedSeed(), QStringLiteral("pictura_stroke_every_tool_seed"));
    QVERIFY2(f.ok(), "fixture");
    pictura::PictureView& v = *f.view;
    f.tools->setForeground(QColor(0, 255, 0));
    f.frame.setActiveTool(pictura::ToolId::CloneStamp);
    f.drag({QPointF(4, 6)}, Qt::AltModifier);
    f.frame.setActiveTool(pictura::ToolId::Move);
    square(v, 20, 20, 80, 80);
    pictura::PathsPanel* p = workRow(panel());
    const int base = v.history_index();
    const std::pair<pictura::ToolId, const char*> tools[] = {
        {pictura::ToolId::Pencil, "Pencil"},
        {pictura::ToolId::Brush, "Brush"},
        {pictura::ToolId::Eraser, "Eraser"},
        {pictura::ToolId::BackgroundEraser, "Background Eraser"},
        {pictura::ToolId::CloneStamp, "Clone Stamp"},
        {pictura::ToolId::PatternStamp, "Pattern Stamp"},
        {pictura::ToolId::HistoryBrush, "History Brush"},
        {pictura::ToolId::ArtHistoryBrush, "Art History Brush"},
        {pictura::ToolId::Smudge, "Smudge"},
        {pictura::ToolId::Blur, "Blur"},
        {pictura::ToolId::Sharpen, "Sharpen"},
        {pictura::ToolId::Dodge, "Dodge"},
        {pictura::ToolId::Burn, "Burn"},
        {pictura::ToolId::Sponge, "Sponge"},
        {pictura::ToolId::MixerBrush, "Mixer Brush"},
    };
    for (const auto& [tool, name] : tools) {
        // The history brushes paint the opening state back over a change.
        if (tool == pictura::ToolId::HistoryBrush || tool == pictura::ToolId::ArtHistoryBrush) {
            QVERIFY(pictura::edit_fill(v, 0xff000000u, -1, QStringLiteral("normal"), 100, false));
        }
        const int start = v.history_index();
        const QList<QRgb> before = alongSquare(v, 20, 20, 80, 80);
        QVERIFY2(p->strokePath(tool, false, false), name);
        QVERIFY2(v.history_index() == start + 1, name);
        QVERIFY2(v.history_label(v.history_index()) == QStringLiteral("Stroke Path"), name);
        QVERIFY2(differences(before, alongSquare(v, 20, 20, 80, 80)) > 0, name);
        QVERIFY(v.history_jump(base));
    }
}

PICTURA_QT_TEST_MAIN(PathsPanelMenuTest)
#include "tst_paths_panel_menu.moc"
