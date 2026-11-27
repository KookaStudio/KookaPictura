#include <QtTest/QtTest>

#include "api/document_bridge.h"
#include "options_bar.h"
#include "qt_test_support.h"
#include "selftest_paint_fixture.h"

#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QStackedWidget>

class HealingOptionsTest : public QObject {
    Q_OBJECT
private slots:
    void controls();
    void sampleThenPaint();
    void unsupportedDepth();
    void patternSource();
    void patternFailure();
    void cloneSourcePrecedence();
    void sourceLifetime();
    void sourceCompatibility();
    void replacedSourceRefuses();
    void deeperSourceRefuses();
    void unsupportedNativeOptions();
    void spotSampleAll();
    void sampleScopes();
    void alignedStrokes();
    void sourceLimit();
private:
    pictura::test::ScopedStateHome stateHome_;
};

void HealingOptionsTest::controls()
{
    QVERIFY(stateHome_.isValid());
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QImage seed(64, 64, QImage::Format_RGB32);
    seed.fill(Qt::white);
    paint_fixture::Fixture f(*frame, seed, QStringLiteral("healing_options_controls"));
    QVERIFY(f.ok());
    auto* bar = frame->findChild<pictura::OptionsBar*>(QStringLiteral("optionsBar"));
    QVERIFY(bar);
    auto* stack = bar->findChild<QStackedWidget*>();
    QVERIFY(stack);
    frame->setActiveTool(pictura::ToolId::SpotHealingBrush);
    QWidget* spot = stack->currentWidget();
    auto* spotMode = spot->findChild<QComboBox*>(QStringLiteral("optionsSpotHealingMode"));
    auto* all = spot->findChild<QCheckBox*>(QStringLiteral("optionsSpotHealingSampleAll"));
    QVERIFY(spotMode && all);
    for (const char* name : {"Normal", "Replace", "Multiply", "Screen", "Darken", "Lighten", "Color", "Luminosity"}) {
        QVERIFY2(spotMode->findText(QString::fromLatin1(name)) >= 0, name);
    }
    spotMode->setCurrentIndex(1);
    all->setChecked(true);
    frame->setActiveTool(pictura::ToolId::HealingBrush);
    QWidget* heal = stack->currentWidget();
    auto* mode = heal->findChild<QComboBox*>(QStringLiteral("optionsHealingMode"));
    auto* source = heal->findChild<QComboBox*>(QStringLiteral("optionsHealingSource"));
    auto* sample = heal->findChild<QComboBox*>(QStringLiteral("optionsHealingSample"));
    auto* ignore = heal->findChild<QCheckBox*>(QStringLiteral("optionsHealingIgnoreAdjustments"));
    QVERIFY(mode && source && sample && ignore);
    QVERIFY(!ignore->isEnabled());
    sample->setCurrentIndex(2);
    QVERIFY(ignore->isEnabled());
    ignore->setChecked(true);
    sample->setCurrentIndex(1);
    QVERIFY(!ignore->isEnabled());
    for (const char* name : {"Normal", "Replace", "Multiply", "Screen", "Darken", "Lighten", "Color", "Luminosity"}) {
        QVERIFY2(mode->findText(QString::fromLatin1(name)) >= 0, name);
    }
    mode->setCurrentIndex(2);
    frame->setActiveTool(pictura::ToolId::SpotHealingBrush);
    QCOMPARE(spotMode->currentIndex(), 1);
    QVERIFY(all->isChecked());
    frame->setActiveTool(pictura::ToolId::HealingBrush);
    QCOMPARE(mode->currentIndex(), 2);
}

void HealingOptionsTest::sampleThenPaint()
{
    QVERIFY(stateHome_.isValid());
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QImage seed(64, 64, QImage::Format_RGB32);
    seed.fill(Qt::white);
    paint_fixture::Fixture f(*frame, seed, QStringLiteral("healing_sample_then_paint"));
    QVERIFY(f.ok());
    frame->setActiveTool(pictura::ToolId::HealingBrush);
    const int before = f.view->history_index();
    f.drag({QPointF(40, 30)});
    QCOMPARE(f.view->history_index(), before);
    f.drag({QPointF(10, 10)}, Qt::AltModifier);
    f.drag({QPointF(40, 30)});
    QVERIFY(f.committedOnce(before, "Healing Brush"));
}

void HealingOptionsTest::unsupportedDepth()
{
    QVERIFY(stateHome_.isValid());
    for (int depth : {16, 32}) {
        for (auto tool : {pictura::ToolId::SpotHealingBrush, pictura::ToolId::HealingBrush}) {
            auto frame = pictura::test::makeMainWindow();
            QVERIFY(frame);
            QImage seed(40, 40, QImage::Format_RGB32);
            seed.fill(Qt::white);
            paint_fixture::Fixture f(*frame, seed, QStringLiteral("healing_depth"));
            QVERIFY(f.ok());
            QVERIFY(pictura::create_document(*f.view, 40, 40, QStringLiteral("rgb"), depth,
                                             0xffffffu, false, 72.0, false));
            frame->setActiveTool(tool);
            if (tool == pictura::ToolId::HealingBrush) {
                f.drag({QPointF(8, 8)}, Qt::AltModifier);
            }
            const int before = f.view->history_index();
            const QRgb pixel = f.view->sample_argb(20, 20);
            QSignalSpy refused(f.tools, &pictura::ToolController::pixelEditRefused);
            f.drag({QPointF(20, 20)});
            QCOMPARE(f.view->history_index(), before);
            QCOMPARE(f.view->sample_argb(20, 20), pixel);
            QVERIFY(!refused.isEmpty());
        }
    }
}

void HealingOptionsTest::patternSource()
{
    QVERIFY(stateHome_.isValid());
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QImage seed(64, 64, QImage::Format_RGB32);
    seed.fill(Qt::white);
    paint_fixture::Fixture f(*frame, seed, QStringLiteral("healing_pattern"));
    QVERIFY(f.ok());
    frame->setActiveTool(pictura::ToolId::HealingBrush);
    auto* source = frame->findChild<QComboBox*>(QStringLiteral("optionsHealingSource"));
    auto* pattern = frame->findChild<QComboBox*>(QStringLiteral("optionsHealingPattern"));
    QVERIFY(source && pattern);
    source->setCurrentIndex(1);
    QVERIFY(pattern->count() > 0);
    pattern->setCurrentIndex(0);
    const int before = f.view->history_index();
    QList<QRgb> original;
    for (int y = 24; y < 36; ++y)
        for (int x = 24; x < 36; ++x)
            original.append(f.view->sample_argb(x, y));
    f.drag({QPointF(30, 30)});
    QVERIFY(f.committedOnce(before, "Healing Brush"));
    QList<QRgb> healed;
    for (int y = 24; y < 36; ++y)
        for (int x = 24; x < 36; ++x)
            healed.append(f.view->sample_argb(x, y));
    QVERIFY(healed != original);
    QVERIFY(f.view->undo());
    QCOMPARE(f.view->history_index(), before);
    QList<QRgb> restored;
    for (int y = 24; y < 36; ++y)
        for (int x = 24; x < 36; ++x)
            restored.append(f.view->sample_argb(x, y));
    QCOMPARE(restored, original);
}

void HealingOptionsTest::patternFailure()
{
    QVERIFY(stateHome_.isValid());
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QImage seed(64, 64, QImage::Format_RGB32);
    seed.fill(Qt::white);
    paint_fixture::Fixture f(*frame, seed, QStringLiteral("healing_no_pattern"));
    QVERIFY(f.ok());
    frame->setActiveTool(pictura::ToolId::HealingBrush);
    auto* source = frame->findChild<QComboBox*>(QStringLiteral("optionsHealingSource"));
    auto* pattern = frame->findChild<QComboBox*>(QStringLiteral("optionsHealingPattern"));
    QVERIFY(source && pattern);
    source->setCurrentIndex(1);
    pattern->setCurrentIndex(-1);
    const int before = f.view->history_index();
    const QRgb pixel = f.view->sample_argb(30, 30);
    QSignalSpy refused(f.tools, &pictura::ToolController::pixelEditRefused);
    f.drag({QPointF(30, 30)});
    QCOMPARE(f.view->history_index(), before);
    QCOMPARE(f.view->sample_argb(30, 30), pixel);
    QVERIFY(!refused.isEmpty());
}

void HealingOptionsTest::cloneSourcePrecedence()
{
    QVERIFY(stateHome_.isValid());
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QImage image(64, 64, QImage::Format_RGB32);
    image.fill(Qt::white);
    paint_fixture::Fixture f(*frame, image, QStringLiteral("healing_clone_source"));
    QVERIFY(f.ok());
    frame->setActiveTool(pictura::ToolId::HealingBrush);
    const int before = f.view->history_index();
    f.drag({QPointF(10, 10)}, Qt::AltModifier);
    QCOMPARE(f.view->history_index(), before);
    f.drag({QPointF(40, 30)});
    QVERIFY(f.committedOnce(before, "Healing Brush"));
}

void HealingOptionsTest::sourceLifetime()
{
    QVERIFY(stateHome_.isValid());
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QImage source(64, 64, QImage::Format_RGB32);
    source.fill(Qt::white);
    for (int y = 4; y < 20; ++y)
        for (int x = 4; x < 20; ++x)
            if ((x + y) % 2 == 0) source.setPixel(x, y, qRgb(30, 30, 30));
    paint_fixture::Fixture a(*frame, source, QStringLiteral("healing_source_document"));
    QVERIFY(a.ok());
    frame->setActiveTool(pictura::ToolId::HealingBrush);
    a.drag({QPointF(12, 12)}, Qt::AltModifier);
    QImage destination(64, 64, QImage::Format_RGB32);
    destination.fill(Qt::white);
    paint_fixture::Fixture b(*frame, destination, QStringLiteral("healing_target_document"));
    QVERIFY(b.ok());
    frame->setActiveTool(pictura::ToolId::HealingBrush);
    const int before = b.view->history_index();
    b.drag({QPointF(40, 40)});
    QVERIFY(b.committedOnce(before, "Healing Brush"));
    bool hasTexture = false;
    for (int y = 36; y < 44; ++y)
        for (int x = 36; x < 44; ++x)
            hasTexture |= b.view->sample_argb(x, y) != qRgb(255, 255, 255);
    QVERIFY(hasTexture);
    QVERIFY(frame->closeDocument(a.doc, false));
    const int after = b.view->history_index();
    QSignalSpy refused(b.tools, &pictura::ToolController::pixelEditRefused);
    b.drag({QPointF(45, 45)});
    QCOMPARE(b.view->history_index(), after);
    QVERIFY(!refused.isEmpty());
}

void HealingOptionsTest::sourceCompatibility()
{
    QVERIFY(stateHome_.isValid());
    for (const QString& mode : {QStringLiteral("grayscale"), QStringLiteral("cmyk")}) {
        auto frame = pictura::test::makeMainWindow();
        QVERIFY(frame);
        QImage image(64, 64, QImage::Format_RGB32);
        image.fill(Qt::white);
        paint_fixture::Fixture a(*frame, image, QStringLiteral("healing_different_source"));
        QVERIFY(a.ok());
        QVERIFY(pictura::create_document(*a.view, 64, 64, mode, 8,
                                         0xffffffu, false, 72.0, false));
        frame->setActiveTool(pictura::ToolId::HealingBrush);
        a.drag({QPointF(12, 12)}, Qt::AltModifier);
        paint_fixture::Fixture b(*frame, image, QStringLiteral("healing_different_target"));
        QVERIFY(b.ok());
        frame->setActiveTool(pictura::ToolId::HealingBrush);
        const int before = b.view->history_index();
        const QRgb pixel = b.view->sample_argb(40, 40);
        QSignalSpy refused(b.tools, &pictura::ToolController::pixelEditRefused);
        b.drag({QPointF(40, 40)});
        QCOMPARE(b.view->history_index(), before);
        QCOMPARE(b.view->sample_argb(40, 40), pixel);
        QVERIFY(!refused.isEmpty());
    }
}

void HealingOptionsTest::unsupportedNativeOptions()
{
    QVERIFY(stateHome_.isValid());
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QImage image(64, 64, QImage::Format_RGB32);
    image.fill(Qt::white);
    paint_fixture::Fixture f(*frame, image, QStringLiteral("healing_native_refusal"));
    QVERIFY(f.ok());
    QVERIFY(pictura::create_document(*f.view, 64, 64, QStringLiteral("cmyk"), 8,
                                     0xffffffu, false, 72.0, false));
    const QString layer = f.view->add_layer_in(QString());
    QVERIFY(!layer.isEmpty());
    f.view->set_active_layer(layer);
    frame->setActiveTool(pictura::ToolId::SpotHealingBrush);
    auto* all = frame->findChild<QCheckBox*>(QStringLiteral("optionsSpotHealingSampleAll"));
    auto* mode = frame->findChild<QComboBox*>(QStringLiteral("optionsSpotHealingMode"));
    QVERIFY(all && mode);
    const int before = f.view->history_index();
    const QRgb pixel = f.view->sample_argb(30, 30);
    QSignalSpy refused(f.tools, &pictura::ToolController::pixelEditRefused);
    all->setChecked(true);
    f.drag({QPointF(30, 30)});
    QCOMPARE(f.view->history_index(), before);
    QCOMPARE(f.view->sample_argb(30, 30), pixel);
    QVERIFY(!refused.isEmpty());
    refused.clear();
    all->setChecked(false);
    mode->setCurrentIndex(2);
    f.drag({QPointF(30, 30)});
    QCOMPARE(f.view->history_index(), before);
    QCOMPARE(f.view->sample_argb(30, 30), pixel);
    QVERIFY(!refused.isEmpty());
}

void HealingOptionsTest::spotSampleAll()
{
    QVERIFY(stateHome_.isValid());
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QImage image(64, 64, QImage::Format_RGB32);
    image.fill(Qt::white);
    for (int y = 29; y < 35; ++y)
        for (int x = 29; x < 35; ++x) image.setPixel(x, y, qRgb(0, 0, 0));
    paint_fixture::Fixture f(*frame, image, QStringLiteral("healing_spot_all"));
    QVERIFY(f.ok());
    const QString target = f.view->add_layer_in(QString());
    QVERIFY(!target.isEmpty());
    f.view->set_active_layer(target);
    frame->setActiveTool(pictura::ToolId::SpotHealingBrush);
    auto* all = frame->findChild<QCheckBox*>(QStringLiteral("optionsSpotHealingSampleAll"));
    QVERIFY(all);
    auto* paint = f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::SpotHealingBrush);
    QVERIFY(paint);
    paint->setSize(10);
    paint->setHardness(100);
    all->setChecked(false);
    const int before = f.view->history_index();
    f.drag({QPointF(32, 32)});
    QCOMPARE(f.view->sample_argb(32, 32), qRgb(0, 0, 0));
    if (f.view->history_index() != before) QVERIFY(f.view->undo());
    all->setChecked(true);
    const int next = f.view->history_index();
    f.drag({QPointF(32, 32)});
    QVERIFY(f.committedOnce(next, "Spot Healing Brush"));
    QVERIFY(qRed(f.view->sample_argb(32, 32)) > 220);
}

void HealingOptionsTest::sampleScopes()
{
    QVERIFY(stateHome_.isValid());
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QImage image(64, 64, QImage::Format_RGB32);
    image.fill(Qt::white);
    for (int y = 5; y < 20; ++y)
        for (int x = 5; x < 20; ++x)
            if ((x + y) % 2 == 0) image.setPixel(x, y, qRgb(40, 40, 40));
    paint_fixture::Fixture f(*frame, image, QStringLiteral("healing_sample_scopes"));
    QVERIFY(f.ok());
    const QString target = f.view->add_layer_in(QString());
    QVERIFY(!target.isEmpty());
    const QString upper = f.view->add_layer_in(QString());
    QVERIFY(!upper.isEmpty());
    f.view->set_active_layer(upper);
    QVERIFY(f.view->begin_paint(0xffff0000u, 0xffffffffu, 6, 100, 100, 0, 100, 100, 25,
                                QStringLiteral("normal"), false, false));
    QVERIFY(f.view->paint_dab(12.0, 12.0, 1.0));
    QVERIFY(f.view->end_paint());
    f.view->set_active_layer(target);
    frame->setActiveTool(pictura::ToolId::HealingBrush);
    auto* sample = frame->findChild<QComboBox*>(QStringLiteral("optionsHealingSample"));
    QVERIFY(sample);
    f.drag({QPointF(12, 12)}, Qt::AltModifier);
    const int before = f.view->history_index();
    sample->setCurrentIndex(0);
    f.drag({QPointF(40, 40)});
    const QRgb activeOnly = f.view->sample_argb(40, 40);
    if (f.view->history_index() != before) QVERIFY(f.view->undo());
    sample->setCurrentIndex(1);
    f.drag({QPointF(40, 40)});
    QVERIFY(f.committedOnce(before, "Healing Brush"));
    bool hasTexture = false;
    for (int y = 37; y < 44; ++y)
        for (int x = 37; x < 44; ++x)
            hasTexture |= f.view->sample_argb(x, y) != qRgb(255, 255, 255);
    QVERIFY(hasTexture);
    QList<QRgb> below;
    for (int y = 37; y < 44; ++y)
        for (int x = 37; x < 44; ++x) below.append(f.view->sample_argb(x, y));
    QCOMPARE(activeOnly, qRgb(255, 255, 255));
    QVERIFY(f.view->undo());
    sample->setCurrentIndex(2);
    f.drag({QPointF(40, 40)});
    QVERIFY(f.committedOnce(before, "Healing Brush"));
    QList<QRgb> all;
    for (int y = 37; y < 44; ++y)
        for (int x = 37; x < 44; ++x) all.append(f.view->sample_argb(x, y));
    QVERIFY(all != below);
}

void HealingOptionsTest::alignedStrokes()
{
    QVERIFY(stateHome_.isValid());
    auto repair = [](bool keepAligned) {
        auto frame = pictura::test::makeMainWindow();
        if (!frame) return QList<QRgb>();
        QImage image(64, 64, QImage::Format_RGB32);
        image.fill(Qt::white);
        for (int y = 4; y < 26; ++y)
            for (int x = 4; x < 26; ++x)
                if ((x + 2 * y) % 4 == 0) image.setPixel(x, y, qRgb(20, 20, 20));
        paint_fixture::Fixture f(*frame, image, QStringLiteral("healing_aligned"));
        if (!f.ok()) return QList<QRgb>();
        frame->setActiveTool(pictura::ToolId::HealingBrush);
        auto* aligned = frame->findChild<QCheckBox*>(QStringLiteral("optionsHealingAligned"));
        if (!aligned) return QList<QRgb>();
        aligned->setChecked(keepAligned);
        f.drag({QPointF(8, 8)}, Qt::AltModifier);
        f.drag({QPointF(30, 30)});
        f.drag({QPointF(40, 40)});
        QList<QRgb> pixels;
        for (int y = 36; y < 44; ++y)
            for (int x = 36; x < 44; ++x) pixels.append(f.view->sample_argb(x, y));
        return pixels;
    };
    const auto aligned = repair(true);
    const auto unaligned = repair(false);
    QVERIFY(!aligned.isEmpty());
    QVERIFY(aligned != unaligned);
}

void HealingOptionsTest::sourceLimit()
{
    QVERIFY(stateHome_.isValid());
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QImage image(40, 40, QImage::Format_RGB32);
    image.fill(Qt::white);
    paint_fixture::Fixture f(*frame, image, QStringLiteral("healing_large_source"));
    QVERIFY(f.ok());
    QVERIFY(pictura::create_document(*f.view, 2049, 2048, QStringLiteral("rgb"), 8,
                                     0xffffffu, false, 72.0, false));
    const QString layer = f.view->add_layer_in(QString());
    QVERIFY(!layer.isEmpty());
    f.view->set_active_layer(layer);
    frame->setActiveTool(pictura::ToolId::SpotHealingBrush);
    auto* all = frame->findChild<QCheckBox*>(QStringLiteral("optionsSpotHealingSampleAll"));
    QVERIFY(all);
    all->setChecked(true);
    const int before = f.view->history_index();
    const QRgb pixel = f.view->sample_argb(20, 20);
    QSignalSpy refused(f.tools, &pictura::ToolController::pixelEditRefused);
    f.drag({QPointF(20, 20)});
    QCOMPARE(f.view->history_index(), before);
    QCOMPARE(f.view->sample_argb(20, 20), pixel);
    QVERIFY(!refused.isEmpty());
}

void HealingOptionsTest::replacedSourceRefuses()
{
    QVERIFY(stateHome_.isValid());
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QImage image(64, 64, QImage::Format_RGB32);
    image.fill(Qt::white);
    paint_fixture::Fixture source(*frame, image, QStringLiteral("healing_replaced_source"));
    QVERIFY(source.ok());
    frame->setActiveTool(pictura::ToolId::HealingBrush);
    source.drag({QPointF(12, 12)}, Qt::AltModifier);
    QVERIFY(pictura::create_document(*source.view, 64, 64, QStringLiteral("rgb"), 8,
                                     0xffffffu, false, 72.0, false));
    paint_fixture::Fixture target(*frame, image, QStringLiteral("healing_replaced_target"));
    QVERIFY(target.ok());
    frame->setActiveTool(pictura::ToolId::HealingBrush);
    const int before = target.view->history_index();
    const QRgb pixel = target.view->sample_argb(40, 40);
    QSignalSpy refused(target.tools, &pictura::ToolController::pixelEditRefused);
    target.drag({QPointF(40, 40)});
    QCOMPARE(target.view->history_index(), before);
    QCOMPARE(target.view->sample_argb(40, 40), pixel);
    QVERIFY(!refused.isEmpty());
}

void HealingOptionsTest::deeperSourceRefuses()
{
    QVERIFY(stateHome_.isValid());
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QImage image(64, 64, QImage::Format_RGB32);
    image.fill(Qt::white);
    paint_fixture::Fixture source(*frame, image, QStringLiteral("healing_deeper_source"));
    QVERIFY(source.ok());
    frame->setActiveTool(pictura::ToolId::HealingBrush);
    source.drag({QPointF(12, 12)}, Qt::AltModifier);
    QVERIFY(pictura::convert_image_depth(*source.view, 16));
    paint_fixture::Fixture target(*frame, image, QStringLiteral("healing_deeper_target"));
    QVERIFY(target.ok());
    frame->setActiveTool(pictura::ToolId::HealingBrush);
    const int before = target.view->history_index();
    const QRgb pixel = target.view->sample_argb(40, 40);
    QSignalSpy refused(target.tools, &pictura::ToolController::pixelEditRefused);
    target.drag({QPointF(40, 40)});
    QCOMPARE(target.view->history_index(), before);
    QCOMPARE(target.view->sample_argb(40, 40), pixel);
    QVERIFY(!refused.isEmpty());
}

PICTURA_QT_TEST_MAIN(HealingOptionsTest)
#include "tst_healing_options.moc"
