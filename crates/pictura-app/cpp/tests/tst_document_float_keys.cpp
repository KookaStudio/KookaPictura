// Shortcut routing from a top-level floating document window (#1900): the
// frame's window-context shortcuts miss while the float is the active window,
// so the float claims an unclaimed key for them and fires it once.
//
// "Unclaimed" keys are sent as Qt sends them to the active window when no
// shortcut map entry matches: ShortcutOverride, then the key press. That path
// does not depend on which window the offscreen platform reports active.

#include <QtTest/QtTest>
#include <QtTest/qtestspontaneevent.h>

#include <QtGui/QAction>
#include <QtGui/QKeyEvent>
#include <QtGui/QShortcut>
#include <QtWidgets/QAbstractButton>
#include <QtWidgets/QApplication>
#include <QtWidgets/QDialog>
#include <QtWidgets/QLineEdit>

#include "command_ids.h"
#include "commands.h"
#include "dialogs.h"
#include "document_float_window.h"
#include "frame.h"
#include "image_view.h"
#include "panels/panel_column.h"
#include "tool_options.h"
#include "tools.h"
#include "api/document_bridge.h"
#include "qt_test_support.h"

using namespace pictura;

namespace {

const QKeySequence kUnboundKey(Qt::CTRL | Qt::ALT | Qt::SHIFT | Qt::Key_F12);
const QKeySequence kAmbiguousKey(Qt::CTRL | Qt::ALT | Qt::SHIFT | Qt::Key_F11);

// Send `combination`'s ShortcutOverride to `target`; true when a widget on
// its way up to the window accepted it.
bool overrideAccepted(QWidget* target, QKeyCombination combination)
{
    QKeyEvent override(QEvent::ShortcutOverride, combination.key(),
                       combination.keyboardModifiers());
    override.ignore();
    QCoreApplication::sendEvent(target, &override);
    return override.isAccepted();
}

// Deliver `combination` to `target` as an unclaimed key: the override, then
// the press and release, spontaneous as the platform's are and delivered as
// QTest does (sendEvent clears the flag; a synthetic press makes Qt send a
// second override). True when the override was accepted.
bool sendUnclaimed(QWidget* target, QKeyCombination combination)
{
    const bool accepted = overrideAccepted(target, combination);
    QKeyEvent press(QEvent::KeyPress, combination.key(), combination.keyboardModifiers());
    QSpontaneKeyEvent::setSpontaneous(&press);
    qApp->notify(target, &press);
    QKeyEvent release(QEvent::KeyRelease, combination.key(), combination.keyboardModifiers());
    QSpontaneKeyEvent::setSpontaneous(&release);
    qApp->notify(target, &release);
    return accepted;
}

// Counts the key presses that reach the widget it watches.
class KeyPressCounter : public QObject {
public:
    int presses = 0;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::KeyPress) {
            ++presses;
        }
        return QObject::eventFilter(watched, event);
    }
};

QAction* invertAction(const PicturaMainWindow& window)
{
    return window.registry()->action(commandIdForPath(
        {QStringLiteral("Image"), QStringLiteral("Adjustments"), QStringLiteral("Invert")}));
}

} // namespace

class DocumentFloatKeysTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void cleanupTestCase();

    void toolLetterRoutesFromActiveFloat();
    void menuShortcutRoutesFromActiveFloat();
    void frameShortcutRoutesFromActiveFloat();
    void undoFiresOnceFromFloat();
    void shortcutFiresOnceFromEitherWindow();
    void twoFloatsRouteToTheirDocument();
    void claimedKeyStaysWithWidget();
    void dialogActionsAreNotFired();
    void ambiguousKeyFiresNothing();
    void tabHidesPanelsFromFocusedButton();
    void pressFollowingFocusOutIsSwallowed();

private:
    bool newDoc(const QString& name);
    // Float document `index` in a top-level window and make it the active
    // document. The platform may or may not activate the window; the routing
    // under test does not depend on it.
    DocumentFloatWindow* floatTopLevel(int index);
    QAction* selectAll() const;

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<PicturaMainWindow> window_;
};

bool DocumentFloatKeysTest::newDoc(const QString& name)
{
    return window_->newDocument(name, 32, 32, QStringLiteral("rgb"), 8,
                                QStringLiteral("white"));
}

DocumentFloatWindow* DocumentFloatKeysTest::floatTopLevel(int index)
{
    PanelFloat::setForceChildOverlayForTest(false);
    if (!window_->floatDocumentForTest(index)) {
        return nullptr;
    }
    DocumentFloatWindow* floating = window_->floatWindowForTest(index);
    if (!floating || !floating->isWindow()) {
        return nullptr;
    }
    floating->activateWindow();
    (void)QTest::qWaitForWindowActive(floating, 500);
    window_->setActiveDocumentIndex(index);
    QCoreApplication::processEvents();
    return window_->activeDocumentIndex() == index ? floating : nullptr;
}

QAction* DocumentFloatKeysTest::selectAll() const
{
    window_->registry()->refresh();
    return window_->registry()->action(QString::fromLatin1(command_ids::SelectAll));
}

void DocumentFloatKeysTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    setUnsavedPromptInteractive(false);
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    window_->resize(1100, 700);
    window_->show();
}

void DocumentFloatKeysTest::init()
{
    setNonInteractiveUnsavedChoice(UnsavedChoice::Discard);
    QVERIFY(window_ != nullptr);
    QCOMPARE(window_->documentCount(), 0);
    window_->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(window_.get()));
    window_->setActiveTool(ToolId::Move);
}

void DocumentFloatKeysTest::cleanup()
{
    if (window_) {
        window_->setPanelsHidden(false);
        window_->setActiveTool(ToolId::Move);
        while (window_->documentCount() > 0) {
            window_->closeDocument(0, false);
        }
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }
    PanelFloat::setForceChildOverlayForTest(false);
}

void DocumentFloatKeysTest::cleanupTestCase()
{
    window_.reset();
}

void DocumentFloatKeysTest::toolLetterRoutesFromActiveFloat()
{
    QVERIFY(newDoc(QStringLiteral("Floating")));
    QVERIFY(floatTopLevel(0) != nullptr);
    QCOMPARE(window_->activeTool(), ToolId::Move);

    QVERIFY(sendUnclaimed(window_->canvasAt(0), QKeyCombination(Qt::Key_B)));
    QCOMPARE(window_->activeTool(), ToolId::Brush);
}

void DocumentFloatKeysTest::menuShortcutRoutesFromActiveFloat()
{
    QVERIFY(newDoc(QStringLiteral("Tabbed")));
    QVERIFY(newDoc(QStringLiteral("Floating")));
    QVERIFY(floatTopLevel(1) != nullptr);
    QAction* action = selectAll();
    QVERIFY(action != nullptr);
    QSignalSpy triggered(action, &QAction::triggered);

    QVERIFY(sendUnclaimed(window_->canvasAt(1), QKeyCombination(Qt::ControlModifier, Qt::Key_A)));
    QCOMPARE(triggered.count(), 1);
    QVERIFY(window_->viewAt(1)->has_selection());
    QVERIFY(!window_->viewAt(0)->has_selection());
}

void DocumentFloatKeysTest::frameShortcutRoutesFromActiveFloat()
{
    QVERIFY(newDoc(QStringLiteral("Floating")));
    window_->setActiveTool(ToolId::Brush);
    auto* tools = window_->findChild<ToolController*>();
    QVERIFY(tools != nullptr);
    const PaintOptions* paint = tools->optionsFor<PaintOptions>(ToolId::Brush);
    QVERIFY(paint != nullptr);
    QVERIFY(floatTopLevel(0) != nullptr);
    const int size = paint->size();

    QVERIFY(sendUnclaimed(window_->canvasAt(0), QKeyCombination(Qt::Key_BracketRight)));
    QVERIFY(paint->size() > size);
}

void DocumentFloatKeysTest::undoFiresOnceFromFloat()
{
    QVERIFY(newDoc(QStringLiteral("Floating")));
    QVERIFY(floatTopLevel(0) != nullptr);
    window_->registry()->refresh();
    QAction* invert = invertAction(*window_);
    QVERIFY(invert && invert->isEnabled());
    invert->trigger();
    invert->trigger();
    PictureView* view = window_->viewAt(0);
    const int edited = view->history_index();
    ImageView* canvas = window_->canvasAt(0);

    // Undo is an application shortcut: Qt fires it, so the float leaves it.
    QVERIFY(!overrideAccepted(canvas, QKeyCombination(Qt::ControlModifier, Qt::Key_Z)));
    QTest::keyClick(canvas, Qt::Key_Z, Qt::ControlModifier);
    QCOMPARE(view->history_index(), edited - 1);
}

void DocumentFloatKeysTest::shortcutFiresOnceFromEitherWindow()
{
    QVERIFY(newDoc(QStringLiteral("Tabbed")));
    QVERIFY(newDoc(QStringLiteral("Floating")));
    QVERIFY(floatTopLevel(1) != nullptr);
    QAction* action = selectAll();
    QVERIFY(action != nullptr);
    QSignalSpy triggered(action, &QAction::triggered);

    QTest::keyClick(window_->canvasAt(1), Qt::Key_A, Qt::ControlModifier);
    QCOMPARE(triggered.count(), 1);
    QVERIFY(window_->viewAt(1)->has_selection());
    QVERIFY(!window_->viewAt(0)->has_selection());

    // A parented float shares activation with the frame, so the frame's own
    // isActiveWindow() is already true; wait for Qt's active window instead.
    window_->setActiveDocumentIndex(0);
    window_->activateWindow();
    QTRY_COMPARE(QApplication::activeWindow(), window_.get());
    QCOMPARE(window_->activeDocumentIndex(), 0);
    QTest::keyClick(window_->canvasAt(0), Qt::Key_A, Qt::ControlModifier);
    QCOMPARE(triggered.count(), 2);
    QVERIFY(window_->viewAt(0)->has_selection());
}

void DocumentFloatKeysTest::twoFloatsRouteToTheirDocument()
{
    QVERIFY(newDoc(QStringLiteral("Tabbed")));
    QVERIFY(newDoc(QStringLiteral("FloatA")));
    QVERIFY(newDoc(QStringLiteral("FloatB")));
    QVERIFY(floatTopLevel(1) != nullptr);
    DocumentFloatWindow* second = floatTopLevel(2);
    QVERIFY(second != nullptr);
    QVERIFY(second != window_->floatWindowForTest(1));

    QVERIFY(sendUnclaimed(window_->canvasAt(2), QKeyCombination(Qt::ControlModifier, Qt::Key_A)));
    QVERIFY(window_->viewAt(2)->has_selection());
    QVERIFY(!window_->viewAt(1)->has_selection());
    QVERIFY(!window_->viewAt(0)->has_selection());
}

void DocumentFloatKeysTest::claimedKeyStaysWithWidget()
{
    QVERIFY(newDoc(QStringLiteral("Floating")));
    QVERIFY(floatTopLevel(0) != nullptr);
    auto* edit = new QLineEdit(window_->canvasAt(0));
    edit->show();
    edit->setFocus();

    QTest::keyClick(edit, Qt::Key_B);
    QCOMPARE(edit->text(), QStringLiteral("b"));
    QCOMPARE(window_->activeTool(), ToolId::Move);
    delete edit;
}

void DocumentFloatKeysTest::dialogActionsAreNotFired()
{
    QVERIFY(newDoc(QStringLiteral("Floating")));
    QVERIFY(floatTopLevel(0) != nullptr);
    QVERIFY(window_->registry()->commandForShortcut(kUnboundKey).isEmpty());
    QDialog dialog(window_.get());
    auto* action = new QAction(&dialog);
    action->setShortcut(kUnboundKey);
    dialog.addAction(action);
    dialog.show();
    QSignalSpy triggered(action, &QAction::triggered);

    QVERIFY(!sendUnclaimed(window_->canvasAt(0), kUnboundKey[0]));
    QCOMPARE(triggered.count(), 0);
    dialog.close();
}

void DocumentFloatKeysTest::ambiguousKeyFiresNothing()
{
    QVERIFY(newDoc(QStringLiteral("Floating")));
    QVERIFY(floatTopLevel(0) != nullptr);
    auto* first = new QShortcut(kAmbiguousKey, window_.get());
    auto* second = new QShortcut(kAmbiguousKey, window_.get());
    QSignalSpy firstFired(first, &QShortcut::activated);
    QSignalSpy secondFired(second, &QShortcut::activated);

    QVERIFY(sendUnclaimed(window_->canvasAt(0), kAmbiguousKey[0]));
    QCOMPARE(firstFired.count(), 0);
    QCOMPARE(secondFired.count(), 0);
    delete first;
    delete second;
}

void DocumentFloatKeysTest::tabHidesPanelsFromFocusedButton()
{
    QVERIFY(newDoc(QStringLiteral("Floating")));
    DocumentFloatWindow* floating = floatTopLevel(0);
    QVERIFY(floating != nullptr);
    QWidget* button = floating->minimizeButton();
    QVERIFY(button != nullptr);
    button->setFocusPolicy(Qt::StrongFocus);
    button->setFocus();
    QTRY_COMPARE(QApplication::focusWidget(), button);
    QVERIFY(!window_->panelsHidden());

    // Tab is focus navigation inside a widget's own key handling, so it must
    // fire from the override, before the press reaches the button.
    QTest::keyClick(button, Qt::Key_Tab);
    QVERIFY(window_->panelsHidden());
    QCOMPARE(QApplication::focusWidget(), button);
    QTest::keyClick(button, Qt::Key_Tab);
    QVERIFY(!window_->panelsHidden());
    QCOMPARE(QApplication::focusWidget(), button);
}

void DocumentFloatKeysTest::pressFollowingFocusOutIsSwallowed()
{
    QVERIFY(newDoc(QStringLiteral("Floating")));
    QVERIFY(floatTopLevel(0) != nullptr);
    auto* field = new QLineEdit(window_.get());
    field->show();
    KeyPressCounter counter;
    field->installEventFilter(&counter);
    auto* shortcut = new QShortcut(kUnboundKey, window_.get());
    int fired = 0;
    connect(shortcut, &QShortcut::activated, field, [&fired, field] {
        ++fired;
        field->setFocus();
    });
    const QKeyCombination combination = kUnboundKey[0];

    // The shortcut moves focus out of the float, so the platform delivers the
    // press to the field: it is still swallowed.
    QVERIFY(overrideAccepted(window_->canvasAt(0), combination));
    QCOMPARE(fired, 1);
    QKeyEvent press(QEvent::KeyPress, combination.key(), combination.keyboardModifiers());
    QSpontaneKeyEvent::setSpontaneous(&press);
    qApp->notify(field, &press);
    QCOMPARE(counter.presses, 0);

    // The release ends the claim: a later press of the key reaches the field.
    QKeyEvent release(QEvent::KeyRelease, combination.key(), combination.keyboardModifiers());
    QSpontaneKeyEvent::setSpontaneous(&release);
    qApp->notify(field, &release);
    QKeyEvent again(QEvent::KeyPress, combination.key(), combination.keyboardModifiers());
    QSpontaneKeyEvent::setSpontaneous(&again);
    qApp->notify(field, &again);
    QCOMPARE(counter.presses, 1);
    QCOMPARE(fired, 1);
    delete shortcut;
    delete field;
}

PICTURA_QT_TEST_MAIN(DocumentFloatKeysTest)
#include "tst_document_float_keys.moc"
