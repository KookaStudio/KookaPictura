// The Brush panel's Texture and Dual Brush sets and the Noise, Wet Edges,
// Smoothing, and Protect Texture toggles: the pages, the padlocks, preset
// behaviour, persistence, and the stroke they reach.

#include <QtTest/QtTest>

#include "frame.h"
#include "panels/brush_panel.h"
#include "panels/brush_preset_picker.h"
#include "panels/numeric_field.h"
#include "paint_tip.h"
#include "preset_store.h"
#include "qt_test_support.h"
#include "tools.h"

#include "api/paint_bridge.h"

#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QToolButton>

namespace {

pictura::PaintOptions* brushOptions(pictura::PicturaMainWindow& frame)
{
    auto* tools = frame.findChild<pictura::ToolController*>();
    return tools ? tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush) : nullptr;
}

QListWidget* optionSets(pictura::PicturaMainWindow& frame)
{
    return frame.findChild<QListWidget*>(QStringLiteral("brushOptionSets"));
}

QListWidgetItem* row(pictura::PicturaMainWindow& frame, const QString& name)
{
    QListWidget* sets = optionSets(frame);
    if (!sets) {
        return nullptr;
    }
    for (int i = 0; i < sets->count(); ++i) {
        if (sets->item(i)->text() == name) {
            return sets->item(i);
        }
    }
    return nullptr;
}

void selectSet(pictura::PicturaMainWindow& frame, const QString& name)
{
    QListWidget* sets = optionSets(frame);
    QListWidgetItem* item = row(frame, name);
    if (sets && item) {
        sets->setCurrentItem(item);
    }
}

// The brush at its defaults, so a session saved by an earlier function does
// not leak in.
pictura::PaintOptions* freshBrush(pictura::PicturaMainWindow& frame)
{
    pictura::PaintOptions* paint = brushOptions(frame);
    if (paint) {
        paint->setDynamics(pictura::BrushDynamics{});
        paint->setNoise(false);
        paint->setSmoothing(false);
        paint->setWetEdges(false);
    }
    return paint;
}

// Type `value` into a numeric field and commit it, as a user does.
void type(pictura::NumericField* f, int value)
{
    auto* edit = f->findChild<QLineEdit*>();
    QVERIFY(edit);
    edit->selectAll();
    QTest::keyClicks(edit, QString::number(value));
    QTest::keyClick(edit, Qt::Key_Return);
}

template <typename T> T* field(pictura::PicturaMainWindow& frame, const char* name)
{
    return frame.findChild<T*>(QString::fromLatin1(name));
}

// Pixels of the panel's stroke preview that took paint (the preview paints
// white over a transparent layer).
int paintedPixels(const pictura::PaintOptions& paint)
{
    const pictura::PaintTip tip = pictura::paintTip(paint);
    const int w = 160;
    const int h = 60;
    const ::rust::Vec<std::uint8_t> rgba = pictura::brush_tip_preview(tip, w, h);
    int painted = 0;
    for (int i = 0; i < w * h; ++i) {
        if (rgba[std::size_t(i) * 4 + 3] > 0) {
            ++painted;
        }
    }
    return painted;
}

// The alpha of every pixel of the panel's stroke preview.
QByteArray previewAlpha(const pictura::PaintOptions& paint)
{
    const pictura::PaintTip tip = pictura::paintTip(paint);
    const ::rust::Vec<std::uint8_t> rgba = pictura::brush_tip_preview(tip, 160, 60);
    QByteArray alpha;
    for (std::size_t i = 3; i < rgba.size(); i += 4) {
        alpha.append(char(rgba[i]));
    }
    return alpha;
}

QByteArray word(quint16 value) { return QByteArray(1, char(value >> 8)) + char(value & 255); }
QByteArray number(quint32 value) { return word(quint16(value >> 16)) + word(quint16(value)); }
QByteArray blob(const QByteArray& value) { return number(value.size()) + value; }
QByteArray code(const QByteArray& value)
{
    return value.size() == 4 ? number(0) + value : blob(value);
}

// A native Brushes library holding one sampled brush, "Half tip": an 8 px
// square sample covering only its left half, stored at 12 px.
pictura::PresetImport halfTipLibrary()
{
    QByteArray coverage;
    for (int i = 0; i < 64; ++i) {
        coverage.append(char(i % 8 < 4 ? 255 : 0));
    }
    const auto tip = number(0) + code("samp") + number(1) + code("Dmtr") + "long" + number(12);
    const auto settings = number(0) + code("Brsh") + number(1) + code("Brsh") + "Objc" + tip;
    const auto payload = number(8) + number(8) + blob(coverage) + blob(settings);
    const auto entry = blob("Half tip") + number(0) + char(8) + payload;
    const auto bytes = QByteArray("KPPRESET\0\1", 10) + char(pictura::PresetType::Brushes)
        + number(1) + blob(entry);
    return pictura::readPresetLibrary(pictura::PresetType::Brushes, QStringLiteral("kpset"),
                                      bytes);
}

// Put "Half tip" alone in the Brushes library and return its native bytes.
QByteArray installHalfTip()
{
    auto& store = pictura::PresetStore::current();
    const auto library = halfTipLibrary();
    if (!library.ok || library.rows.isEmpty()
        || !store.commitImport(pictura::PresetType::Brushes, library, true, false)) {
        return {};
    }
    return store.rows(pictura::PresetType::Brushes).front().native;
}

const QStringList kNewRows = {
    QStringLiteral("Texture"),   QStringLiteral("Dual Brush"), QStringLiteral("Noise"),
    QStringLiteral("Wet Edges"), QStringLiteral("Smoothing"),  QStringLiteral("Protect Texture"),
};

} // namespace

class BrushTextureDualTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void everySetRowIsLive();
    void texturePageWritesTheModel();
    void eachTipGatesTheDepthVariance();
    void dualPageWritesTheModel();
    void toggleRowsFollowThePaintOptions();
    void textureAndDualLocksSurvivePreset();
    void unlockedTextureAndDualFollowPreset();
    void protectTextureKeepsPatternAndScale();
    void newSetsRoundTrip();
    void setsReachTheStroke();
    void librarySampledTipBecomesSecondary();
    void sampledSecondaryTipReachesThePreview();
    void removedSampledTipStaysListed();
    void cleanup();

private:
    pictura::test::ScopedStateHome stateHome_;
};

void BrushTextureDualTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
}

void BrushTextureDualTest::everySetRowIsLive()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    QVERIFY(freshBrush(*window));
    auto* pages = window->findChild<QStackedWidget*>(QStringLiteral("brushDynamicsPages"));
    QVERIFY(pages);
    for (const QString& name : kNewRows) {
        QListWidgetItem* item = row(*window, name);
        QVERIFY2(item, qPrintable(name));
        QVERIFY2(item->flags() & Qt::ItemIsEnabled, qPrintable(name));
        QVERIFY2(item->flags() & Qt::ItemIsUserCheckable, qPrintable(name));
        QVERIFY2(!item->toolTip().contains(QStringLiteral("not implemented")), qPrintable(name));
        selectSet(*window, name);
        QCOMPARE(pages->currentIndex(), optionSets(*window)->row(item));
        const auto labels = pages->currentWidget()->findChildren<QLabel*>();
        for (const QLabel* label : labels) {
            QVERIFY2(!label->text().contains(QStringLiteral("not implemented")),
                     qPrintable(name));
        }
    }
    // Only the option sets carry a padlock; the toggles do not.
    auto* lock = field<QToolButton>(*window, "brushSetLock");
    QVERIFY(lock);
    selectSet(*window, QStringLiteral("Texture"));
    QVERIFY(lock->isEnabled());
    selectSet(*window, QStringLiteral("Dual Brush"));
    QVERIFY(lock->isEnabled());
    selectSet(*window, QStringLiteral("Noise"));
    QVERIFY(!lock->isEnabled());
}

void BrushTextureDualTest::texturePageWritesTheModel()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    auto* paint = freshBrush(*window);
    QVERIFY(paint);
    selectSet(*window, QStringLiteral("Texture"));
    row(*window, QStringLiteral("Texture"))->setCheckState(Qt::Checked);
    QVERIFY(paint->dynamics().textureEnabled);

    auto* pattern = field<QComboBox>(*window, "dynTexturePattern");
    auto* mode = field<QComboBox>(*window, "dynTextureMode");
    auto* invert = field<QCheckBox>(*window, "dynTextureInvert");
    auto* scale = field<pictura::NumericField>(*window, "dynTextureScale");
    auto* depth = field<pictura::NumericField>(*window, "dynTextureDepth");
    auto* contrast = field<pictura::NumericField>(*window, "dynTextureContrast");
    QVERIFY(pattern && mode && invert && scale && depth && contrast);
    QVERIFY(pattern->count() >= 8);
    QCOMPARE(mode->count(), 10);
    QCOMPARE(mode->itemText(9), QStringLiteral("Height"));

    pattern->setCurrentIndex(3);
    mode->setCurrentIndex(1);
    invert->setChecked(true);
    type(scale, 250);
    type(depth, 40);
    type(contrast, -150);
    const pictura::BrushDynamics d = paint->dynamics();
    QCOMPARE(d.texturePattern, 3);
    QCOMPARE(d.textureMode, 1);
    QVERIFY(d.textureInvert);
    QCOMPARE(d.textureScale, 250);
    QCOMPARE(d.textureDepth, 40);
    QCOMPARE(d.textureContrast, -150);
}

void BrushTextureDualTest::eachTipGatesTheDepthVariance()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    auto* paint = freshBrush(*window);
    QVERIFY(paint);
    selectSet(*window, QStringLiteral("Texture"));
    auto* eachTip = field<QCheckBox>(*window, "dynTextureEachTip");
    auto* minDepth = field<pictura::NumericField>(*window, "dynTextureMinDepth");
    auto* jitter = field<pictura::NumericField>(*window, "dynTextureDepthJitter");
    auto* control = field<QComboBox>(*window, "dynTextureDepthControl");
    QVERIFY(eachTip && minDepth && jitter && control);
    QVERIFY(!eachTip->isChecked());
    QVERIFY(!minDepth->isEnabled());
    QVERIFY(!jitter->isEnabled());
    QVERIFY(!control->isEnabled());
    eachTip->setChecked(true);
    QVERIFY(paint->dynamics().textureEachTip);
    QVERIFY(minDepth->isEnabled());
    QVERIFY(jitter->isEnabled());
    QVERIFY(control->isEnabled());
    control->setCurrentIndex(2);
    QCOMPARE(paint->dynamics().textureDepthControl, 2);
}

void BrushTextureDualTest::dualPageWritesTheModel()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    auto* paint = freshBrush(*window);
    QVERIFY(paint);
    selectSet(*window, QStringLiteral("Dual Brush"));
    row(*window, QStringLiteral("Dual Brush"))->setCheckState(Qt::Checked);
    QVERIFY(paint->dynamics().dualEnabled);

    auto* mode = field<QComboBox>(*window, "dynDualMode");
    auto* tip = field<QComboBox>(*window, "dynDualTip");
    auto* size = field<pictura::NumericField>(*window, "dynDualSize");
    auto* count = field<pictura::NumericField>(*window, "dynDualCount");
    auto* bothAxes = field<QCheckBox>(*window, "dynDualBothAxes");
    QVERIFY(mode && tip && size && count && bothAxes);
    auto* flip = field<QCheckBox>(*window, "dynDualFlip");
    auto* useSampleSize = field<QPushButton>(*window, "dynDualUseSampleSize");
    QVERIFY(flip && useSampleSize);
    QCOMPARE(mode->count(), 8);
    QVERIFY(!useSampleSize->isEnabled());

    const int soft = tip->findText(QStringLiteral("Soft Round 45"));
    QVERIFY(soft >= 0);
    tip->setCurrentIndex(soft);
    QCOMPARE(paint->dynamics().dualSize, 45);
    QCOMPARE(paint->dynamics().dualHardness, 0);
    type(size, 44);
    QCOMPARE(paint->dynamics().dualSize, 44);
    QCOMPARE(tip->currentIndex(), -1);
    mode->setCurrentIndex(6);
    type(count, 5);
    bothAxes->setChecked(true);
    flip->setChecked(true);
    const pictura::BrushDynamics d = paint->dynamics();
    QCOMPARE(d.dualMode, 6);
    QCOMPARE(d.dualCount, 5);
    QVERIFY(d.dualBothAxes);
    QVERIFY(d.dualFlip);
    QVERIFY(d.dualTip.isEmpty());
    QVERIFY(!useSampleSize->isEnabled());
}

void BrushTextureDualTest::toggleRowsFollowThePaintOptions()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    auto* paint = freshBrush(*window);
    QVERIFY(paint);
    row(*window, QStringLiteral("Noise"))->setCheckState(Qt::Checked);
    row(*window, QStringLiteral("Smoothing"))->setCheckState(Qt::Checked);
    row(*window, QStringLiteral("Wet Edges"))->setCheckState(Qt::Checked);
    row(*window, QStringLiteral("Protect Texture"))->setCheckState(Qt::Checked);
    QVERIFY(paint->noise());
    QVERIFY(paint->smoothing());
    QVERIFY(paint->wetEdges());
    QVERIFY(paint->dynamics().protectTexture);

    paint->setWetEdges(false);
    paint->setNoise(false);
    QCOMPARE(row(*window, QStringLiteral("Wet Edges"))->checkState(), Qt::Unchecked);
    QCOMPARE(row(*window, QStringLiteral("Noise"))->checkState(), Qt::Unchecked);
    QCOMPARE(row(*window, QStringLiteral("Smoothing"))->checkState(), Qt::Checked);
}

void BrushTextureDualTest::textureAndDualLocksSurvivePreset()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    auto* paint = freshBrush(*window);
    auto* tools = window->findChild<pictura::ToolController*>();
    QVERIFY(paint && tools);
    pictura::BrushDynamics d = paint->dynamics();
    d.textureEnabled = true;
    d.texturePattern = 5;
    d.textureDepth = 33;
    d.dualEnabled = true;
    d.dualSize = 9;
    paint->setDynamics(d);

    auto* lock = field<QToolButton>(*window, "brushSetLock");
    QVERIFY(lock);
    selectSet(*window, QStringLiteral("Texture"));
    lock->click();
    selectSet(*window, QStringLiteral("Dual Brush"));
    lock->click();
    QVERIFY(paint->dynamics().lockTexture);
    QVERIFY(paint->dynamics().lockDual);
    QVERIFY(!row(*window, QStringLiteral("Texture"))->icon().isNull());

    pictura::BrushPresetPicker picker(tools, window.get());
    picker.choosePresetForTest(0);
    const pictura::BrushDynamics after = paint->dynamics();
    QVERIFY(after.textureEnabled);
    QCOMPARE(after.texturePattern, 5);
    QCOMPARE(after.textureDepth, 33);
    QVERIFY(after.dualEnabled);
    QCOMPARE(after.dualSize, 9);
}

void BrushTextureDualTest::unlockedTextureAndDualFollowPreset()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    auto* paint = freshBrush(*window);
    auto* tools = window->findChild<pictura::ToolController*>();
    QVERIFY(paint && tools);
    pictura::BrushDynamics d = paint->dynamics();
    d.textureEnabled = true;
    d.texturePattern = 5;
    d.textureScale = 300;
    d.textureDepth = 33;
    d.dualEnabled = true;
    paint->setDynamics(d);

    pictura::BrushPresetPicker picker(tools, window.get());
    picker.choosePresetForTest(0);
    const pictura::BrushDynamics after = paint->dynamics();
    QVERIFY(!after.textureEnabled);
    QCOMPARE(after.texturePattern, 0);
    QCOMPARE(after.textureScale, 100);
    QCOMPARE(after.textureDepth, 100);
    QVERIFY(!after.dualEnabled);
}

void BrushTextureDualTest::protectTextureKeepsPatternAndScale()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    auto* paint = freshBrush(*window);
    auto* tools = window->findChild<pictura::ToolController*>();
    QVERIFY(paint && tools);
    pictura::BrushDynamics d = paint->dynamics();
    d.textureEnabled = true;
    d.texturePattern = 6;
    d.textureScale = 300;
    d.textureDepth = 33;
    d.protectTexture = true;
    paint->setDynamics(d);

    pictura::BrushPresetPicker picker(tools, window.get());
    picker.choosePresetForTest(0);
    const pictura::BrushDynamics after = paint->dynamics();
    QVERIFY(!after.textureEnabled);
    QCOMPARE(after.texturePattern, 6);
    QCOMPARE(after.textureScale, 300);
    QCOMPARE(after.textureDepth, 100);
    QVERIFY(after.protectTexture);
}

void BrushTextureDualTest::newSetsRoundTrip()
{
    {
        auto window = pictura::test::makeMainWindow();
        QVERIFY(window);
        auto* paint = freshBrush(*window);
        QVERIFY(paint);
        pictura::BrushDynamics d = paint->dynamics();
        d.textureEnabled = true;
        d.texturePattern = 4;
        d.textureInvert = true;
        d.textureScale = 150;
        d.textureEachTip = true;
        d.textureMode = 7;
        d.textureDepth = 60;
        d.textureMinDepth = 20;
        d.textureDepthJitter = 45;
        d.textureDepthControl = 2;
        d.textureBrightness = -30;
        d.textureContrast = 80;
        d.protectTexture = true;
        d.dualEnabled = true;
        d.dualMode = 3;
        d.dualSize = 13;
        d.dualHardness = 0;
        d.dualSpacing = 120;
        d.dualScatter = 300;
        d.dualBothAxes = true;
        d.dualCount = 4;
        d.dualFlip = true;
        d.dualTip = QByteArray("\x00\x01tip bytes\xff", 12);
        d.dualTipName = QStringLiteral("Saved tip");
        paint->setDynamics(d);
        paint->setNoise(true);
        paint->setSmoothing(true);
        window->saveSession();
    }

    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    auto* paint = brushOptions(*window);
    QVERIFY(paint);
    const pictura::BrushDynamics d = paint->dynamics();
    QVERIFY(d.textureEnabled);
    QCOMPARE(d.texturePattern, 4);
    QVERIFY(d.textureInvert);
    QCOMPARE(d.textureScale, 150);
    QVERIFY(d.textureEachTip);
    QCOMPARE(d.textureMode, 7);
    QCOMPARE(d.textureDepth, 60);
    QCOMPARE(d.textureMinDepth, 20);
    QCOMPARE(d.textureDepthJitter, 45);
    QCOMPARE(d.textureDepthControl, 2);
    QCOMPARE(d.textureBrightness, -30);
    QCOMPARE(d.textureContrast, 80);
    QVERIFY(d.protectTexture);
    QVERIFY(d.dualEnabled);
    QCOMPARE(d.dualMode, 3);
    QCOMPARE(d.dualSize, 13);
    QCOMPARE(d.dualHardness, 0);
    QCOMPARE(d.dualSpacing, 120);
    QCOMPARE(d.dualScatter, 300);
    QVERIFY(d.dualBothAxes);
    QCOMPARE(d.dualCount, 4);
    QVERIFY(d.dualFlip);
    QCOMPARE(d.dualTip, QByteArray("\x00\x01tip bytes\xff", 12));
    QCOMPARE(d.dualTipName, QStringLiteral("Saved tip"));
    QVERIFY(paint->noise());
    QVERIFY(paint->smoothing());
}

void BrushTextureDualTest::setsReachTheStroke()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    auto* paint = freshBrush(*window);
    QVERIFY(paint);
    paint->setSize(20);
    paint->setHardness(100);
    const int plain = paintedPixels(*paint);
    QVERIFY(plain > 0);

    pictura::BrushDynamics d = paint->dynamics();
    d.dualEnabled = true;
    d.dualSize = 5;
    d.dualSpacing = 400;
    paint->setDynamics(d);
    const int dual = paintedPixels(*paint);
    QVERIFY2(dual > 0 && dual < plain / 2,
             qPrintable(QStringLiteral("dual %1 of %2").arg(dual).arg(plain)));

    d.dualEnabled = false;
    d.textureEnabled = true;
    d.textureContrast = 150;
    d.textureBrightness = -50;
    paint->setDynamics(d);
    const int textured = paintedPixels(*paint);
    QVERIFY2(textured > 0 && textured < plain,
             qPrintable(QStringLiteral("textured %1 of %2").arg(textured).arg(plain)));

    d.textureEnabled = false;
    paint->setDynamics(d);
    QCOMPARE(paintedPixels(*paint), plain);
}

void BrushTextureDualTest::librarySampledTipBecomesSecondary()
{
    const QByteArray native = installHalfTip();
    QVERIFY(!native.isEmpty());
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    auto* paint = freshBrush(*window);
    QVERIFY(paint);
    selectSet(*window, QStringLiteral("Dual Brush"));
    auto* tip = field<QComboBox>(*window, "dynDualTip");
    auto* size = field<pictura::NumericField>(*window, "dynDualSize");
    auto* useSampleSize = field<QPushButton>(*window, "dynDualUseSampleSize");
    QVERIFY(tip && size && useSampleSize);

    const int half = tip->findText(QStringLiteral("Half tip"));
    QVERIFY(half >= 0);
    QVERIFY(tip->findText(QStringLiteral("Soft Round 45")) >= 0);
    tip->setCurrentIndex(half);
    QCOMPARE(paint->dynamics().dualTip, native);
    QCOMPARE(paint->dynamics().dualTipName, QStringLiteral("Half tip"));
    QCOMPARE(paint->dynamics().dualSize, 12);
    QVERIFY(useSampleSize->isEnabled());

    type(size, 30);
    QCOMPARE(paint->dynamics().dualSize, 30);
    QCOMPARE(tip->currentIndex(), half);
    useSampleSize->click();
    QCOMPARE(paint->dynamics().dualSize, 8);

    tip->setCurrentIndex(tip->findText(QStringLiteral("Hard Round 13")));
    QVERIFY(paint->dynamics().dualTip.isEmpty());
    QVERIFY(paint->dynamics().dualTipName.isEmpty());
    QCOMPARE(paint->dynamics().dualSize, 13);
    QVERIFY(!useSampleSize->isEnabled());
}

void BrushTextureDualTest::sampledSecondaryTipReachesThePreview()
{
    const QByteArray native = installHalfTip();
    QVERIFY(!native.isEmpty());
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    auto* paint = freshBrush(*window);
    QVERIFY(paint);
    paint->setSize(20);
    paint->setHardness(100);
    pictura::BrushDynamics d = paint->dynamics();
    d.dualEnabled = true;
    d.dualSize = 16;
    d.dualSpacing = 100;
    paint->setDynamics(d);
    const QByteArray round = previewAlpha(*paint);

    d.dualTip = native;
    paint->setDynamics(d);
    const QByteArray sampled = previewAlpha(*paint);
    QVERIFY(sampled != round);
    QVERIFY(sampled.count(char(0)) < sampled.size());

    d.dualFlip = true;
    paint->setDynamics(d);
    QVERIFY(previewAlpha(*paint) != sampled);
}

void BrushTextureDualTest::removedSampledTipStaysListed()
{
    const QByteArray native = installHalfTip();
    QVERIFY(!native.isEmpty());
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    auto* paint = freshBrush(*window);
    QVERIFY(paint);
    selectSet(*window, QStringLiteral("Dual Brush"));
    auto* tip = field<QComboBox>(*window, "dynDualTip");
    QVERIFY(tip);
    tip->setCurrentIndex(tip->findText(QStringLiteral("Half tip")));
    QCOMPARE(paint->dynamics().dualTip, native);

    QVERIFY(pictura::PresetStore::current().reset(pictura::PresetType::Brushes, true));
    QCOMPARE(tip->currentText(), QStringLiteral("Half tip"));
    QCOMPARE(paint->dynamics().dualTip, native);
}

void BrushTextureDualTest::cleanup()
{
    pictura::PresetStore::current().reset(pictura::PresetType::Brushes, true);
}

PICTURA_QT_TEST_MAIN(BrushTextureDualTest)
#include "tst_brush_texture_dual.moc"
