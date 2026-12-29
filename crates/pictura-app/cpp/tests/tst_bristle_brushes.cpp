// Bristle tips: the Brush Tip Shape controls, presets, and persistence.

#include <QtTest/QtTest>

#include "frame.h"
#include "options_bar.h"
#include "panels/bristle_preview.h"
#include "panels/brush_panel.h"
#include "panels/brush_preset_picker.h"
#include "panels/numeric_field.h"
#include "paint_tip.h"
#include "preset_store.h"
#include "qt_test_support.h"
#include "selftest_paint_fixture.h"
#include "tool_options_json.h"
#include "tools.h"

#include <QtCore/QJsonObject>
#include <QtCore/QSet>
#include <QtCore/QtEndian>
#include <QtGui/QImage>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QStackedWidget>

#include <memory>

namespace {

using paint_fixture::Fixture;

QImage seedImage()
{
    QImage seed(64, 64, QImage::Format_RGB32);
    seed.fill(Qt::white);
    return seed;
}

pictura::PaintOptions* brushOptions(pictura::PicturaMainWindow& frame)
{
    auto* tools = frame.findChild<pictura::ToolController*>();
    return tools ? tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush) : nullptr;
}

template <typename T> T* field(pictura::PicturaMainWindow& frame, const char* name)
{
    return frame.findChild<T*>(QString::fromLatin1(name));
}

void typeInto(pictura::NumericField* field, const QString& text)
{
    auto* edit = field->findChild<QLineEdit*>();
    QVERIFY(edit);
    edit->selectAll();
    QTest::keyClicks(edit, text);
    QTest::keyClick(edit, Qt::Key_Return);
}

pictura::BrushPresetPicker* buildPicker(pictura::PicturaMainWindow& frame)
{
    auto* tools = frame.findChild<pictura::ToolController*>();
    auto* canvas = frame.imageView();
    if (!tools || !canvas) {
        return nullptr;
    }
    tools->routeCanvasContextMenu(canvas, QPointF(2, 2), QPoint(10, 10));
    auto* picker = frame.findChild<pictura::BrushPresetPicker*>();
    if (picker) {
        picker->hide();
    }
    return picker;
}

bool choosePreset(pictura::BrushPresetPicker* picker, const QString& name)
{
    auto* grid = picker ? picker->findChild<QListWidget*>(QStringLiteral("brushPickerGrid")) : nullptr;
    if (!grid) {
        return false;
    }
    for (int i = 0; i < grid->count(); ++i) {
        if (grid->item(i)->toolTip() == name) {
            picker->choosePresetForTest(grid->item(i)->data(Qt::UserRole).toInt());
            return true;
        }
    }
    return false;
}

} // namespace

class BristleBrushesTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void brushPanelKeepsSetsOnTheLeft();
    void bristleTipPageShowsControls();
    void bristleControlsWriteTheModel();
    void bristleDisablesHardness();
    void bristlePresetApplies();
    void roundPresetClearsBristle();
    void bristleRoundTrip();
    void legacySettingsKeepSmoothTip();
    void shapesListInPhotoshopOrder();
    void previewShowsOnlyForBristles();
    void previewTurnsWithDragAndKeys();
    void previewFollowsTheSettings();
    void importedBristlePresetApplies();

private:
    pictura::test::ScopedStateHome stateHome_;
};

void BristleBrushesTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
}

void BristleBrushesTest::brushPanelKeepsSetsOnTheLeft()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    auto* panel = window->findChild<pictura::BrushPanel*>(QStringLiteral("brushPanel"));
    QVERIFY(panel);
    auto* body = panel->findChild<QHBoxLayout*>(QStringLiteral("brushPanelBody"));
    auto* sets = panel->findChild<QListWidget*>(QStringLiteral("brushOptionSets"));
    auto* pages = panel->findChild<QStackedWidget*>(QStringLiteral("brushDynamicsPages"));
    QVERIFY(body && sets && pages);
    QCOMPARE(body->count(), 2);
    QVERIFY(body->itemAt(0)->layout());
    QVERIFY(body->itemAt(0)->layout()->indexOf(sets) >= 0);
    QCOMPARE(body->itemAt(1)->widget(), pages);
}

void BristleBrushesTest::bristleTipPageShowsControls()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    auto* sets = window->findChild<QListWidget*>(QStringLiteral("brushOptionSets"));
    auto* pages = window->findChild<QStackedWidget*>(QStringLiteral("brushDynamicsPages"));
    QVERIFY(sets && pages);
    sets->setCurrentRow(0);
    QCOMPARE(pages->currentIndex(), 0);
    QWidget* tipPage = pages->widget(0);
    QVERIFY(tipPage);
    auto* enabled = tipPage->findChild<QCheckBox*>(QStringLiteral("brushBristleEnabled"));
    QVERIFY(enabled);
    QVERIFY(!enabled->isHidden());
    QCOMPARE(pages->currentWidget(), tipPage);
}

void BristleBrushesTest::bristleControlsWriteTheModel()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    auto* paint = brushOptions(*window);
    QVERIFY(paint);

    auto* enabled = field<QCheckBox>(*window, "brushBristleEnabled");
    auto* shape = field<QComboBox>(*window, "brushBristleShape");
    auto* density = field<pictura::NumericField>(*window, "brushBristleDensity");
    auto* length = field<pictura::NumericField>(*window, "brushBristleLength");
    auto* thickness = field<pictura::NumericField>(*window, "brushBristleThickness");
    auto* stiffness = field<pictura::NumericField>(*window, "brushBristleStiffness");
    QVERIFY(enabled && shape && density && length && thickness && stiffness);

    enabled->setChecked(true);
    shape->setCurrentIndex(shape->findText(QStringLiteral("Flat Fan")));
    typeInto(density, QStringLiteral("70"));
    typeInto(length, QStringLiteral("365"));
    typeInto(thickness, QStringLiteral("145"));
    typeInto(stiffness, QStringLiteral("30"));

    QVERIFY(paint->bristleEnabled());
    QCOMPARE(paint->bristleShape(), 4);
    QCOMPARE(paint->bristleDensity(), 70);
    QCOMPARE(paint->bristleLength(), 365);
    QCOMPARE(paint->bristleThickness(), 145);
    QCOMPARE(paint->bristleStiffness(), 30);

    auto* panel = window->findChild<pictura::BrushPanel*>(QStringLiteral("brushPanel"));
    QVERIFY(panel && !panel->previewForTest().isNull());
}

void BristleBrushesTest::bristleDisablesHardness()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    auto* enabled = field<QCheckBox>(*window, "brushBristleEnabled");
    auto* hardness = field<pictura::NumericField>(*window, "brushPanelHardness");
    auto* roundness = field<pictura::NumericField>(*window, "brushPanelRoundness");
    auto* density = field<pictura::NumericField>(*window, "brushBristleDensity");
    QVERIFY(enabled && hardness && roundness && density);

    enabled->setChecked(true);
    QVERIFY(!hardness->isEnabled());
    QVERIFY(!roundness->isEnabled());
    QVERIFY(density->isEnabled());

    enabled->setChecked(false);
    QVERIFY(hardness->isEnabled());
    QVERIFY(roundness->isEnabled());
    QVERIFY(!density->isEnabled());
}

void BristleBrushesTest::bristlePresetApplies()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    Fixture f(*window, seedImage(), QStringLiteral("bristle_preset"));
    QVERIFY2(f.ok(), "bristle fixture");
    f.frame.setActiveTool(pictura::ToolId::Brush);
    auto* picker = buildPicker(f.frame);
    QVERIFY(picker);
    auto* paint = brushOptions(f.frame);
    QVERIFY(paint);

    QVERIFY(choosePreset(picker, QStringLiteral("Bristle Flat 40")));
    QVERIFY(paint->bristleEnabled());
    QCOMPARE(paint->bristleShape(), 3);
    QCOMPARE(paint->size(), 40);
    QCOMPARE(paint->bristleDensity(), 60);
    QCOMPARE(paint->bristleLength(), 50);
    QCOMPARE(paint->bristleThickness(), 45);
    QCOMPARE(paint->bristleStiffness(), 55);
}

void BristleBrushesTest::roundPresetClearsBristle()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    Fixture f(*window, seedImage(), QStringLiteral("bristle_round"));
    QVERIFY2(f.ok(), "bristle fixture");
    f.frame.setActiveTool(pictura::ToolId::Brush);
    auto* picker = buildPicker(f.frame);
    QVERIFY(picker);
    auto* paint = brushOptions(f.frame);
    QVERIFY(paint);

    QVERIFY(choosePreset(picker, QStringLiteral("Bristle Round 30")));
    QVERIFY(paint->bristleEnabled());
    QVERIFY(choosePreset(picker, QStringLiteral("Soft Round 5")));
    QVERIFY(!paint->bristleEnabled());
}

void BristleBrushesTest::bristleRoundTrip()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    auto* tools = window->findChild<pictura::ToolController*>();
    auto* paint = brushOptions(*window);
    QVERIFY(tools && paint);

    paint->setBristleEnabled(true);
    paint->setBristleShape(5);
    paint->setBristleDensity(77);
    paint->setBristleLength(66);
    paint->setBristleThickness(44);
    paint->setBristleStiffness(22);
    const QJsonObject json = pictura::toolOptionsToJson(*tools);

    paint->setBristleEnabled(false);
    paint->setBristleShape(0);
    paint->setBristleDensity(0);
    paint->setBristleLength(0);
    paint->setBristleThickness(0);
    paint->setBristleStiffness(0);

    pictura::applyToolOptionsJson(*tools, json);
    QVERIFY(paint->bristleEnabled());
    QCOMPARE(paint->bristleShape(), 5);
    QCOMPARE(paint->bristleDensity(), 77);
    QCOMPARE(paint->bristleLength(), 66);
    QCOMPARE(paint->bristleThickness(), 44);
    QCOMPARE(paint->bristleStiffness(), 22);
}

void BristleBrushesTest::legacySettingsKeepSmoothTip()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    auto* tools = window->findChild<pictura::ToolController*>();
    auto* paint = brushOptions(*window);
    QVERIFY(tools && paint);

    paint->setBristleEnabled(true);
    paint->setBristleShape(4);
    paint->setBristleDensity(90);
    QJsonObject json = pictura::toolOptionsToJson(*tools);
    QJsonObject brush = json.value(QStringLiteral("brush")).toObject();
    for (const char* key : {"bristleEnabled", "bristleShape", "bristleDensity", "bristleLength",
                            "bristleThickness", "bristleStiffness"}) {
        brush.remove(QString::fromLatin1(key));
    }
    json.insert(QStringLiteral("brush"), brush);

    pictura::applyToolOptionsJson(*tools, json);
    QVERIFY(!paint->bristleEnabled());
    QCOMPARE(paint->bristleShape(), 0);
    QCOMPARE(paint->bristleDensity(), 50);
    QCOMPARE(paint->bristleLength(), 50);
    QCOMPARE(paint->bristleThickness(), 50);
    QCOMPARE(paint->bristleStiffness(), 50);
}

void BristleBrushesTest::shapesListInPhotoshopOrder()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    auto* paint = brushOptions(*window);
    auto* enabled = field<QCheckBox>(*window, "brushBristleEnabled");
    auto* shape = field<QComboBox>(*window, "brushBristleShape");
    QVERIFY(paint && enabled && shape);
    QStringList names;
    for (int i = 0; i < shape->count(); ++i) {
        names << shape->itemText(i);
    }
    QCOMPARE(names, QStringList({"Round Point", "Round Blunt", "Round Curve", "Round Angle",
                                 "Round Fan", "Flat Point", "Flat Blunt", "Flat Curve",
                                 "Flat Angle", "Flat Fan"}));
    enabled->setChecked(true);
    QSet<int> stored;
    for (int i = 0; i < shape->count(); ++i) {
        shape->setCurrentIndex(i);
        stored.insert(paint->bristleShape());
        QCOMPARE(shape->currentIndex(), i);
    }
    QCOMPARE(stored.size(), 10);
    paint->setBristleShape(3);
    QCOMPARE(shape->currentText(), QStringLiteral("Flat Blunt"));
}

void BristleBrushesTest::previewShowsOnlyForBristles()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    auto* enabled = field<QCheckBox>(*window, "brushBristleEnabled");
    auto* preview = field<pictura::BristlePreview>(*window, "brushBristlePreview");
    QVERIFY(enabled && preview);
    QVERIFY(preview->isHidden());
    enabled->setChecked(true);
    QVERIFY(!preview->isHidden());
    enabled->setChecked(false);
    QVERIFY(preview->isHidden());
}

void BristleBrushesTest::previewTurnsWithDragAndKeys()
{
    pictura::BristlePreview preview;
    pictura::PaintOptions paint;
    paint.setBristleEnabled(true);
    preview.setTip(pictura::paintTip(paint));
    preview.resize(160, 120);
    preview.show();
    QVERIFY(QTest::qWaitForWindowExposed(&preview));
    const double yaw = preview.yaw();
    const double pitch = preview.pitch();
    const QImage opening = preview.grab().toImage();

    QTest::mousePress(&preview, Qt::LeftButton, Qt::NoModifier, QPoint(40, 60));
    QTest::mouseMove(&preview, QPoint(90, 40));
    QTest::mouseRelease(&preview, Qt::LeftButton, Qt::NoModifier, QPoint(90, 40));
    QVERIFY(preview.yaw() != yaw);
    QVERIFY(preview.pitch() != pitch);
    QVERIFY(preview.grab().toImage() != opening);

    const double turned = preview.yaw();
    QTest::mouseMove(&preview, QPoint(20, 20));
    QCOMPARE(preview.yaw(), turned);

    QTest::mouseDClick(&preview, Qt::LeftButton);
    QCOMPARE(preview.yaw(), yaw);
    QCOMPARE(preview.pitch(), pitch);

    QTest::keyClick(&preview, Qt::Key_Right);
    QVERIFY(preview.yaw() > yaw);
    for (int i = 0; i < 40; ++i) {
        QTest::keyClick(&preview, Qt::Key_Up);
        QTest::keyClick(&preview, Qt::Key_Right);
    }
    QCOMPARE(preview.pitch(), 90.0);
    QVERIFY(preview.yaw() >= 0.0 && preview.yaw() < 360.0);
    QTest::keyClick(&preview, Qt::Key_Home);
    QCOMPARE(preview.yaw(), yaw);
    QCOMPARE(preview.pitch(), pitch);
}

void BristleBrushesTest::previewFollowsTheSettings()
{
    pictura::BristlePreview preview;
    preview.resize(160, 120);
    pictura::PaintOptions paint;
    paint.setBristleEnabled(true);
    const auto shot = [&] {
        preview.setTip(pictura::paintTip(paint));
        return preview.grab().toImage();
    };
    QImage before = shot();
    const auto changes = [&] {
        const QImage now = shot();
        const bool changed = now != before;
        before = now;
        return changed;
    };
    paint.setBristleShape(4);
    QVERIFY(changes());
    paint.setBristleLength(400);
    QVERIFY(changes());
    paint.setTipAngle(70);
    QVERIFY(changes());
    auto dynamics = paint.dynamics();
    dynamics.poseEnabled = true;
    dynamics.overrideTiltX = true;
    dynamics.poseTiltX = 60;
    paint.setDynamics(dynamics);
    QVERIFY(!changes());
    dynamics.shapeEnabled = true;
    dynamics.brushProjection = true;
    paint.setDynamics(dynamics);
    QVERIFY(changes());
}

void BristleBrushesTest::importedBristlePresetApplies()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    const auto u32 = [](quint32 value) {
        QByteArray bytes(4, '\0');
        qToBigEndian(value, bytes.data());
        return bytes;
    };
    // An empty length marks a four-character code; others carry their length.
    const auto id = [&u32](const QByteArray& name) {
        return name.size() == 4 ? u32(0) + name : u32(quint32(name.size())) + name;
    };
    const auto percent = [&](const QByteArray& name, double value) {
        QByteArray bytes(8, '\0');
        qToBigEndian(value, bytes.data());
        return id(name) + "UntF#Prc" + bytes;
    };
    const auto integer = [&](const QByteArray& name, int value) {
        return id(name) + "long" + u32(quint32(value));
    };
    const auto text = [&u32](const QString& value) {
        QByteArray bytes = u32(quint32(value.size() + 1));
        for (const QChar c : value + QChar(0)) {
            bytes.append(char(c.unicode() >> 8)).append(char(c.unicode() & 0xff));
        }
        return bytes;
    };
    const auto descriptor = [&](const QByteArray& type, const QList<QByteArray>& items) {
        return text(QString()) + id(type) + u32(quint32(items.size())) + items.join();
    };
    const QByteArray tip = descriptor(
        "dBrush", {integer("Dmtr", 36), integer("Spcn", 12), integer("Shp ", 9),
                   percent("Dnst", 31), percent("Lngt", 250), percent("thickness", 120),
                   percent("stiffness", 44)});
    const QByteArray brush = descriptor(
        "brushPreset",
        {id("Nm  ") + "TEXT" + text(QStringLiteral("Imported fan")), id("Brsh") + "Objc" + tip});
    const QByteArray desc =
        u32(16) + descriptor("null", {id("Brsh") + "VlLs" + u32(1) + "Objc" + brush});
    const QByteArray abr = QByteArray::fromHex("000a0001") + "8BIMdesc" + u32(quint32(desc.size()))
        + desc + QByteArray((4 - desc.size() % 4) % 4, '\0');

    const auto imported =
        pictura::readPresetLibrary(pictura::PresetType::Brushes, QStringLiteral("abr"), abr);
    QVERIFY2(imported.ok, qPrintable(imported.diagnostics));
    QCOMPARE(imported.rows.size(), 1);
    QCOMPARE(imported.rows.first().name, QStringLiteral("Imported fan"));
    QVERIFY(!imported.rows.first().preview.isNull());
    auto& store = pictura::PresetStore::current();
    QVERIFY(store.commitImport(pictura::PresetType::Brushes, imported, true, false));

    auto* tools = window->findChild<pictura::ToolController*>();
    auto* paint = brushOptions(*window);
    QVERIFY(tools && paint);
    pictura::BrushPresetPicker picker(tools, window.get());
    picker.choosePresetForTest(0);
    QVERIFY(paint->bristleEnabled());
    QVERIFY(paint->sampledPreset().isEmpty());
    QCOMPARE(paint->size(), 36);
    QCOMPARE(paint->spacing(), 12);
    QCOMPARE(paint->bristleShape(), 4);
    QCOMPARE(paint->bristleDensity(), 31);
    QCOMPARE(paint->bristleLength(), 250);
    QCOMPARE(paint->bristleThickness(), 120);
    QCOMPARE(paint->bristleStiffness(), 44);
    QVERIFY(store.resetAll());
}

PICTURA_QT_TEST_MAIN(BristleBrushesTest)
#include "tst_bristle_brushes.moc"
