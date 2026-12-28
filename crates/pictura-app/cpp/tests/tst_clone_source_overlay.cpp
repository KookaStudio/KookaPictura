#include <QtTest/QtTest>

#include "panels/clone_source_panel.h"
#include "panels/numeric_field.h"
#include "panels/panel_column.h"
#include "panels/panel_group.h"
#include "theme.h"
#include "icons.h"
#include "preferences.h"
#include "selftest_paint_fixture.h"
#include "qt_test_support.h"
#include "api/paint_bridge.h"
#include "api/layers_bridge.h"
#include <QtCore/QElapsedTimer>
#include <QtCore/QSet>
#include <QtCore/QTimer>

#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QScrollBar>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <utility>

class CloneSourceOverlayTest : public QObject {
    Q_OBJECT
private slots:
    void themedDockSurface();
    void accessibleIconControls();
    void narrowPanelLayout();
    void styledControlWiring();
    void slotsKeepSources();
    void flipAndOffset();
    void controlsAndSlots();
    void defaultSamplePreview();
    void altSamplingCrosshair();
    void panHidesSourcePreview();
    void crossDocumentHealingPreview_data();
    void crossDocumentHealingPreview();
    void previewMapping();
    void nonAlignedMapping();
    void healingTransformedSampling();
    void previewEligibility();
    void autoHide();
    void brushClipping();
    void rotatedBrushClipping();
    void healingSourceCancelled();
    void blendAndOpacity();
    void sourceAlpha();
    void grayAlignment();
    void sourceStaysSnapshot();
    void asynchronousSourceInvalidation();
private:
    pictura::test::ScopedStateHome stateHome_;
};

void CloneSourceOverlayTest::slotsKeepSources()
{
    QVERIFY(stateHome_.isValid());
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QImage image(64, 64, QImage::Format_RGB32);
    image.fill(Qt::white);
    paint_fixture::Fixture f(*frame, image, QStringLiteral("clone_overlay_slots"));
    QVERIFY(f.ok());
    frame->setActiveTool(pictura::ToolId::CloneStamp);
    auto* sourceSlots = f.tools->optionsFor<pictura::CloneSourceOptions>(pictura::ToolId::CloneStamp);
    QVERIFY(sourceSlots);
    sourceSlots->setSlot(1);
    f.drag({QPointF(10, 10)}, Qt::AltModifier);
    QVERIFY(sourceSlots->active().hasSource);
    sourceSlots->setSlot(0);
    const int before = f.view->history_index();
    f.drag({QPointF(30, 30)});
    QCOMPARE(f.view->history_index(), before);
    sourceSlots->setSlot(1);
    QCOMPARE(sourceSlots->active().source, QPoint(10, 10));
}

void CloneSourceOverlayTest::flipAndOffset()
{
    QVERIFY(stateHome_.isValid());
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QImage image(60, 20, QImage::Format_RGB32);
    image.fill(Qt::white);
    QPainter painter(&image);
    painter.fillRect(0, 0, 5, 20, QColor(220, 30, 30));
    painter.fillRect(5, 0, 5, 20, QColor(30, 200, 30));
    painter.end();
    paint_fixture::Fixture f(*frame, image, QStringLiteral("clone_overlay_flip"));
    QVERIFY(f.ok());
    const paint_fixture::BrushState brush(f.tools);
    frame->setActiveTool(pictura::ToolId::CloneStamp);
    auto* sourceSlots = f.tools->optionsFor<pictura::CloneSourceOptions>(pictura::ToolId::CloneStamp);
    QVERIFY(sourceSlots);
    sourceSlots->setSlot(0);
    sourceSlots->setActive(pictura::CloneSource{});
    f.drag({QPointF(5, 10)}, Qt::AltModifier);
    auto* flip = frame->findChild<QToolButton*>(QStringLiteral("cloneSourceFlipH"));
    auto* offset = frame->findChild<pictura::NumericField*>(QStringLiteral("cloneSourceOffsetX"));
    QVERIFY(flip && offset);
    flip->click();
    const int before = f.view->history_index();
    f.drag({QPointF(40, 10), QPointF(42, 10), QPointF(44, 10)});
    QVERIFY(f.committedOnce(before, "Clone Stamp"));
    QCOMPARE(f.view->sample_argb(43, 10), QColor(220, 30, 30).rgba());
    QCOMPARE(offset->value(), 35.0);
}

namespace {
void editOpacity(pictura::NumericField* field, int percent)
{
    auto* edit = field->findChild<QLineEdit*>();
    QVERIFY(edit);
    edit->selectAll();
    QTest::keyClicks(edit, QString::number(percent));
    QTest::keyClick(edit, Qt::Key_Return);
    QCOMPARE(field->value(), double(percent));
}
}

void CloneSourceOverlayTest::controlsAndSlots()
{
    QVERIFY(stateHome_.isValid());
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QImage image(64, 64, QImage::Format_RGB32);
    image.fill(Qt::white);
    paint_fixture::Fixture f(*frame, image, QStringLiteral("clone_overlay_controls"));
    QVERIFY(f.ok());
    auto* panel = frame->findChild<pictura::CloneSourcePanel*>();
    QVERIFY(panel);
    auto* sourceSlots = f.tools->optionsFor<pictura::CloneSourceOptions>(pictura::ToolId::CloneStamp);
    QVERIFY(sourceSlots);
    auto* show = panel->findChild<QCheckBox*>(QStringLiteral("cloneSourceShowOverlay"));
    auto* hide = panel->findChild<QCheckBox*>(QStringLiteral("cloneSourceAutoHide"));
    auto* clip = panel->findChild<QCheckBox*>(QStringLiteral("cloneSourceClipped"));
    auto* invert = panel->findChild<QCheckBox*>(QStringLiteral("cloneSourceInvert"));
    auto* opacity = panel->findChild<pictura::NumericField*>(QStringLiteral("cloneSourceOverlayOpacity"));
    auto* mode = panel->findChild<QComboBox*>(QStringLiteral("cloneSourceOverlayMode"));
    QVERIFY(show && hide && clip && invert && opacity && mode);
    QVERIFY(show->isEnabled() && hide->isEnabled() && clip->isEnabled() && invert->isEnabled());
    const int before = f.view->history_index();
    const auto pixel = f.view->sample_argb(4, 4);
    QVERIFY(show->isChecked() && hide->isChecked() && clip->isChecked());
    show->setChecked(false);
    hide->setChecked(false);
    clip->setChecked(false);
    invert->setChecked(true);
    editOpacity(opacity, 37);
    mode->setCurrentIndex(3);
    sourceSlots->setSlot(1);
    QVERIFY(show->isChecked() && hide->isChecked() && clip->isChecked() && !invert->isChecked());
    QCOMPARE(opacity->value(), 100.0);
    sourceSlots->setSlot(0);
    QVERIFY(!show->isChecked() && !hide->isChecked() && !clip->isChecked() && invert->isChecked());
    QCOMPARE(opacity->value(), 37.0);
    QCOMPARE(mode->currentIndex(), 3);
    QCOMPARE(f.view->history_index(), before);
    QCOMPARE(f.view->sample_argb(4, 4), pixel);
}

namespace {
QImage overlaySeed()
{
    QImage image(64, 64, QImage::Format_ARGB32);
    image.fill(QColor(60, 120, 180));
    QPainter p(&image);
    p.fillRect(0, 0, 24, 64, QColor(200, 80, 40));
    p.fillRect(8, 16, 3, 9, QColor(20, 240, 40));
    p.fillRect(20, 16, 3, 9, QColor(20, 40, 240));
    return image;
}

struct OverlayFixture {
    std::unique_ptr<pictura::PicturaMainWindow> frame = pictura::test::makeMainWindow();
    paint_fixture::Fixture f;
    pictura::CloneSourcePanel* panel;
    pictura::CloneSourceOptions* sourceSlots;
    QCheckBox *show, *hide, *clip, *invert;
    QComboBox* mode;
    pictura::NumericField* opacity;
    explicit OverlayFixture(const QImage& image = overlaySeed())
        : f(*frame, image, QStringLiteral("clone_overlay_canvas"))
        , panel(frame->findChild<pictura::CloneSourcePanel*>())
        , sourceSlots(f.tools->optionsFor<pictura::CloneSourceOptions>(pictura::ToolId::CloneStamp))
        , show(panel->findChild<QCheckBox*>(QStringLiteral("cloneSourceShowOverlay")))
        , hide(panel->findChild<QCheckBox*>(QStringLiteral("cloneSourceAutoHide")))
        , clip(panel->findChild<QCheckBox*>(QStringLiteral("cloneSourceClipped")))
        , invert(panel->findChild<QCheckBox*>(QStringLiteral("cloneSourceInvert")))
        , mode(panel->findChild<QComboBox*>(QStringLiteral("cloneSourceOverlayMode")))
        , opacity(panel->findChild<pictura::NumericField*>(QStringLiteral("cloneSourceOverlayOpacity")))
    {
        frame->show();
        QApplication::processEvents();
    }
    bool ready() const { return f.ok() && panel && sourceSlots && show && hide && clip && invert && mode && opacity; }
    void arm(pictura::ToolId tool)
    {
        frame->setActiveTool(tool);
        sourceSlots->setSlot(0);
        sourceSlots->setActive(pictura::CloneSource{});
        f.drag({QPointF(12, 20)}, Qt::AltModifier);
        show->setChecked(true);
        clip->setChecked(false);
        hide->setChecked(false);
        move(QPointF(40, 20));
    }
    void move(QPointF p)
    {
        f.canvas->pointerModifiersChanged(Qt::NoModifier);
        f.canvas->mouseMoved(p);
        QApplication::processEvents();
    }
    QColor pixel(QPointF p) const
    {
        if (!QTest::qWaitFor([this] { return !f.tools->cloneOverlayPendingForTest(); }, 10000)) {
            QTest::qFail("Clone overlay preview did not finish", __FILE__, __LINE__);
            return {};
        }
        const QPixmap grab = f.canvas->grab();
        const QPoint where = (f.canvas->imageToWidget(p) * grab.devicePixelRatio()).toPoint();
        return grab.toImage().pixelColor(where);
    }
};
}

namespace {
struct ThemeRestore {
    pictura::Theme::ThemeFamily family = pictura::Theme::currentFamily();
    int level = pictura::Theme::currentLevel();
    ~ThemeRestore() { pictura::Theme::apply(family, level); }
};

QColor iconPixel(const QIcon& icon)
{
    const QImage image = icon.pixmap(32, 32).toImage();
    for (int y = 0; y < image.height(); ++y)
        for (int x = 0; x < image.width(); ++x)
            if (image.pixelColor(x, y).alpha() > 180)
                return image.pixelColor(x, y);
    return {};
}
}

void CloneSourceOverlayTest::themedDockSurface()
{
    ThemeRestore restore;
    pictura::CloneSourcePanel panel;
    panel.resize(340, 700);
    panel.show();
    auto* scroll = panel.findChild<QScrollArea*>(QStringLiteral("cloneSourceScroll"));
    QVERIFY(scroll);
    auto* host = scroll->widget();
    QVERIFY(host);
    for (auto family : {pictura::Theme::ThemeFamily::Dark, pictura::Theme::ThemeFamily::Light,
                        pictura::Theme::ThemeFamily::Midnight, pictura::Theme::ThemeFamily::Sand,
                        pictura::Theme::ThemeFamily::BusinessClass,
                        pictura::Theme::ThemeFamily::Flamingo,
                        pictura::Theme::ThemeFamily::Corrosion}) {
        for (int level = 0; level < pictura::Theme::kLevelCount; ++level) {
            pictura::Theme::apply(family, level);
            QApplication::processEvents();
            const QColor surface = pictura::Theme::panelColor();
            QCOMPARE(scroll->grab().toImage().pixelColor(0, 0).rgba(), surface.rgba());
            QCOMPARE(scroll->viewport()->grab().toImage().pixelColor(0, 0).rgba(), surface.rgba());
            QCOMPARE(host->grab().toImage().pixelColor(0, 0).rgba(), surface.rgba());
        }
    }
}

void CloneSourceOverlayTest::accessibleIconControls()
{
    ThemeRestore restore;
    pictura::CloneSourcePanel panel;
    panel.resize(340, 700);
    panel.show();
    QVERIFY(QTest::qWaitForWindowExposed(&panel));
    QList<QToolButton*> buttons;
    for (int i = 1; i <= 5; ++i) {
        auto* button = panel.findChild<QToolButton*>(QStringLiteral("cloneSourceSlot%1").arg(i));
        QVERIFY(button);
        QCOMPARE(button->text(), QString::number(i));
        QVERIFY(button->accessibleName().contains(QString::number(i)));
        QVERIFY(!button->toolTip().isEmpty());
        QVERIFY(!button->icon().isNull());
        buttons.append(button);
    }
    for (const auto& name : {"cloneSourceFlipH", "cloneSourceFlipV", "cloneSourceLink", "cloneSourceReset"}) {
        auto* button = panel.findChild<QToolButton*>(QString::fromLatin1(name));
        QVERIFY(button);
        QVERIFY(!button->accessibleName().isEmpty() && !button->toolTip().isEmpty());
        QVERIFY(!button->icon().isNull());
        buttons.append(button);
    }
    buttons[0]->setFocus(Qt::TabFocusReason);
    QTRY_VERIFY(buttons[0]->hasFocus());
    const QImage focused = buttons[0]->grab().toImage();
    buttons[0]->clearFocus();
    QApplication::processEvents();
    QVERIFY(focused != buttons[0]->grab().toImage());
    buttons[0]->setFocus(Qt::TabFocusReason);
    QTest::keyClick(buttons[0], Qt::Key_Right);
    QVERIFY(buttons[1]->hasFocus());
    QVERIFY(buttons[1]->isChecked());
    for (auto family : {pictura::Theme::ThemeFamily::Dark, pictura::Theme::ThemeFamily::Light,
                        pictura::Theme::ThemeFamily::Midnight, pictura::Theme::ThemeFamily::Sand,
                        pictura::Theme::ThemeFamily::BusinessClass,
                        pictura::Theme::ThemeFamily::Flamingo,
                        pictura::Theme::ThemeFamily::Corrosion}) {
        for (int level = 0; level < pictura::Theme::kLevelCount; ++level) {
            pictura::Theme::apply(family, level);
            QApplication::processEvents();
            const QColor expected = pictura::Theme::tokenColor(QStringLiteral("icon"));
            for (auto* button : buttons) {
                const QColor pixel = iconPixel(button->icon());
                QVERIFY(pixel.isValid());
                QVERIFY(qAbs(pixel.red() - expected.red()) <= 2);
                QVERIFY(qAbs(pixel.green() - expected.green()) <= 2);
                QVERIFY(qAbs(pixel.blue() - expected.blue()) <= 2);
            }
            buttons[8]->setFocus(Qt::TabFocusReason);
            QTRY_VERIFY(buttons[8]->hasFocus());
            const QImage focusInTheme = buttons[8]->grab().toImage();
            buttons[8]->clearFocus();
            QApplication::processEvents();
            QVERIFY(focusInTheme != buttons[8]->grab().toImage());
            QVERIFY(buttons[1]->isChecked());
            const QImage selected = buttons[1]->grab().toImage();
            buttons[0]->click();
            QApplication::processEvents();
            QVERIFY(selected != buttons[1]->grab().toImage());
            buttons[1]->click();
        }
    }
}

void CloneSourceOverlayTest::narrowPanelLayout()
{
    pictura::ToolController controller;
    pictura::CloneSourcePanel panelWidget;
    auto* panel = &panelWidget;
    auto* sources = controller.optionsFor<pictura::CloneSourceOptions>(pictura::ToolId::CloneStamp);
    QVERIFY(sources);
    auto source = sources->active();
    source.hasSource = true;
    sources->setActive(source);
    panel->setController(&controller);
    const int width = pictura::PanelColumn::minNormalWidth();
    panel->resize(width, 240);
    panel->show();
    QVERIFY(QTest::qWaitForWindowExposed(panel));
    QCOMPARE(panel->width(), width);
    auto* scroll = panel->findChild<QScrollArea*>(QStringLiteral("cloneSourceScroll"));
    QVERIFY(scroll);
    auto field = [&](const char* name) { return panel->findChild<pictura::NumericField*>(QString::fromLatin1(name)); };
    auto named = [&](const char* name) { return panel->findChild<QWidget*>(QString::fromLatin1(name)); };
    auto* frame = field("cloneSourceFrame");
    auto* lock = named("cloneSourceLockFrame");
    auto* show = named("cloneSourceShowOverlay");
    auto* clipped = named("cloneSourceClipped");
    auto* opacity = field("cloneSourceOverlayOpacity");
    auto* hide = named("cloneSourceAutoHide");
    auto* mode = named("cloneSourceOverlayMode");
    auto* invert = named("cloneSourceInvert");
    QVERIFY(frame && lock && show && clipped && opacity && hide && mode && invert);
    const auto sameRow = [panel](QWidget* a, QWidget* b) {
        const QRect ar(a->mapTo(panel, QPoint()), a->size());
        const QRect br(b->mapTo(panel, QPoint()), b->size());
        return ar.top() <= br.bottom() && br.top() <= ar.bottom();
    };
    const auto rowDetails = [panel, scroll](QWidget* a, QWidget* b) {
        const QRect ar(a->mapTo(panel, QPoint()), a->size());
        const QRect br(b->mapTo(panel, QPoint()), b->size());
        return QStringLiteral("panel=%1 viewport=%2 first=%3,%4 %5x%6 min=%7 hint=%8 second=%9,%10 %11x%12 min=%13 hint=%14")
            .arg(panel->width()).arg(scroll->viewport()->width())
            .arg(ar.x()).arg(ar.y()).arg(ar.width()).arg(ar.height())
            .arg(a->minimumSizeHint().width()).arg(a->sizeHint().width())
            .arg(br.x()).arg(br.y()).arg(br.width()).arg(br.height())
            .arg(b->minimumSizeHint().width()).arg(b->sizeHint().width());
    };
    QTRY_COMPARE(scroll->horizontalScrollBar()->maximum(), 0);
    const int wide = pictura::PanelColumn::maxNormalWidth();
    panel->resize(wide, 240);
    QCOMPARE(panel->width(), wide);
    QTRY_VERIFY2(sameRow(frame, lock), qPrintable(rowDetails(frame, lock)));
    QTRY_VERIFY2(sameRow(show, clipped), qPrintable(rowDetails(show, clipped)));
    QTRY_VERIFY2(sameRow(opacity, hide), qPrintable(rowDetails(opacity, hide)));
    QTRY_VERIFY2(sameRow(mode, invert), qPrintable(rowDetails(mode, invert)));
    QTRY_COMPARE(scroll->horizontalScrollBar()->maximum(), 0);
    panel->resize(width, 240);
    QCOMPARE(panel->width(), width);
    QTRY_COMPARE(scroll->horizontalScrollBar()->maximum(), 0);

    QFont larger = panel->font();
    if (larger.pixelSize() > 0)
        larger.setPixelSize(qRound(larger.pixelSize() * 1.3));
    else
        larger.setPointSizeF(larger.pointSizeF() * 1.3);
    panel->setFont(larger);
    QApplication::processEvents();
    QCOMPARE(panel->width(), width);
    QVERIFY(scroll->viewport()->width() <= panel->width());
    QTRY_COMPARE(scroll->horizontalScrollBar()->maximum(), 0);
    const auto controls = panel->findChildren<QWidget*>();
    for (auto* control : controls) {
        if (!qobject_cast<QToolButton*>(control) && !qobject_cast<QLineEdit*>(control)
            && !qobject_cast<QCheckBox*>(control) && !qobject_cast<QComboBox*>(control))
            continue;
        if (!control->isVisibleTo(panel)) continue;
        scroll->ensureWidgetVisible(control);
        QApplication::processEvents();
        const QRect rect(control->mapTo(scroll->viewport(), QPoint()), control->size());
        QVERIFY2(scroll->viewport()->rect().contains(rect), qPrintable(control->objectName()));
        QVERIFY2(control->width() >= control->minimumSizeHint().width(), qPrintable(control->objectName()));
        for (auto* sibling : controls) {
            if (sibling == control || sibling->parentWidget() != control->parentWidget()
                || sibling->isHidden() || sibling->geometry().isEmpty()) continue;
            if (qobject_cast<QToolButton*>(sibling) || qobject_cast<QLineEdit*>(sibling)
                || qobject_cast<QCheckBox*>(sibling) || qobject_cast<QComboBox*>(sibling))
                QVERIFY2(!control->geometry().intersects(sibling->geometry()), qPrintable(control->objectName()));
        }
    }
    QVERIFY(!frame->isEnabled() && !lock->isEnabled());
    auto* opacityEdit = opacity->findChild<QLineEdit*>();
    QVERIFY(opacityEdit);
    QCOMPARE(opacityEdit->textMargins().right(),
             opacityEdit->fontMetrics().horizontalAdvance(QStringLiteral("%")));

    QSet<QWidget*> targets;
    for (const char* name : {"cloneSourceSlot1", "cloneSourceFlipH", "cloneSourceFlipV",
                             "cloneSourceLink", "cloneSourceReset", "cloneSourceShowOverlay",
                             "cloneSourceClipped", "cloneSourceAutoHide", "cloneSourceOverlayMode",
                             "cloneSourceInvert"}) {
        auto* control = named(name);
        QVERIFY(control && control->isEnabled());
        targets.insert(control);
    }
    for (const char* name : {"cloneSourceOffsetX", "cloneSourceOffsetY", "cloneSourceWidth",
                             "cloneSourceHeight", "cloneSourceAngle", "cloneSourceOverlayOpacity"}) {
        auto* numeric = field(name);
        QVERIFY(numeric);
        auto* edit = numeric->findChild<QLineEdit*>();
        QVERIFY(edit && edit->isEnabled());
        targets.insert(edit);
    }
    auto* first = named("cloneSourceSlot1");
    QVERIFY(first);
    panel->activateWindow();
    first->setFocus(Qt::TabFocusReason);
    QTRY_VERIFY(first->hasFocus());
    for (bool backwards : {false, true}) {
        QSet<QWidget*> visited;
        visited.insert(first);
        for (int i = 0; i < 128 && visited.size() < targets.size(); ++i) {
            auto* focus = QApplication::focusWidget();
            QVERIFY(focus);
            QTest::keyClick(focus, backwards ? Qt::Key_Backtab : Qt::Key_Tab,
                            backwards ? Qt::ShiftModifier : Qt::NoModifier);
            QApplication::processEvents();
            focus = QApplication::focusWidget();
            if (targets.contains(focus)) {
                visited.insert(focus);
                const QRect rect(focus->mapTo(scroll->viewport(), QPoint()), focus->size());
                QVERIFY2(scroll->viewport()->rect().contains(rect), qPrintable(focus->objectName()));
            }
        }
        for (auto* target : targets)
            QVERIFY2(visited.contains(target), qPrintable(target->objectName()));
        first->setFocus(Qt::TabFocusReason);
        QTRY_VERIFY(first->hasFocus());
    }
}

void CloneSourceOverlayTest::styledControlWiring()
{
    OverlayFixture t;
    QVERIFY(t.ready());
    t.arm(pictura::ToolId::CloneStamp);
    auto field = [&](const char* name) { return t.panel->findChild<pictura::NumericField*>(QString::fromLatin1(name)); };
    auto button = [&](const char* name) { return t.panel->findChild<QToolButton*>(QString::fromLatin1(name)); };
    auto* x = field("cloneSourceOffsetX");
    auto* y = field("cloneSourceOffsetY");
    auto* w = field("cloneSourceWidth");
    auto* h = field("cloneSourceHeight");
    auto* angle = field("cloneSourceAngle");
    auto* link = button("cloneSourceLink");
    auto* flipH = button("cloneSourceFlipH");
    auto* flipV = button("cloneSourceFlipV");
    auto* reset = button("cloneSourceReset");
    auto* slot2 = button("cloneSourceSlot2");
    auto* slot1 = button("cloneSourceSlot1");
    QVERIFY(x && y && w && h && angle && link && flipH && flipV && reset && slot1 && slot2);
    editOpacity(x, 12); editOpacity(y, 17);
    editOpacity(w, 150);
    QCOMPARE(t.sourceSlots->active().height, 150.0);
    link->click();
    editOpacity(h, 80); editOpacity(angle, 25);
    flipH->click(); flipV->click();
    QCOMPARE(t.sourceSlots->active().offset, QPoint(-12, -17));
    QCOMPARE(t.sourceSlots->active().width, 150.0);
    QCOMPARE(t.sourceSlots->active().height, 80.0);
    QCOMPARE(t.sourceSlots->active().angle, 25.0);
    QVERIFY(t.sourceSlots->active().flipH && t.sourceSlots->active().flipV);
    t.hide->setChecked(true); t.clip->setChecked(true); t.invert->setChecked(true);
    editOpacity(t.opacity, 37); t.mode->setCurrentIndex(3);
    slot2->click();
    QVERIFY(t.show->isChecked() && t.hide->isChecked() && t.clip->isChecked() && !t.invert->isChecked());
    slot1->click();
    QVERIFY(t.show->isChecked() && t.hide->isChecked() && t.clip->isChecked() && t.invert->isChecked());
    QCOMPARE(t.opacity->value(), 37.0);
    QCOMPARE(t.mode->currentIndex(), 3);
    reset->click();
    const auto state = t.sourceSlots->active();
    QCOMPARE(state.width, 100.0); QCOMPARE(state.height, 100.0); QCOMPARE(state.angle, 0.0);
    QVERIFY(!state.flipH && !state.flipV);
    auto* frame = field("cloneSourceFrame");
    auto* lock = t.panel->findChild<QCheckBox*>(QStringLiteral("cloneSourceLockFrame"));
    QVERIFY(frame && lock && !frame->isEnabled() && !lock->isEnabled());
}

void CloneSourceOverlayTest::defaultSamplePreview()
{
    for (auto tool : {pictura::ToolId::CloneStamp, pictura::ToolId::HealingBrush}) {
        OverlayFixture t;
        QVERIFY(t.ready());
        t.frame->setActiveTool(tool);
        t.sourceSlots->setSlot(0);
        t.sourceSlots->setActive(pictura::CloneSource{});
        auto* paint = t.f.tools->optionsFor<pictura::PaintOptions>(tool);
        QVERIFY(paint);
        paint->setSize(20);
        paint->setRoundness(100);
        auto* canvas = t.f.canvas;
        const QPointF target(40, 20);
        const QPointF inside(42, 20);
        // The source is red at both probes. The corner is inside the tip's
        // bounding box but outside its circle. The second probe is well beyond it.
        const QPointF corner(49, 29);
        const QPointF distant(42, 42);
        const QColor base(60, 120, 180);
        const QColor donor(200, 80, 40);
        const int history = t.f.view->history_index();
        QVERIFY(t.show->isChecked() && t.clip->isChecked() && t.hide->isChecked());
        t.move(target);
        QCOMPARE(t.pixel(inside), base);
        auto sample = [&] {
            // QTest clicks at integer widget coordinates. At 3x, rounding
            // cannot move the click into an adjacent document pixel.
            canvas->setZoom(3.0, canvas->imageToWidget(target));
            QApplication::processEvents();
            QTest::keyPress(canvas, Qt::Key_Alt);
            QTest::mouseClick(canvas, Qt::LeftButton, Qt::AltModifier,
                              canvas->imageToWidget(QPointF(12, 20)).toPoint());
            QTest::keyRelease(canvas, Qt::Key_Alt);
        };
        sample();
        QVERIFY(t.sourceSlots->active().hasSource);
        QCOMPARE(t.sourceSlots->active().source, QPoint(12, 20));
        for (double zoom : {1.0, 3.0}) {
            canvas->setZoom(zoom, canvas->imageToWidget(target));
            QApplication::processEvents();
            // The offscreen cursor may already be at this screen position from
            // the preceding window. Deliver a move to this canvas explicitly.
            const QPointF pos = canvas->imageToWidget(target);
            QMouseEvent move(QEvent::MouseMove, pos, canvas->mapToGlobal(pos),
                             Qt::NoButton, Qt::NoButton, Qt::NoModifier);
            QApplication::sendEvent(canvas, &move);
            QVERIFY(canvas->hasBrushOutline());
            QCOMPARE(canvas->brushOutlineImagePos(), target);
            QCOMPARE(t.pixel(inside), donor);
            QCOMPARE(t.pixel(corner), base);
            QCOMPARE(t.pixel(distant), base);
            t.show->click();
            QCOMPARE(t.pixel(inside), base);
            t.show->click();
            QVERIFY(t.clip->isChecked());
            QCOMPARE(t.pixel(inside), donor);
            QCOMPARE(t.pixel(corner), base);
            QCOMPARE(t.pixel(distant), base);
            t.clip->click();
            QCOMPARE(t.pixel(corner), donor);
            QCOMPARE(t.pixel(distant), donor);
            t.clip->click();
            QCOMPARE(t.pixel(corner), base);
            QCOMPARE(t.pixel(distant), base);
        }
        t.sourceSlots->setSlot(1);
        QCOMPARE(t.pixel(inside), base);
        t.sourceSlots->setSlot(0);
        QCOMPARE(t.pixel(inside), donor);
        if (tool == pictura::ToolId::HealingBrush) {
            auto* group = t.f.tools->optionsFor<pictura::HealingGroup>(tool);
            auto settings = group->get();
            settings.source = 1;
            group->set(settings);
            QCOMPARE(t.pixel(inside), base);
            settings.source = 0;
            group->set(settings);
            QCOMPARE(t.pixel(inside), donor);
        }
        t.show->setChecked(false);
        sample();
        t.move(target);
        QCOMPARE(t.pixel(inside), base);
        QVERIFY(!t.show->isChecked());
        QCOMPARE(t.f.view->history_index(), history);
        QCOMPARE(t.f.view->sample_argb(42, 20), base.rgba());
    }
}

void CloneSourceOverlayTest::altSamplingCrosshair()
{
    for (auto tool : {pictura::ToolId::CloneStamp, pictura::ToolId::HealingBrush}) {
        OverlayFixture t;
        QVERIFY(t.ready());
        t.arm(tool);
        t.clip->setChecked(true);
        t.f.tools->optionsFor<pictura::PaintOptions>(tool)->setSize(20);
        auto* canvas = t.f.canvas;
        const QPointF inside(42, 20);
        const QColor base(60, 120, 180);
        const QColor donor(200, 80, 40);
        const int history = t.f.view->history_index();
        for (QWidget* receiver : {static_cast<QWidget*>(canvas), static_cast<QWidget*>(t.frame.get())}) {
            QVERIFY(canvas->hasBrushOutline());
            QCOMPARE(t.pixel(inside), donor);
            QTest::keyPress(receiver, Qt::Key_Alt);
            QCOMPARE(canvas->cursor().shape(), pictura::cursor(Qt::CrossCursor).shape());
            QVERIFY(!canvas->hasBrushOutline());
            QCOMPARE(t.pixel(inside), base);
            QTest::keyRelease(receiver, Qt::Key_Alt);
            QCOMPARE(canvas->cursor().shape(), Qt::BlankCursor);
            QVERIFY(canvas->hasBrushOutline());
            QCOMPARE(t.pixel(inside), donor);
        }
        QTest::keyPress(canvas, Qt::Key_Alt);
        QTest::mouseClick(canvas, Qt::LeftButton, Qt::AltModifier,
                          canvas->imageToWidget(QPointF(12, 20)).toPoint());
        QVERIFY(!canvas->hasBrushOutline());
        QCOMPARE(canvas->cursor().shape(), pictura::cursor(Qt::CrossCursor).shape());
        QTest::keyRelease(canvas, Qt::Key_Alt);
        QVERIFY(canvas->hasBrushOutline());
        t.move(QPointF(40, 20));
        QCOMPARE(t.pixel(inside), donor);
        QTest::keyPress(canvas, Qt::Key_Alt);
        QEvent deactivate(QEvent::WindowDeactivate);
        QApplication::sendEvent(canvas, &deactivate);
        QTest::keyRelease(canvas, Qt::Key_Alt);
        QVERIFY(!canvas->hasBrushOutline());
        QCOMPARE(t.pixel(inside), base);
        QCOMPARE(t.f.view->history_index(), history);
    }
}

void CloneSourceOverlayTest::panHidesSourcePreview()
{
    for (auto tool : {pictura::ToolId::CloneStamp, pictura::ToolId::HealingBrush}) {
        OverlayFixture t;
        QVERIFY(t.ready());
        t.arm(tool);
        t.clip->setChecked(true);
        t.f.tools->optionsFor<pictura::PaintOptions>(tool)->setSize(20);
        auto* canvas = t.f.canvas;
        canvas->setFreePan(true);
        canvas->setSnapToWorkspace(false);
        canvas->setFlickPanning(pictura::FlickPanningMode::Off, false);
        const QPointF target(40, 20);
        const QPointF probe(42, 20);
        const QColor base(60, 120, 180);
        const QColor donor(200, 80, 40);
        const int history = t.f.view->history_index();
        canvas->setZoom(3.0, canvas->imageToWidget(target));
        QApplication::processEvents();
        auto pointer = [canvas](QEvent::Type type, QPointF pos, Qt::MouseButton button,
                                Qt::KeyboardModifiers mods = Qt::NoModifier) {
            const auto change = type == QEvent::MouseMove ? Qt::NoButton : button;
            const auto held = type == QEvent::MouseButtonRelease ? Qt::NoButton : button;
            QMouseEvent event(type, pos, canvas->mapToGlobal(pos), change, held, mods);
            QApplication::sendEvent(canvas, &event);
        };
        for (auto button : {Qt::LeftButton, Qt::MiddleButton}) {
            t.move(target);
            QCOMPARE(t.pixel(probe), donor);
            if (button == Qt::LeftButton) {
                QTest::keyPress(t.frame.get(), Qt::Key_Space);
                QVERIFY(canvas->spacePanForTest());
                QCOMPARE(t.pixel(probe), base);
            }
            const auto start = canvas->imageToWidget(target);
            const auto offset = canvas->offset();
            pointer(QEvent::MouseButtonPress, start, button);
            QVERIFY(canvas->isPanning());
            QCOMPARE(t.pixel(probe), base);
            pointer(QEvent::MouseMove, start + QPointF(24, 12), button);
            QVERIFY(canvas->offset() != offset);
            t.show->click();
            t.show->click();
            QVERIFY(!t.f.tools->cloneOverlayPendingForTest());
            QCOMPARE(t.pixel(probe), base);
            // The final release can be newer than the last delivered move.
            const QPointF destination(40, 36);
            pointer(QEvent::MouseButtonRelease, canvas->imageToWidget(destination), button);
            QVERIFY(!canvas->isPanning());
            if (button == Qt::LeftButton) {
                QCOMPARE(t.pixel(QPointF(42, 36)), base);
                QTest::keyRelease(t.frame.get(), Qt::Key_Space);
            }
            QCOMPARE(canvas->brushOutlineImagePos(), destination);
            QCOMPARE(t.pixel(QPointF(42, 36)), donor);
            QCOMPARE(t.pixel(probe), base);
        }
        t.move(target);
        auto pos = canvas->imageToWidget(target);
        pointer(QEvent::MouseButtonPress, pos, Qt::MiddleButton);
        QTest::keyPress(canvas, Qt::Key_Alt);
        pointer(QEvent::MouseButtonRelease, pos, Qt::MiddleButton, Qt::AltModifier);
        QCOMPARE(t.pixel(probe), base);
        QTest::keyRelease(canvas, Qt::Key_Alt);
        QCOMPARE(t.pixel(probe), donor);
        for (auto type : {QEvent::Leave, QEvent::WindowDeactivate}) {
            t.move(target);
            QCOMPARE(t.pixel(probe), donor);
            pointer(QEvent::MouseButtonPress, pos, Qt::MiddleButton);
            QEvent cancel(type);
            QApplication::sendEvent(canvas, &cancel);
            pointer(QEvent::MouseButtonRelease, pos, Qt::MiddleButton);
            QCOMPARE(t.pixel(probe), base);
        }
        QCOMPARE(t.f.view->history_index(), history);
    }
}

void CloneSourceOverlayTest::crossDocumentHealingPreview_data()
{
    QTest::addColumn<bool>("stamp");
    QTest::addColumn<bool>("allLayers");
    QTest::newRow("healing") << false << false;
    QTest::newRow("clone") << true << false;
    QTest::newRow("clone-composite") << true << true;
}

void CloneSourceOverlayTest::crossDocumentHealingPreview()
{
    QFETCH(bool, stamp);
    QFETCH(bool, allLayers);
    const auto tool = stamp ? pictura::ToolId::CloneStamp : pictura::ToolId::HealingBrush;
    OverlayFixture t;
    QVERIFY(t.ready());
    t.frame->setActiveTool(tool);
    t.f.drag({QPointF(12, 20)}, Qt::AltModifier);
    t.f.canvas->modifierKeyChanged(Qt::NoModifier);
    QImage plain(64, 64, QImage::Format_RGB32);
    plain.fill(Qt::white);
    paint_fixture::Fixture target(*t.frame, plain, QStringLiteral("clone_overlay_target"));
    QVERIFY(target.ok());
    t.frame->setActiveTool(tool);
    if (allLayers) {
        pictura::set_layer_target(*t.f.view, {}, {});
        auto* group = target.tools->optionsFor<pictura::StampGroup>(tool);
        auto options = group->get();
        options.cloneSample = 2;
        group->set(options);
    }
    target.tools->optionsFor<pictura::PaintOptions>(tool)->setSize(16);
    QApplication::processEvents();
    const int history = target.view->history_index();
    target.canvas->mouseMoved(QPointF(40, 20));
    auto pixel = [&] {
        const QPixmap grab = target.canvas->grab();
        const QPointF where = target.canvas->imageToWidget(QPointF(42, 20));
        return grab.toImage().pixelColor((where * grab.devicePixelRatio()).toPoint());
    };
    QTRY_COMPARE(pixel(), QColor(200, 80, 40));
    QVERIFY(t.frame->closeDocument(t.f.doc, false));
    QTRY_COMPARE(pixel(), QColor(Qt::white));
    QCOMPARE(target.view->history_index(), history);
}

void CloneSourceOverlayTest::previewMapping()
{
    for (auto tool : {pictura::ToolId::CloneStamp, pictura::ToolId::HealingBrush}) {
        OverlayFixture t;
        QVERIFY(t.ready());
        t.arm(tool);
        const int history = t.f.view->history_index();
        const auto before = t.f.view->sample_argb(40, 20);
        const QColor first = t.pixel(QPointF(42, 20));
        t.move(QPointF(46, 20));
        const QColor moved = t.pixel(QPointF(48, 20));
        QCOMPARE(first, moved);
        QVERIFY(first != QColor(60, 120, 180));
        QCOMPARE(t.f.view->sample_argb(40, 20), before);
        QCOMPARE(t.f.view->history_index(), history);
    }
}

void CloneSourceOverlayTest::nonAlignedMapping()
{
    for (auto tool : {pictura::ToolId::CloneStamp, pictura::ToolId::HealingBrush}) {
        OverlayFixture t;
        QVERIFY(t.ready());
        t.arm(tool);
        t.f.drag({QPointF(40, 20), QPointF(41, 20)});
        if (tool == pictura::ToolId::CloneStamp) {
            auto* group = t.f.tools->optionsFor<pictura::StampGroup>(tool);
            auto settings = group->get(); settings.cloneAligned = false; group->set(settings);
        } else {
            auto* group = t.f.tools->optionsFor<pictura::HealingGroup>(tool);
            auto settings = group->get(); settings.aligned = false; group->set(settings);
        }
        t.move(QPointF(48, 20));
        const QColor hover = t.pixel(QPointF(52, 20));
        t.f.canvas->mousePressed(QPointF(48, 20), Qt::LeftButton, 0);
        const QColor down = t.pixel(QPointF(52, 20));
        t.f.canvas->mouseReleased(QPointF(48, 20));
        QCOMPARE(hover, QColor(200, 80, 40));
        QCOMPARE(hover, down);
    }
}

void CloneSourceOverlayTest::healingTransformedSampling()
{
    auto stroke = [](bool flip) -> std::pair<QColor, QList<quint32>> {
        OverlayFixture t;
        if (!t.ready()) return {};
        t.arm(pictura::ToolId::HealingBrush);
        t.f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush)->setSize(12);
        auto slot = t.sourceSlots->active();
        slot.flipH = flip;
        t.sourceSlots->setActive(slot);
        t.move(QPointF(40, 20));
        const QColor preview = t.pixel(QPointF(42, 20));
        t.f.drag({QPointF(40, 20), QPointF(44, 20)});
        QList<quint32> result;
        for (int y = 16; y < 25; ++y)
            for (int x = 36; x < 49; ++x)
                result.append(t.f.view->sample_argb(x, y));
        return {preview, result};
    };
    const auto plain = stroke(false);
    const auto flipped = stroke(true);
    QVERIFY(!plain.second.isEmpty());
    QVERIFY(plain.first != flipped.first);
    QVERIFY(plain.second != flipped.second);
}

void CloneSourceOverlayTest::healingSourceCancelled()
{
    OverlayFixture t;
    QVERIFY(t.ready());
    t.arm(pictura::ToolId::HealingBrush);
    QVERIFY(t.sourceSlots->active().healingSourceValid);
    t.f.tools->onSessionCancelled();
    QVERIFY(!t.sourceSlots->active().healingSourceValid);
    QVERIFY(t.sourceSlots->active().hasSource);
    const int before = t.f.view->history_index();
    t.f.drag({QPointF(40, 20)});
    QCOMPARE(t.f.view->history_index(), before);
    t.f.drag({QPointF(12, 20)}, Qt::AltModifier);
    QVERIFY(t.sourceSlots->active().healingSourceValid);
}

void CloneSourceOverlayTest::previewEligibility()
{
    OverlayFixture t;
    QVERIFY(t.ready());
    t.arm(pictura::ToolId::CloneStamp);
    const QColor visible = t.pixel(QPointF(42, 20));
    QEvent leave(QEvent::Leave);
    QApplication::sendEvent(t.f.canvas, &leave);
    const QColor outside = t.pixel(QPointF(42, 20));
    QVERIFY(visible != outside);
    t.move(QPointF(40, 20));
    t.frame->setActiveTool(pictura::ToolId::Move);
    const QColor inactive = t.pixel(QPointF(42, 20));
    QVERIFY(visible != inactive);
    t.frame->setActiveTool(pictura::ToolId::CloneStamp);
    t.sourceSlots->setSlot(1);
    t.move(QPointF(40, 20));
    QCOMPARE(t.pixel(QPointF(42, 20)), inactive);
}

void CloneSourceOverlayTest::autoHide()
{
    OverlayFixture t;
    QVERIFY(t.ready());
    t.arm(pictura::ToolId::CloneStamp);
    t.f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush)->setSize(4);
    t.hide->setChecked(true);
    const QColor hover = t.pixel(QPointF(44, 26));
    t.f.canvas->mousePressed(QPointF(40, 20), Qt::LeftButton, 0);
    const QColor pressed = t.pixel(QPointF(44, 26));
    QVERIFY(hover != pressed);
    t.f.canvas->mouseReleased(QPointF(40, 20));
    t.move(QPointF(40, 20));
    QVERIFY2(t.pixel(QPointF(44, 26)) == hover, "preview did not return after release");
    const int history = t.f.view->history_index();
    t.f.canvas->mousePressed(QPointF(40, 20), Qt::LeftButton, 0);
    t.f.view->cancel_paint();
    t.f.tools->onSessionCancelled();
    t.move(QPointF(40, 20));
    QVERIFY2(t.pixel(QPointF(44, 26)) == hover, "preview did not return after cancellation");
    QCOMPARE(t.f.view->history_index(), history);
}

void CloneSourceOverlayTest::brushClipping()
{
    OverlayFixture t;
    QVERIFY(t.ready());
    t.arm(pictura::ToolId::CloneStamp);
    t.f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush)->setSize(6);
    const QColor unclipped = t.pixel(QPointF(50, 20));
    t.clip->setChecked(true);
    const QColor clipped = t.pixel(QPointF(50, 20));
    QVERIFY(unclipped != clipped);
    t.clip->setChecked(false);
    QCOMPARE(t.pixel(QPointF(50, 20)), unclipped);
}

void CloneSourceOverlayTest::rotatedBrushClipping()
{
    for (auto tool : {pictura::ToolId::CloneStamp, pictura::ToolId::HealingBrush}) {
        OverlayFixture t;
        QVERIFY(t.ready());
        t.arm(tool);
        auto* paint = t.f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush);
        paint->setSize(20);
        paint->setRoundness(20);
        paint->setTipAngle(45);
        const QPointF along(44, 24), across(36, 24);
        const QColor alongUnclipped = t.pixel(along);
        const QColor acrossUnclipped = t.pixel(across);
        t.clip->setChecked(true);
        QCOMPARE(t.pixel(along), alongUnclipped);
        QVERIFY(t.pixel(across) != acrossUnclipped);
    }
}

void CloneSourceOverlayTest::blendAndOpacity()
{
    OverlayFixture t;
    QVERIFY(t.ready());
    t.arm(pictura::ToolId::CloneStamp);
    QList<QColor> colors;
    for (int i = 0; i < 4; ++i) {
        t.mode->setCurrentIndex(i);
        colors.append(t.pixel(QPointF(42, 20)));
    }
    QCOMPARE(colors[0], QColor(200, 80, 40));
    QCOMPARE(colors[1], QColor(60, 80, 40));
    QCOMPARE(colors[2], QColor(200, 120, 180));
    QCOMPARE(colors[3], QColor(140, 40, 140));
    editOpacity(t.opacity, 0);
    const QColor zero = t.pixel(QPointF(42, 20));
    t.show->setChecked(false);
    QCOMPARE(t.pixel(QPointF(42, 20)), zero);
}

void CloneSourceOverlayTest::sourceAlpha()
{
    QImage seed = overlaySeed();
    QPainter painter(&seed);
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.fillRect(12, 18, 3, 5, QColor(200, 80, 40, 0));
    painter.fillRect(16, 18, 3, 5, QColor(200, 80, 40, 128));
    painter.end();
    OverlayFixture t(seed);
    QVERIFY(t.ready());
    t.arm(pictura::ToolId::CloneStamp);
    t.invert->setChecked(true);
    editOpacity(t.opacity, 50);
    const QColor transparent = t.pixel(QPointF(42, 20));
    const QColor partial = t.pixel(QPointF(46, 20));
    t.show->setChecked(false);
    QCOMPARE(t.pixel(QPointF(42, 20)), transparent);
    QVERIFY(qAbs(partial.red() - 59) <= 2);
    QVERIFY(qAbs(partial.green() - 134) <= 2);
    QVERIFY(qAbs(partial.blue() - 189) <= 2);
}

void CloneSourceOverlayTest::grayAlignment()
{
    QImage seed(64, 64, QImage::Format_RGB32);
    seed.fill(QColor(60, 120, 180));
    OverlayFixture t(seed);
    QVERIFY(t.ready());
    t.arm(pictura::ToolId::CloneStamp);
    editOpacity(t.opacity, 50);
    t.invert->setChecked(true);
    const QColor c = t.pixel(QPointF(42, 20));
    QVERIFY(qAbs(c.red() - 128) <= 2);
    QVERIFY(qAbs(c.green() - 128) <= 2);
    QVERIFY(qAbs(c.blue() - 128) <= 2);
}

void CloneSourceOverlayTest::sourceStaysSnapshot()
{
    QImage seed(64, 64, QImage::Format_RGB32);
    seed.fill(QColor(200, 80, 40));
    QPainter painter(&seed);
    painter.fillRect(10, 17, 5, 7, QColor(20, 240, 40));
    painter.end();
    OverlayFixture t(seed);
    QVERIFY(t.ready());
    t.frame->setActiveTool(pictura::ToolId::CloneStamp);
    t.sourceSlots->setSlot(0);
    t.sourceSlots->setActive(pictura::CloneSource{});
    t.f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush)->setSize(6);
    t.f.drag({QPointF(12, 20)}, Qt::AltModifier);
    t.show->setChecked(true);
    t.hide->setChecked(false);
    t.clip->setChecked(false);
    t.move(QPointF(16, 20));
    const QColor before = t.pixel(QPointF(20, 20));
    t.f.canvas->mousePressed(QPointF(16, 20), Qt::LeftButton, 0);
    QCOMPARE(t.pixel(QPointF(20, 20)), before);
    t.f.canvas->mouseReleased(QPointF(16, 20));
}

void CloneSourceOverlayTest::asynchronousSourceInvalidation()
{
    OverlayFixture t;
    QVERIFY(t.ready());
    pictura::clone_overlay_test_delay(*t.f.view, 1000);
    QElapsedTimer elapsed;
    elapsed.start();
    t.arm(pictura::ToolId::CloneStamp);
    for (int x = 35; x < 55; ++x) t.f.canvas->mouseMoved(QPointF(x, 20));
    QVERIFY2(elapsed.elapsed() < 800, "pointer events waited for source rendering");
    bool delivered = false;
    QTimer::singleShot(0, [&delivered] { delivered = true; });
    QTRY_VERIFY(delivered);
    QTRY_VERIFY(!t.f.tools->cloneOverlayPendingForTest());
    const QColor first = t.pixel(QPointF(56, 20));
    t.f.drag({QPointF(8, 20)}, Qt::AltModifier);
    t.move(QPointF(54, 20));
    QTRY_VERIFY(!t.f.tools->cloneOverlayPendingForTest());
    const QColor next = t.pixel(QPointF(56, 20));
    QVERIFY(first != next);
    t.frame->setActiveTool(pictura::ToolId::Brush);
    t.f.tools->setForeground(Qt::black);
    t.f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush)->setSize(10);
    t.f.drag({QPointF(10, 20)});
    t.frame->setActiveTool(pictura::ToolId::CloneStamp);
    t.move(QPointF(54, 20));
    QTRY_VERIFY(!t.f.tools->cloneOverlayPendingForTest());
    QVERIFY(t.pixel(QPointF(56, 20)) != next);
    pictura::clone_overlay_test_delay(*t.f.view, 0);
}

PICTURA_QT_TEST_MAIN(CloneSourceOverlayTest)
#include "tst_clone_source_overlay.moc"
