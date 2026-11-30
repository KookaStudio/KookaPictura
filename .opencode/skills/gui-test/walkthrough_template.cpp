// TEMPORARY GUI walkthrough (gui-test skill). Never commit this file:
// `gui-walkthrough.sh clean` removes it and its CMake registration.
//
// Drives the real PicturaMainWindow with real mouse and keyboard events and
// saves a full-screen grab (popups included) after each step to
// $WALKTHROUGH_DIR. Each check prints one `STEP OK` / `STEP FAIL` line.
// Replace the example slot with one slot per feature area.

#include <QtTest/QtTest>

#include "api/transform_api.h"
#include "api/type_api.h"
#include "commands.h"
#include "image_view.h"
#include "options_bar.h"
#include "panels/panel_column.h"
#include "selftest_paint_fixture.h"
#include "tool_options.h"

#include <QtGui/QScreen>
#include <QtWidgets/QApplication>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QMenu>
#include <QtWidgets/QToolButton>

#include <functional>
#include <memory>

#include "qt_test_support.h"

namespace {

using paint_fixture::Fixture;

int g_shot = 0;
int g_failures = 0;

QImage seed(int w, int h)
{
    QImage image(w, h, QImage::Format_RGB32);
    image.fill(Qt::white);
    return image;
}

// Let paints and deferred work land, then grab the whole X screen (so open
// menus and popups are in the picture) as NN-name.png.
void shot(const QString& name)
{
    for (int i = 0; i < 6; ++i) {
        QCoreApplication::processEvents();
        QTest::qWait(40);
    }
    const QString dir = qEnvironmentVariable("WALKTHROUGH_DIR", QDir::tempPath());
    const QString file
        = QStringLiteral("%1/%2-%3.png").arg(dir).arg(++g_shot, 2, 10, QChar('0')).arg(name);
    QGuiApplication::primaryScreen()->grabWindow(0).save(file);
    qInfo().noquote() << "SHOT" << file;
}

// One line per check; the run script greps these. Keep going after a failure
// so one run covers every feature.
void report(const QString& step, bool ok, const QString& detail = QString())
{
    g_failures += ok ? 0 : 1;
    qInfo().noquote() << (ok ? "STEP OK  " : "STEP FAIL") << step << detail;
}

// Spin the event loop until `done` or `ms` pass. Commands dispatched through
// the registry may start their session on a later event-loop turn.
bool waitFor(const std::function<bool()>& done, int ms = 1000)
{
    QElapsedTimer timer;
    timer.start();
    while (!done() && timer.elapsed() < ms) {
        QTest::qWait(20);
    }
    return done();
}

// A real left click on the canvas widget at document point `p`. (Fixture::drag
// calls the canvas handlers directly and skips the widget event path.)
void clickDoc(Fixture& f, const QPointF& p, Qt::KeyboardModifiers mods = Qt::NoModifier)
{
    QTest::mouseClick(f.canvas, Qt::LeftButton, mods, f.canvas->imageToWidget(p).toPoint());
    QCoreApplication::processEvents();
}

// A real drag on the canvas widget through document points.
void dragDoc(Fixture& f, const QList<QPointF>& points)
{
    QTest::mousePress(f.canvas, Qt::LeftButton, Qt::NoModifier,
                      f.canvas->imageToWidget(points.first()).toPoint());
    for (const QPointF& p : points.mid(1)) {
        const QPointF w = f.canvas->imageToWidget(p);
        QMouseEvent move(QEvent::MouseMove, w, f.canvas->mapToGlobal(w), Qt::NoButton,
                         Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(f.canvas, &move);
        QTest::qWait(15);
    }
    QTest::mouseRelease(f.canvas, Qt::LeftButton, Qt::NoModifier,
                        f.canvas->imageToWidget(points.last()).toPoint());
    QCoreApplication::processEvents();
}

// Click a menu button (an InstantPopup QToolButton), screenshot the open menu,
// then click entry `index` with the mouse. False when the entry is disabled
// (`enabled` reports which) or no menu opened.
bool clickMenuEntry(QToolButton* button, int index, const QString& shotName,
                    bool* enabled = nullptr)
{
    if (!button || !button->isEnabled()) {
        return false;
    }
    bool clicked = false;
    QTimer::singleShot(250, [&]() {
        auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
        if (!menu) {
            return;
        }
        shot(shotName + QStringLiteral("-menu-open"));
        QAction* action = menu->actions().value(index);
        if (enabled) {
            *enabled = action && action->isEnabled();
        }
        if (action && action->isEnabled()) {
            QTest::mouseClick(menu, Qt::LeftButton, Qt::NoModifier,
                              menu->actionGeometry(action).center());
            clicked = true;
        } else {
            menu->close();
        }
    });
    QTest::mouseClick(button, Qt::LeftButton);
    QTest::qWait(400);
    return clicked;
}

// Pick `index` in a closed combo box with the keyboard. Note: every arrow step
// emits `activated`, so each intermediate entry is applied too. That is real
// user behaviour and worth exercising, but not a single change.
void pickWithKeyboard(QComboBox* combo, int index)
{
    combo->setFocus();
    QTest::keyClick(combo, Qt::Key_Home);
    for (int i = 0; i < index; ++i) {
        QTest::keyClick(combo, Qt::Key_Down);
    }
    QCoreApplication::processEvents();
}

// A widget on the active tool's options-bar page, by object name.
template <typename T>
T* optionsWidget(pictura::PicturaMainWindow& frame, const QString& name)
{
    auto* bar = frame.findChild<pictura::OptionsBar*>(QStringLiteral("optionsBar"));
    QWidget* page = bar ? bar->pageForTest(frame.activeTool()) : nullptr;
    return page ? page->findChild<T*>(name) : nullptr;
}

} // namespace

class GuiWalkthrough : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void example();
    void cleanupTestCase();

private:
    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void GuiWalkthrough::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    window_->resize(1800, 1000);
    window_->move(0, 0);
    window_->show();
    QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
}

// Example: commit point type with the Horizontal Type tool through real
// clicks and keystrokes. Replace with the feature's steps.
void GuiWalkthrough::example()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, seed(700, 450), QStringLiteral("gui_walkthrough"));
    QVERIFY(f.ok());
    shot(QStringLiteral("empty-document"));

    frame.setActiveTool(pictura::ToolId::HorizontalType);
    const int base = f.view->history_index();
    clickDoc(f, QPointF(200, 240));
    QTest::keyClicks(f.canvas, QStringLiteral("Walkthrough"));
    shot(QStringLiteral("typing"));
    QTest::keyClick(f.canvas, Qt::Key_Return, Qt::ControlModifier);
    report(QStringLiteral("point type commits one state"),
           f.committedOnce(base, "Horizontal Type"));
    shot(QStringLiteral("committed"));
    frame.setActiveTool(pictura::ToolId::Move);
}

void GuiWalkthrough::cleanupTestCase()
{
    qInfo().noquote() << "WALKTHROUGH failures=" << g_failures;
    QCOMPARE(g_failures, 0);
}

PICTURA_QT_TEST_MAIN(GuiWalkthrough)
#include "tst_gui_walkthrough.moc"
