// The Brush Preset picker's section headers and search field.

#include <QtTest/QtTest>

#include "frame.h"
#include "panels/brush_picker_sections.h"
#include "panels/brush_preset_picker.h"
#include "preset_store.h"
#include "tools.h"

#include <QtCore/QTemporaryDir>
#include <QtWidgets/QLineEdit>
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
    void click(const QString& section) const
    {
        QTest::mouseClick(grid->viewport(), Qt::LeftButton, Qt::NoModifier,
                          grid->visualItemRect(header(section)).center());
    }
};

const QStringList kFamilies{QStringLiteral("General Brushes"), QStringLiteral("Dry Media Brushes"),
                            QStringLiteral("Wet Media Brushes"),
                            QStringLiteral("Special Effects Brushes")};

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

PICTURA_QT_TEST_MAIN(BrushPickerSectionsTest)
#include "tst_brush_picker_sections.moc"
