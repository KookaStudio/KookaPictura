// The Brush Preset picker's section headers and search field.

#include <QtTest/QtTest>

#include "frame.h"
#include "panels/brush_picker_sections.h"
#include "panels/brush_preset_picker.h"
#include "preset_store.h"
#include "tools.h"

#include <QtCore/QDataStream>
#include <QtCore/QMimeData>
#include <QtCore/QPointer>
#include <QtCore/QTemporaryDir>
#include <QtGui/QDropEvent>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QScrollBar>

#include "qt_test_support.h"

namespace {

using pictura::BrushSectionGrid;
using pictura::PresetStore;
using pictura::PresetType;

// A generated version 10.1 library: "Imported Flat Fan", "Imported Round
// Angle", and an erodible tip the importer skips.
constexpr char kLibrary[] =
    "AAoAAThCSU1kZXNjAAACqAAAABAAAAABAAAAAAAAbnVsbAAAAAEAAAAAQnJzaFZsTHMAAAADT2JqYwAAAAEAAAAAAAti"
    "cnVzaFByZXNldAAAAAIAAAAATm0gIFRFWFQAAAASAEkAbQBwAG8AcgB0AGUAZAAgAEYAbABhAHQAIABGAGEAbgAAAAAA"
    "AEJyc2hPYmpjAAAAAQAAAAAABmRCcnVzaAAAAAcAAAAARG10cmxvbmcAAAA8AAAAAFNwY25sb25nAAAABQAAAABTaHAg"
    "bG9uZwAAAAkAAAAARG5zdFVudEYjUHJjQEaAAAAAAAAAAAAATG5ndFVudEYjUHJjQGLAAAAAAAAAAAAJdGhpY2tuZXNz"
    "VW50RiNQcmNATgAAAAAAAAAAAAlzdGlmZm5lc3NVbnRGI1ByY0BOAAAAAAAAT2JqYwAAAAEAAAAAAAticnVzaFByZXNl"
    "dAAAAAIAAAAATm0gIFRFWFQAAAAVAEkAbQBwAG8AcgB0AGUAZAAgAFIAbwB1AG4AZAAgAEEAbgBnAGwAZQAAAAAAAEJy"
    "c2hPYmpjAAAAAQAAAAAABmRCcnVzaAAAAAcAAAAARG10cmxvbmcAAAAyAAAAAFNwY25sb25nAAAABQAAAABTaHAgbG9u"
    "ZwAAAAMAAAAARG5zdFVudEYjUHJjQEaAAAAAAAAAAAAATG5ndFVudEYjUHJjQG9AAAAAAAAAAAAJdGhpY2tuZXNzVW50"
    "RiNQcmNAYsAAAAAAAAAAAAlzdGlmZm5lc3NVbnRGI1ByY0BOAAAAAAAAT2JqYwAAAAEAAAAAAAticnVzaFByZXNldAAA"
    "AAIAAAAATm0gIFRFWFQAAAANAEUAcgBvAGQAaQBiAGwAZQAgAG8AbgBlAAAAAAAAQnJzaE9iamMAAAABAAAAAAAFZFRp"
    "cHMAAAAA";

struct Picker {
    std::unique_ptr<pictura::PicturaMainWindow> window = pictura::test::makeMainWindow();
    pictura::BrushPresetPicker picker{window->findChild<pictura::ToolController*>()};
    BrushSectionGrid* grid =
        static_cast<BrushSectionGrid*>(picker.findChild<QListWidget*>(QStringLiteral("brushPickerGrid")));
    QLineEdit* search = picker.findChild<QLineEdit*>(QStringLiteral("brushPickerSearch"));

    QListWidgetItem* header(const QString& name) const
    {
        for (int i = 0; i < grid->count(); ++i) {
            if (grid->item(i)->data(BrushSectionGrid::kSectionRole).toString() == name) {
                return grid->item(i);
            }
        }
        return nullptr;
    }
    QStringList headers() const
    {
        QStringList names;
        for (int i = 0; i < grid->count(); ++i) {
            const auto name = grid->item(i)->data(BrushSectionGrid::kSectionRole).toString();
            if (!name.isEmpty()) {
                names.push_back(name);
            }
        }
        return names;
    }
    QStringList brushesIn(const QString& section) const
    {
        QStringList names;
        bool inside = false;
        for (int i = 0; i < grid->count(); ++i) {
            const auto name = grid->item(i)->data(BrushSectionGrid::kSectionRole).toString();
            if (!name.isEmpty()) {
                inside = name == section;
            } else if (inside) {
                names.push_back(grid->item(i)->toolTip());
            }
        }
        return names;
    }
    QListWidgetItem* brush(const QString& name) const
    {
        for (int i = 0; i < grid->count(); ++i) {
            if (grid->item(i)->toolTip() == name) {
                return grid->item(i);
            }
        }
        return nullptr;
    }
    void clickBrush(const QString& name, Qt::KeyboardModifiers modifiers = Qt::NoModifier) const
    {
        grid->scrollToItem(brush(name));
        QTest::mouseClick(grid->viewport(), Qt::LeftButton, modifiers,
                          grid->visualItemRect(brush(name)).center());
    }
    // Open the context menu of `item` and trigger the entry `text`.
    bool choose(QListWidgetItem* item, const QString& text) const
    {
        grid->scrollToItem(item);
        const QPoint at = grid->visualItemRect(item).center();
        QTest::mousePress(grid->viewport(), Qt::RightButton, Qt::NoModifier, at);
        emit grid->customContextMenuRequested(at);
        const QPointer<QMenu> menu = picker.findChild<QMenu*>(QStringLiteral("brushPickerContextMenu"));
        if (!menu) {
            return false;
        }
        auto actions = menu->actions();
        if (auto* move = menu->findChild<QMenu*>(QStringLiteral("brushPickerMoveMenu"))) {
            actions += move->actions();
        }
        bool triggered = false;
        for (auto* action : actions) {
            if (action->text() == text && action->isEnabled()) {
                action->trigger();
                triggered = true;
                break;
            }
        }
        delete menu;
        return triggered;
    }
    void drop(const QList<int>& rows, const QString& group, const QString& onto) const
    {
        QByteArray bytes;
        QDataStream stream(&bytes, QIODevice::WriteOnly);
        stream << rows << group;
        QMimeData data;
        data.setData(QStringLiteral("application/x-pictura-brushes"), bytes);
        grid->scrollToItem(header(onto));
        const QPoint at = grid->visualItemRect(header(onto)).center();
        // Qt delivers a drop to the widget that accepted the enter.
        QDragEnterEvent enter(at, Qt::MoveAction, &data, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(grid->viewport(), &enter);
        QDropEvent event(at, Qt::MoveAction, &data,
                         Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(grid->viewport(), &event);
        QCoreApplication::processEvents();
    }
    int rowOf(const QString& name) const { return brush(name)->data(Qt::UserRole).toInt(); }
    void click(const QString& section) const
    {
        QTest::mouseClick(grid->viewport(), Qt::LeftButton, Qt::NoModifier,
                          grid->visualItemRect(header(section)).center());
    }
};

const QStringList kFamilies{QStringLiteral("General Brushes"), QStringLiteral("Dry Media Brushes"),
                            QStringLiteral("Wet Media Brushes"),
                            QStringLiteral("Special Effects Brushes")};

// Answer the next group name dialog with `name`, and count the warnings after it.
void answerGroupName(QObject* context, const QString& name, int* warnings = nullptr)
{
    QTimer::singleShot(0, context, [=] {
        for (auto* widget : QApplication::topLevelWidgets()) {
            auto* dialog = qobject_cast<QInputDialog*>(widget);
            if (!dialog || !dialog->isVisible()
                || dialog->objectName() != QStringLiteral("brushGroupDialog")) {
                continue;
            }
            if (warnings) {
                QTimer::singleShot(0, context, [warnings] {
                    if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
                        ++*warnings;
                        box->accept();
                    }
                });
            }
            dialog->setTextValue(name);
            dialog->accept();
        }
    });
}

// The group order and members a saved copy of the library is read back with.
QList<QStringList> savedGroups()
{
    QTemporaryDir folder;
    const QString path = folder.filePath(QStringLiteral("set.kpset"));
    const auto& rows = PresetStore::current().rows(PresetType::Brushes);
    if (!pictura::savePresetFile(path, PresetType::Brushes, rows)) {
        return {};
    }
    const auto read = pictura::readPresetFile(path, PresetType::Brushes);
    QList<QStringList> groups;
    for (const auto& section : pictura::brushSections(read.rows, {}, {})) {
        groups.push_back({section.name});
        for (const int row : section.rows) {
            groups.last().push_back(read.rows.at(row).name);
        }
    }
    return groups;
}

} // namespace

class BrushPickerSectionsTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { QVERIFY(stateHome_.isValid()); }
    void cleanup() { QVERIFY(PresetStore::current().reset(PresetType::Brushes, false)); }
    void builtInsListInFamilies();
    void headersKeepTheirOwnRow();
    void headerClickCollapses();
    void searchShowsByDefaultAndFinds();
    void importedFileNamesItsSection();
    void newGroupTakesTheSelection();
    void renamedGroupKeepsItsPlace();
    void takenGroupNameIsRefused();
    void brushesMoveBetweenGroups();
    void movingAGroupsFirstBrushKeepsTheOrder();
    void aFileNamedLikeTheRecentSectionIsAGroup();
    void groupsMove();
    void dropsMoveBrushesAndGroups();
    void appendedDefaultsKeepTheGroupOrder();

private:
    pictura::test::ScopedStateHome stateHome_;
};

void BrushPickerSectionsTest::builtInsListInFamilies()
{
    Picker p;
    QCOMPARE(p.headers(), kFamilies);
    int listed = 0;
    for (const QString& family : kFamilies) {
        listed += p.brushesIn(family).size();
    }
    QCOMPARE(listed, p.picker.presetCount());
    QVERIFY(p.brushesIn(kFamilies[0]).contains(QStringLiteral("Soft Round 5")));
    QVERIFY(p.brushesIn(kFamilies[1]).contains(QStringLiteral("2B Pencil")));
    QVERIFY(p.brushesIn(kFamilies[2]).contains(QStringLiteral("Bristle Round 30")));
    QVERIFY(p.brushesIn(kFamilies[3]).contains(QStringLiteral("Spatter 24")));
}

void BrushPickerSectionsTest::headersKeepTheirOwnRow()
{
    Picker p;
    p.picker.show();
    QCoreApplication::processEvents();
    for (int i = 0; i < p.grid->count(); ++i) {
        if (p.grid->item(i)->data(BrushSectionGrid::kSectionRole).isNull()) {
            continue;
        }
        const QRect header = p.grid->visualItemRect(p.grid->item(i));
        QCOMPARE(header.left(), 0);
        QVERIFY(p.grid->visualItemRect(p.grid->item(i + 1)).top() > header.bottom());
        QVERIFY(i == 0 || p.grid->visualItemRect(p.grid->item(i - 1)).bottom() < header.top());
    }
}

void BrushPickerSectionsTest::headerClickCollapses()
{
    Picker p;
    p.picker.show();
    QCoreApplication::processEvents();
    const auto* paint = p.window->findChild<pictura::ToolController*>()
                            ->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush);
    const int size = paint->size();
    const QStringList all = p.brushesIn(kFamilies[0]);
    p.click(kFamilies[0]);
    QCOMPARE(p.headers(), kFamilies);
    QVERIFY(p.brushesIn(kFamilies[0]).isEmpty());
    QVERIFY(!p.brushesIn(kFamilies[1]).isEmpty());
    // A search looks inside collapsed sections too.
    p.search->setText(QStringLiteral("Hard Round 19"));
    QCOMPARE(p.brushesIn(kFamilies[0]), QStringList{QStringLiteral("Hard Round 19")});
    p.search->clear();
    QVERIFY(p.brushesIn(kFamilies[0]).isEmpty());
    p.click(kFamilies[0]);
    QCOMPARE(p.brushesIn(kFamilies[0]), all);
    QCOMPARE(paint->size(), size);
}

void BrushPickerSectionsTest::searchShowsByDefaultAndFinds()
{
    Picker p;
    p.picker.show();
    QVERIFY(p.search->isVisible());
    QTest::keyClicks(p.search, QStringLiteral("chalk"));
    QCOMPARE(p.headers(), QStringList{kFamilies[1]});
    QCOMPARE(p.brushesIn(kFamilies[1]),
             (QStringList{QStringLiteral("Chalk 23"), QStringLiteral("Chalk 36"),
                          QStringLiteral("Chalk 59")}));
    // A section's own name finds all of its brushes.
    p.search->setText(QStringLiteral("wet media"));
    QCOMPARE(p.headers(), QStringList{kFamilies[2]});
    QVERIFY(p.brushesIn(kFamilies[2]).size() > 1);
    p.search->setText(QStringLiteral("no such brush"));
    QCOMPARE(p.grid->count(), 0);
}

void BrushPickerSectionsTest::importedFileNamesItsSection()
{
    QTemporaryDir folder;
    const QString path = folder.filePath(QStringLiteral("20 Smoke Brushes.abr"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QByteArray::fromBase64(kLibrary));
    file.close();
    const auto imported = pictura::readPresetFile(path, PresetType::Brushes);
    QVERIFY2(imported.ok, qPrintable(imported.diagnostics));
    QCOMPARE(imported.rows.size(), 2);
    auto& store = PresetStore::current();
    QVERIFY(store.append(PresetType::Brushes, imported.rows));

    const QString section = QStringLiteral("20 Smoke Brushes");
    const QStringList names{QStringLiteral("Imported Flat Fan"), QStringLiteral("Imported Round Angle")};
    Picker p;
    QCOMPARE(p.headers(), kFamilies + QStringList{section});
    QCOMPARE(p.brushesIn(section), names);
    p.search->setText(QStringLiteral("smoke"));
    QCOMPARE(p.brushesIn(section), names);

    // The section survives a save, and a brush without one is the user's own.
    const QString saved = folder.filePath(QStringLiteral("set.kpset"));
    auto rows = imported.rows;
    rows.push_back(pictura::readPresetLibrary(PresetType::Brushes, QStringLiteral("abr"),
                                              QByteArray::fromBase64(kLibrary)).rows.first());
    QVERIFY(pictura::savePresetFile(saved, PresetType::Brushes, rows));
    const auto read = pictura::readPresetFile(saved, PresetType::Brushes);
    QVERIFY2(read.ok, qPrintable(read.diagnostics));
    QCOMPARE(pictura::brushSectionName(read.rows.at(1)), section);
    QCOMPARE(pictura::brushSectionName(read.rows.at(2)), QStringLiteral("My Brushes"));
}

void BrushPickerSectionsTest::newGroupTakesTheSelection()
{
    Picker p;
    p.picker.show();
    QCoreApplication::processEvents();
    const QString group = QStringLiteral("Inking & Lines");
    p.clickBrush(QStringLiteral("Hard Round 5"));
    const auto* paint = p.window->findChild<pictura::ToolController*>()
                            ->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush);
    QCOMPARE(paint->size(), 5);
    // Extending the selection does not change the current brush.
    p.clickBrush(QStringLiteral("Hard Round 9"), Qt::ControlModifier);
    QCOMPARE(paint->size(), 5);
    QCOMPARE(p.grid->selectedRows().size(), 2);
    answerGroupName(&p.picker, group);
    p.picker.findChild<QAction*>(QStringLiteral("brushPickerActionNewGroup"))->trigger();

    const QStringList names{QStringLiteral("Hard Round 5"), QStringLiteral("Hard Round 9")};
    QCOMPARE(p.headers(), kFamilies + QStringList{group});
    QCOMPARE(p.brushesIn(group), names);
    QVERIFY(!p.brushesIn(kFamilies[0]).contains(names[0]));
    QCOMPARE(p.grid->currentItem()->toolTip(), names[0]);
    QCOMPARE(savedGroups().last(), QStringList{group} + names);
}

void BrushPickerSectionsTest::renamedGroupKeepsItsPlace()
{
    Picker p;
    p.picker.show();
    QCoreApplication::processEvents();
    const QStringList members = p.brushesIn(kFamilies[0]);
    p.click(kFamilies[0]);
    answerGroupName(&p.picker, QStringLiteral("Basics"));
    QVERIFY(p.choose(p.header(kFamilies[0]), QStringLiteral("Rename Group\u2026")));
    QStringList expected = kFamilies;
    expected[0] = QStringLiteral("Basics");
    QCOMPARE(p.headers(), expected);
    // It stays collapsed under its new name.
    QVERIFY(p.brushesIn(expected[0]).isEmpty());
    p.click(expected[0]);
    QCOMPARE(p.brushesIn(expected[0]), members);
    QCOMPARE(savedGroups().first(), QStringList{expected[0]} + members);
}

void BrushPickerSectionsTest::takenGroupNameIsRefused()
{
    Picker p;
    p.picker.show();
    QCoreApplication::processEvents();
    int warnings = 0;
    answerGroupName(&p.picker, QStringLiteral("wet media brushes"), &warnings);
    QVERIFY(p.choose(p.header(kFamilies[0]), QStringLiteral("Rename Group\u2026")));
    QCOMPARE(warnings, 1);
    QCOMPARE(p.headers(), kFamilies);
}

void BrushPickerSectionsTest::brushesMoveBetweenGroups()
{
    Picker p;
    p.picker.show();
    QCoreApplication::processEvents();
    const QString name = QStringLiteral("Chalk 23");
    const QStringList dry = p.brushesIn(kFamilies[1]);
    QVERIFY(p.choose(p.brush(name), kFamilies[2]));
    QCOMPARE(p.headers(), kFamilies);
    QCOMPARE(p.brushesIn(kFamilies[2]).last(), name);
    QVERIFY(!p.brushesIn(kFamilies[1]).contains(name));
    // A brush cannot move to the group it is in.
    QVERIFY(!p.choose(p.brush(name), kFamilies[2]));
    QVERIFY(p.choose(p.brush(name), kFamilies[1]));
    QCOMPARE(p.brushesIn(kFamilies[1]).last(), name);
    QCOMPARE(p.brushesIn(kFamilies[1]).size(), dry.size());
    QCOMPARE(p.headers(), kFamilies);
}

void BrushPickerSectionsTest::movingAGroupsFirstBrushKeepsTheOrder()
{
    const auto row = [](const QString& name, const QString& group) {
        auto made = pictura::readPresetLibrary(PresetType::Brushes, QStringLiteral("abr"),
                                               QByteArray::fromBase64(kLibrary)).rows.first();
        made.name = name;
        return pictura::setBrushGroup(made, group) ? made : pictura::PresetRow{};
    };
    const auto namesOf = [](const pictura::PresetRows& rows) {
        QStringList names;
        for (const auto& entry : rows) {
            names.push_back(entry.name);
        }
        return names;
    };
    const QString mine = QStringLiteral("My Brushes");
    const QString other = QStringLiteral("X");
    // Groups may be interleaved in the library.
    const auto moved = pictura::moveBrushes(
        {row(QStringLiteral("mine 1"), {}), row(QStringLiteral("x1"), other), row(QStringLiteral("mine 2"), {})},
        {0}, other);
    QVERIFY(moved);
    QCOMPARE(pictura::brushGroupNames(*moved), (QStringList{mine, other}));
    QCOMPARE(namesOf(*moved), (QStringList{"mine 2", "x1", "mine 1"}));

    // A family keeps its place when only other brushes are left in it.
    auto rows = PresetStore::current().rows(PresetType::Brushes);
    rows.push_back(row(QStringLiteral("guest"), kFamilies[0]));
    QList<int> builtIns;
    for (int i = 0; i + 1 < rows.size(); ++i) {
        if (pictura::brushSectionName(rows.at(i)) == kFamilies[0]) {
            builtIns.push_back(i);
        }
    }
    const auto emptied = pictura::moveBrushes(rows, builtIns, other);
    QVERIFY(emptied);
    QCOMPARE(pictura::brushGroupNames(*emptied), kFamilies + QStringList{other});
}

void BrushPickerSectionsTest::aFileNamedLikeTheRecentSectionIsAGroup()
{
    QTemporaryDir folder;
    const QString path = folder.filePath(QStringLiteral("Recent Brushes.abr"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QByteArray::fromBase64(kLibrary));
    file.close();
    const auto imported = pictura::readPresetFile(path, PresetType::Brushes);
    QVERIFY(imported.ok);
    QVERIFY(PresetStore::current().append(PresetType::Brushes, imported.rows));
    Picker p;
    p.picker.show();
    QCoreApplication::processEvents();
    const QString group = QStringLiteral("Recent Brushes 2");
    QCOMPARE(p.headers(), kFamilies + QStringList{group});
    answerGroupName(&p.picker, QStringLiteral("Fans"));
    QVERIFY(p.choose(p.header(group), QStringLiteral("Rename Group\u2026")));
    QCOMPARE(p.headers(), kFamilies + QStringList{QStringLiteral("Fans")});
    QCOMPARE(p.brushesIn(QStringLiteral("Fans")).size(), 2);
}

void BrushPickerSectionsTest::groupsMove()
{
    Picker p;
    p.picker.show();
    QCoreApplication::processEvents();
    p.clickBrush(QStringLiteral("Star 33"));
    const QStringList general = p.brushesIn(kFamilies[0]);
    QVERIFY(!p.choose(p.header(kFamilies[0]), QStringLiteral("Move Group Up")));
    QVERIFY(!p.choose(p.header(kFamilies[3]), QStringLiteral("Move Group Down")));
    QVERIFY(p.choose(p.header(kFamilies[0]), QStringLiteral("Move Group Down")));
    const QStringList swapped{kFamilies[1], kFamilies[0], kFamilies[2], kFamilies[3]};
    QCOMPARE(p.headers(), swapped);
    QCOMPARE(p.brushesIn(kFamilies[0]), general);
    QCOMPARE(p.grid->currentItem()->toolTip(), QStringLiteral("Star 33"));
    QStringList saved;
    for (const auto& group : savedGroups()) {
        saved.push_back(group.first());
    }
    QCOMPARE(saved, swapped);
    QVERIFY(p.choose(p.header(kFamilies[0]), QStringLiteral("Move Group Up")));
    QCOMPARE(p.headers(), kFamilies);
}

void BrushPickerSectionsTest::dropsMoveBrushesAndGroups()
{
    Picker p;
    p.picker.show();
    QCoreApplication::processEvents();
    const QStringList names{QStringLiteral("Soft Round 5"), QStringLiteral("Hard Round 1")};
    p.drop({p.rowOf(names[0]), p.rowOf(names[1])}, {}, kFamilies[1]);
    QCOMPARE(p.brushesIn(kFamilies[1]).mid(p.brushesIn(kFamilies[1]).size() - 2), names);
    p.drop({}, kFamilies[3], kFamilies[0]);
    QCOMPARE(p.headers(), (QStringList{kFamilies[3], kFamilies[0], kFamilies[1], kFamilies[2]}));
}

void BrushPickerSectionsTest::appendedDefaultsKeepTheGroupOrder()
{
    Picker p;
    p.picker.show();
    QCoreApplication::processEvents();
    const auto size = p.brushesIn(kFamilies[0]).size();
    QVERIFY(p.choose(p.header(kFamilies[0]), QStringLiteral("Move Group Down")));
    const QStringList order = p.headers();
    QVERIFY(PresetStore::current().reset(PresetType::Brushes, true));
    QCOMPARE(p.headers(), order);
    QCOMPARE(p.brushesIn(kFamilies[0]).size(), 2 * size);
}

PICTURA_QT_TEST_MAIN(BrushPickerSectionsTest)
#include "tst_brush_picker_sections.moc"
