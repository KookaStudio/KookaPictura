// Keyboard shortcut sets (ui/keyboard-shortcut-sets): the Set menu, Save Set /
// Save Set As / Delete Set, persistence, Summarize, Use Legacy Channel
// Shortcuts, and workspaces that capture a set.

#include <QtTest/QtTest>

#include <QtCore/QFile>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtGui/QAction>
#include <QtGui/QImage>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QToolButton>

#include <functional>
#include <memory>

#include "shortcut_set_controller.h"
#include "commands.h"
#include "dialogs.h"
#include "frame.h"
#include "image_view.h"
#include "keyboard_shortcuts_dialog.h"
#include "new_workspace_dialog.h"
#include "panels/channels_panel.h"
#include "preferences.h"
#include "shortcut_sets.h"
#include "tools.h"
#include "workspace_store.h"

#include "qt_test_support.h"

using pictura::KeyboardShortcutsDialog;
using Scope = KeyboardShortcutsDialog::Scope;

namespace {

const QString kNew = QString::fromLatin1(pictura::command_ids::FileNew);
const QString kOpen = QString::fromLatin1(pictura::command_ids::FileOpen);
const QString kActual = QString::fromLatin1(pictura::command_ids::ViewActualPixels);
const QString kUiReset = QString::fromLatin1(pictura::command_ids::WindowUiReset);

std::unique_ptr<pictura::CommandRegistry> makeRegistry()
{
    auto registry = std::make_unique<pictura::CommandRegistry>();
    pictura::addDefaultCommands(*registry);
    return registry;
}

QKeySequence key(const char* text) { return QKeySequence(QLatin1String(text)); }

void type(KeyboardShortcutsDialog& dialog, Qt::Key k, Qt::KeyboardModifiers mods = {})
{
    QWidget* field = dialog.captureFieldForTest();
    QVERIFY(field);
    QTest::keyClick(field, k, mods);
}

void click(KeyboardShortcutsDialog& dialog, const char* button)
{
    QPushButton* found = dialog.buttonForTest(QLatin1String(button));
    QVERIFY2(found, button);
    QVERIFY2(found->isEnabled(), button);
    found->click();
}

// Binds `command`'s selected row to a chord and accepts it.
void rebind(KeyboardShortcutsDialog& dialog, const QString& command, Qt::Key k,
            Qt::KeyboardModifiers mods)
{
    QVERIFY(dialog.selectRowForTest(command));
    type(dialog, k, mods);
    click(dialog, "shortcutsAccept");
}

// Answers the next matching modal widget from a timer, as the nested exec
// loop of QInputDialog / QMessageBox hides the caller; start it before the
// click that opens the dialog.
void answerModal(std::function<bool(QWidget*)> handler)
{
    auto* timer = new QTimer(qApp);
    auto busy = std::make_shared<bool>(false);
    timer->setInterval(5);
    QObject::connect(timer, &QTimer::timeout, timer, [timer, busy, handler]() {
        QWidget* modal = QApplication::activeModalWidget();
        if (!modal || *busy) {
            return;
        }
        *busy = true;
        if (handler(modal)) {
            timer->stop();
            timer->deleteLater();
        } else {
            *busy = false;
        }
    });
    timer->start();
}

void answerName(const QString& name)
{
    answerModal([name](QWidget* modal) {
        auto* input = qobject_cast<QInputDialog*>(modal);
        if (!input) {
            return false;
        }
        input->setTextValue(name);
        input->accept();
        return true;
    });
}

void answerBox(QMessageBox::StandardButton button)
{
    answerModal([button](QWidget* modal) {
        auto* box = qobject_cast<QMessageBox*>(modal);
        if (!box || !box->button(button)) {
            return false;
        }
        box->button(button)->click();
        return true;
    });
}

// Opens Edit > Keyboard Shortcuts, runs `body`, then OK (or Cancel).
bool runShortcutsDialog(pictura::PicturaMainWindow& window,
                        const std::function<void(KeyboardShortcutsDialog&)>& body,
                        bool accept = true)
{
    bool ran = false;
    answerModal([&](QWidget* modal) {
        auto* dialog = qobject_cast<KeyboardShortcutsDialog*>(modal);
        if (!dialog || ran) {
            return false;
        }
        ran = true;
        body(*dialog);
        click(*dialog, accept ? "shortcutsOk" : "shortcutsCancel");
        return true;
    });
    window.registry()->dispatch(QString::fromLatin1(pictura::command_ids::EditKeyboardShortcuts));
    return ran;
}

void chooseSet(KeyboardShortcutsDialog& dialog, const QString& name)
{
    QComboBox* combo = dialog.setComboForTest();
    const int index = combo->findData(name);
    QVERIFY2(index >= 0, qPrintable(name));
    combo->setCurrentIndex(index);
}

pictura::ShortcutSet makeSet(const QString& name, const QString& command, const QString& chord)
{
    pictura::ShortcutSet set;
    set.name = name;
    set.commands.insert(command, {chord});
    return set;
}

QString readAll(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

bool openPhoto(pictura::PicturaMainWindow& window, const QTemporaryDir& dir)
{
    QImage image(40, 40, QImage::Format_RGB32);
    image.fill(QColor(100, 150, 200));
    const QString path = dir.filePath(QStringLiteral("photo.png"));
    return image.save(path) && window.openDocumentAtPath(path);
}

pictura::ChannelsPanel* channelsPanel(pictura::PicturaMainWindow& window)
{
    return window.findChild<pictura::ChannelsPanel*>(QStringLiteral("channelsPanel"));
}

} // namespace

class ShortcutSetsTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void init();
    void cleanup();

    void setMenuListsSavedSets();
    void editMarksSetModified();
    void saveOnDefaultsPromptsForName();
    void saveAndSaveAsWriteSets();
    void invalidOrReservedNameRefused();
    void switchingSetLoadsBindings();
    void switchingModifiedSetAsksToSave();
    void deleteSetRemovesFileAndRevertsToDefaults();
    void cancelKeepsActiveSet();
    void activeSetSurvivesRelaunch();
    void missingActiveSetFallsBackToDefaults();
    void summarizeWritesAllThreeSections();
    void summarizeEscapesMarkup();
    void legacyRelabelsChannelsAndMovesActualPixels();
    void legacyChannelKeysWorkFromCanvas();
    void legacyChoiceSurvivesRelaunch();
    void newWorkspaceDialogOffersCapture();
    void workspaceCapturesActiveSet();
    void capturingModifiedShortcutsSavesWorkspaceSet();
    void switchingWorkspaceAppliesCapturedSet();
    void missingCapturedSetFallsBack();
    void workspaceStoreKeepsCapturedSet();
    void workspaceCommandTakesShortcut();
    void captureAsksBeforeReplacingSet();
    void captureKeepsGeneratedNamesWithinLimit();
    void captureSaveFailureIsReported();
    void legacyMoveIsNotSavedInSets();
    void applyingSetUnderLegacyKeepsActualPixelsMoved();
    void loadingSetUnderLegacyIsNotModified();
    void startupDerivesLegacyMove();

private:
    std::unique_ptr<pictura::test::ScopedStateHome> home_;
};

void ShortcutSetsTest::init()
{
    home_ = std::make_unique<pictura::test::ScopedStateHome>();
    QVERIFY(home_->isValid());
}

void ShortcutSetsTest::cleanup()
{
    pictura::resetToolShortcuts();
    pictura::setSaveFileNameProviderForTest({});
    home_.reset();
}

void ShortcutSetsTest::setMenuListsSavedSets()
{
    QVERIFY(pictura::saveShortcutSet(makeSet(QStringLiteral("Zeta"), kNew, QStringLiteral("Ctrl+Alt+N"))));
    QVERIFY(pictura::saveShortcutSet(makeSet(QStringLiteral("alpha"), kNew, QStringLiteral("Ctrl+Alt+N"))));
    auto registry = makeRegistry();
    KeyboardShortcutsDialog dialog(registry.get());
    QComboBox* combo = dialog.setComboForTest();
    QCOMPARE(combo->objectName(), QStringLiteral("shortcutsSet"));
    QCOMPARE(combo->count(), 3);
    QCOMPARE(combo->itemText(0), pictura::defaultShortcutSetLabel());
    QCOMPARE(combo->itemData(1).toString(), QStringLiteral("alpha"));
    QCOMPARE(combo->itemData(2).toString(), QStringLiteral("Zeta"));
    QVERIFY(!dialog.buttonForTest(QStringLiteral("shortcutsDeleteSet"))->isEnabled());
}

void ShortcutSetsTest::editMarksSetModified()
{
    auto registry = makeRegistry();
    KeyboardShortcutsDialog dialog(registry.get());
    QCOMPARE(dialog.setLabelForTest(), pictura::defaultShortcutSetLabel());
    rebind(dialog, kNew, Qt::Key_N, Qt::ControlModifier | Qt::AltModifier);
    QVERIFY2(dialog.setLabelForTest().endsWith(QStringLiteral("(modified)")),
             qPrintable(dialog.setLabelForTest()));
    click(dialog, "shortcutsUndo");
    QCOMPARE(dialog.setLabelForTest(), pictura::defaultShortcutSetLabel());
}

void ShortcutSetsTest::saveOnDefaultsPromptsForName()
{
    auto registry = makeRegistry();
    KeyboardShortcutsDialog dialog(registry.get());
    rebind(dialog, kNew, Qt::Key_N, Qt::ControlModifier | Qt::AltModifier);
    answerName(QStringLiteral("Retouch"));
    click(dialog, "shortcutsSaveSet");
    QCOMPARE(dialog.activeSet(), QStringLiteral("Retouch"));
    QCOMPARE(dialog.setLabelForTest(), QStringLiteral("Retouch"));
    QVERIFY(dialog.buttonForTest(QStringLiteral("shortcutsDeleteSet"))->isEnabled());
    pictura::ShortcutSet set;
    QVERIFY(pictura::loadShortcutSet(QStringLiteral("Retouch"), &set));
    QCOMPARE(set.commands.value(kNew), QStringList{QStringLiteral("Ctrl+Alt+N")});
}

void ShortcutSetsTest::saveAndSaveAsWriteSets()
{
    auto registry = makeRegistry();
    KeyboardShortcutsDialog dialog(registry.get());
    rebind(dialog, kNew, Qt::Key_N, Qt::ControlModifier | Qt::AltModifier);
    answerName(QStringLiteral("A"));
    click(dialog, "shortcutsSaveSetAs");

    pictura::ShortcutSet a;
    QVERIFY(pictura::loadShortcutSet(QStringLiteral("A"), &a));
    QCOMPARE(QStringList(a.commands.keys()), QStringList{kNew});
    QVERIFY(a.tools.isEmpty());

    // Save writes the active set in place.
    dialog.setScopeForTest(Scope::Tools);
    QVERIFY(dialog.selectRowForTest(QStringLiteral("hand")));
    click(dialog, "shortcutsDelete");
    click(dialog, "shortcutsSaveSet");
    QVERIFY(pictura::loadShortcutSet(QStringLiteral("A"), &a));
    QCOMPARE(a.tools.value(QStringLiteral("hand")), QString());
    QVERIFY(a.tools.contains(QStringLiteral("hand")));

    // Save As writes another set and leaves the first alone.
    answerName(QStringLiteral("B"));
    click(dialog, "shortcutsSaveSetAs");
    QCOMPARE(dialog.activeSet(), QStringLiteral("B"));
    pictura::ShortcutSet b;
    QVERIFY(pictura::loadShortcutSet(QStringLiteral("B"), &b));
    QCOMPARE(b.commands, a.commands);
    QCOMPARE(b.tools, a.tools);
    QCOMPARE(pictura::shortcutSetNames(), QStringList({QStringLiteral("A"), QStringLiteral("B")}));

    // An existing name asks before it is replaced.
    answerName(QStringLiteral("A"));
    answerBox(QMessageBox::Yes);
    click(dialog, "shortcutsSaveSetAs");
    QCOMPARE(dialog.activeSet(), QStringLiteral("A"));
}

void ShortcutSetsTest::invalidOrReservedNameRefused()
{
    auto registry = makeRegistry();
    KeyboardShortcutsDialog dialog(registry.get());
    rebind(dialog, kNew, Qt::Key_N, Qt::ControlModifier | Qt::AltModifier);
    const QStringList refused = {QString(), QStringLiteral("   "), QString(65, QLatin1Char('x')),
                                 QStringLiteral("photoshop defaults")};
    for (const QString& name : refused) {
        answerName(name);
        click(dialog, "shortcutsSaveSetAs");
        QVERIFY2(pictura::shortcutSetNames().isEmpty(), qPrintable(name));
        QVERIFY(dialog.activeSet().isEmpty());
        QVERIFY(!dialog.infoTextForTest().isEmpty());
    }
    QVERIFY(pictura::shortcutSetNameError(QStringLiteral("Retouch")).isEmpty());
    QVERIFY(!pictura::shortcutSetNameError(QStringLiteral("Photoshop Defaults")).isEmpty());
}

void ShortcutSetsTest::switchingSetLoadsBindings()
{
    pictura::ShortcutSet set = makeSet(QStringLiteral("S"), kNew, QStringLiteral("Ctrl+Alt+N"));
    set.tools.insert(QStringLiteral("hand"), QString());
    QVERIFY(pictura::saveShortcutSet(set));
    auto registry = makeRegistry();
    KeyboardShortcutsDialog dialog(registry.get());
    chooseSet(dialog, QStringLiteral("S"));
    QCOMPARE(dialog.activeSet(), QStringLiteral("S"));
    QCOMPARE(dialog.setLabelForTest(), QStringLiteral("S"));
    QCOMPARE(dialog.rowShortcutForTest(kNew), QStringLiteral("Ctrl+Alt+N"));
    QCOMPARE(dialog.rowShortcutForTest(kOpen), QStringLiteral("Ctrl+O"));
    dialog.setScopeForTest(Scope::Tools);
    QVERIFY(dialog.rowShortcutForTest(QStringLiteral("hand")).isEmpty());
    QCOMPARE(dialog.rowShortcutForTest(QStringLiteral("move")), QStringLiteral("V"));

    chooseSet(dialog, QString());
    QCOMPARE(dialog.rowShortcutForTest(QStringLiteral("hand")), QStringLiteral("H"));
    dialog.setScopeForTest(Scope::ApplicationMenus);
    QCOMPARE(dialog.rowShortcutForTest(kNew), QStringLiteral("Ctrl+N"));
}

void ShortcutSetsTest::switchingModifiedSetAsksToSave()
{
    QVERIFY(pictura::saveShortcutSet(makeSet(QStringLiteral("S2"), kOpen, QStringLiteral("Ctrl+Alt+O"))));
    auto registry = makeRegistry();
    KeyboardShortcutsDialog dialog(registry.get());
    rebind(dialog, kNew, Qt::Key_N, Qt::ControlModifier | Qt::AltModifier);

    // Save on Photoshop Defaults asks for a name, then the other set loads.
    answerBox(QMessageBox::Save);
    answerName(QStringLiteral("S1"));
    chooseSet(dialog, QStringLiteral("S2"));
    pictura::ShortcutSet s1;
    QVERIFY(pictura::loadShortcutSet(QStringLiteral("S1"), &s1));
    QCOMPARE(s1.commands.value(kNew), QStringList{QStringLiteral("Ctrl+Alt+N")});
    QCOMPARE(dialog.activeSet(), QStringLiteral("S2"));
    QCOMPARE(dialog.rowShortcutForTest(kNew), QStringLiteral("Ctrl+N"));
    QCOMPARE(dialog.rowShortcutForTest(kOpen), QStringLiteral("Ctrl+Alt+O"));

    // Don't Save drops the edits.
    rebind(dialog, kNew, Qt::Key_N, Qt::ControlModifier | Qt::AltModifier);
    answerBox(QMessageBox::Discard);
    chooseSet(dialog, QString());
    QVERIFY(dialog.activeSet().isEmpty());
    QCOMPARE(dialog.rowShortcutForTest(kNew), QStringLiteral("Ctrl+N"));
    pictura::ShortcutSet s2;
    QVERIFY(pictura::loadShortcutSet(QStringLiteral("S2"), &s2));
    QCOMPARE(QStringList(s2.commands.keys()), QStringList{kOpen});
}

void ShortcutSetsTest::deleteSetRemovesFileAndRevertsToDefaults()
{
    auto registry = makeRegistry();
    KeyboardShortcutsDialog dialog(registry.get());
    rebind(dialog, kNew, Qt::Key_N, Qt::ControlModifier | Qt::AltModifier);
    answerName(QStringLiteral("Gone"));
    click(dialog, "shortcutsSaveSet");
    QVERIFY(QFileInfo::exists(pictura::shortcutSetFilePath(QStringLiteral("Gone"))));

    answerBox(QMessageBox::Yes);
    click(dialog, "shortcutsDeleteSet");
    QVERIFY(!QFileInfo::exists(pictura::shortcutSetFilePath(QStringLiteral("Gone"))));
    QVERIFY(dialog.activeSet().isEmpty());
    QCOMPARE(dialog.setComboForTest()->count(), 1);
    QCOMPARE(dialog.rowShortcutForTest(kNew), QStringLiteral("Ctrl+N"));
    QVERIFY(!dialog.buttonForTest(QStringLiteral("shortcutsDeleteSet"))->isEnabled());
}

void ShortcutSetsTest::cancelKeepsActiveSet()
{
    QVERIFY(pictura::saveShortcutSet(makeSet(QStringLiteral("S"), kOpen, QStringLiteral("Ctrl+Alt+O"))));
    auto registry = makeRegistry();
    KeyboardShortcutsDialog dialog(registry.get());
    rebind(dialog, kNew, Qt::Key_N, Qt::ControlModifier | Qt::AltModifier);
    answerBox(QMessageBox::Cancel);
    chooseSet(dialog, QStringLiteral("S"));
    QVERIFY(dialog.activeSet().isEmpty());
    QVERIFY(dialog.setComboForTest()->currentData().toString().isEmpty());
    QCOMPARE(dialog.rowShortcutForTest(kNew), QStringLiteral("Ctrl+Alt+N"));
    QVERIFY(dialog.setLabelForTest().endsWith(QStringLiteral("(modified)")));
}

void ShortcutSetsTest::activeSetSurvivesRelaunch()
{
    {
        auto window = pictura::test::makeMainWindow();
        QVERIFY(runShortcutsDialog(*window, [](KeyboardShortcutsDialog& dialog) {
            rebind(dialog, kNew, Qt::Key_N, Qt::ControlModifier | Qt::AltModifier);
            answerName(QStringLiteral("Retouch"));
            click(dialog, "shortcutsSaveSet");
        }));
        QCOMPARE(window->shortcutSetsForTest().name(), QStringLiteral("Retouch"));
    }
    QCOMPARE(pictura::loadPreferences().shortcutSet, QStringLiteral("Retouch"));
    pictura::resetToolShortcuts();
    auto relaunched = pictura::test::makeMainWindow();
    QCOMPARE(relaunched->shortcutSetsForTest().name(), QStringLiteral("Retouch"));
    QCOMPARE(relaunched->registry()->shortcuts(kNew), QList<QKeySequence>{key("Ctrl+Alt+N")});
    QVERIFY(runShortcutsDialog(*relaunched, [](KeyboardShortcutsDialog& dialog) {
        QCOMPARE(dialog.activeSet(), QStringLiteral("Retouch"));
        QCOMPARE(dialog.setLabelForTest(), QStringLiteral("Retouch"));
    }, false));
}

void ShortcutSetsTest::missingActiveSetFallsBackToDefaults()
{
    {
        auto window = pictura::test::makeMainWindow();
        QVERIFY(runShortcutsDialog(*window, [](KeyboardShortcutsDialog& dialog) {
            rebind(dialog, kNew, Qt::Key_N, Qt::ControlModifier | Qt::AltModifier);
            answerName(QStringLiteral("Retouch"));
            click(dialog, "shortcutsSaveSet");
        }));
    }
    QVERIFY(pictura::deleteShortcutSet(QStringLiteral("Retouch")));
    pictura::resetToolShortcuts();
    auto relaunched = pictura::test::makeMainWindow();
    QVERIFY(relaunched->shortcutSetsForTest().name().isEmpty());
    QVERIFY(runShortcutsDialog(*relaunched, [](KeyboardShortcutsDialog& dialog) {
        QVERIFY(dialog.activeSet().isEmpty());
        QVERIFY(dialog.setLabelForTest().endsWith(QStringLiteral("(modified)")));
    }, false));
}

void ShortcutSetsTest::summarizeWritesAllThreeSections()
{
    QTemporaryDir out;
    QVERIFY(out.isValid());
    const QString path = out.filePath(QStringLiteral("summary.htm"));
    pictura::setSaveFileNameProviderForTest(
        [path](QWidget*, const QString&, const QString&, const QStringList&, QString*) {
            return path;
        });
    auto registry = makeRegistry();
    KeyboardShortcutsDialog dialog(registry.get());
    rebind(dialog, kNew, Qt::Key_N, Qt::ControlModifier | Qt::AltModifier);
    QVERIFY(dialog.selectRowForTest(kOpen));
    click(dialog, "shortcutsDelete");
    click(dialog, "shortcutsSummarize");

    const QString html = readAll(path);
    QVERIFY(html.startsWith(QStringLiteral("<!DOCTYPE html>")));
    QVERIFY(html.contains(QStringLiteral("<h1>Photoshop Defaults</h1>")));
    for (const char* title : {"Application Menus", "Panel Menus", "Tools"}) {
        QVERIFY2(html.contains(QStringLiteral("<h2>%1</h2>").arg(QLatin1String(title))), title);
    }
    QVERIFY(html.contains(QStringLiteral("<tr class=\"group\"><th colspan=\"2\">File</th></tr>")));
    QVERIFY(html.contains(QRegularExpression(QStringLiteral("<td>New[^<]*</td><td>Ctrl\\+Alt\\+N</td>"))));
    QVERIFY2(html.contains(QRegularExpression(QStringLiteral("<td>Open[^<]*</td><td></td>"))),
             "an unbound command is listed");
    QVERIFY(html.contains(QStringLiteral("<td>V</td>")));
}

void ShortcutSetsTest::summarizeEscapesMarkup()
{
    pictura::ShortcutSummaryRow row;
    row.group = QStringLiteral("<g>");
    row.command = QStringLiteral("<i>");
    row.shortcuts = {QStringLiteral("a<b")};
    pictura::ShortcutSummarySection section;
    section.title = QStringLiteral("<s>");
    section.rows = {row};
    const QString html = pictura::summarizeShortcutsHtml(QStringLiteral("<b>&\"x"), {section});
    QVERIFY(!html.contains(QStringLiteral("<b>")));
    QVERIFY(html.contains(QStringLiteral("&lt;b&gt;&amp;&quot;x")));
    QVERIFY(html.contains(QStringLiteral("<td>&lt;i&gt;</td><td>a&lt;b</td>")));

    QTemporaryDir out;
    const QString path = out.filePath(QStringLiteral("summary.htm"));
    pictura::setSaveFileNameProviderForTest(
        [path](QWidget*, const QString&, const QString&, const QStringList&, QString*) {
            return path;
        });
    QVERIFY(pictura::saveShortcutSet(makeSet(QStringLiteral("A<b>&B"), kNew, QStringLiteral("Ctrl+Alt+N"))));
    auto registry = makeRegistry();
    registry->setShortcuts(kNew, {key("Ctrl+Alt+N")});
    KeyboardShortcutsDialog dialog(registry.get());
    dialog.setActiveSet(QStringLiteral("A<b>&B"));
    click(dialog, "shortcutsSummarize");
    const QString written = readAll(path);
    QVERIFY(written.contains(QStringLiteral("A&lt;b&gt;&amp;B")));
    QVERIFY(!written.contains(QStringLiteral("A<b>")));
}

void ShortcutSetsTest::legacyRelabelsChannelsAndMovesActualPixels()
{
    QTemporaryDir dir;
    auto window = pictura::test::makeMainWindow();
    QVERIFY(openPhoto(*window, dir));
    pictura::ChannelsPanel* panel = channelsPanel(*window);
    QVERIFY(panel);
    panel->setView(window->activeView());
    QCOMPARE(panel->channelShortcutForTest(0), QStringLiteral("Ctrl+2"));

    // Undo takes the move back and unticks the box.
    QVERIFY(runShortcutsDialog(*window, [](KeyboardShortcutsDialog& dialog) {
        QCheckBox* legacy = dialog.legacyCheckForTest();
        QCOMPARE(legacy->objectName(), QStringLiteral("shortcutsLegacyChannels"));
        legacy->setChecked(true);
        QCOMPARE(dialog.rowShortcutForTest(kActual), QStringLiteral("Ctrl+Alt+0"));
        QVERIFY(dialog.rowShortcutForTest(kUiReset).isEmpty());
        click(dialog, "shortcutsUndo");
        QVERIFY(!legacy->isChecked());
        QCOMPARE(dialog.rowShortcutForTest(kActual), QStringLiteral("Ctrl+1"));
        legacy->setChecked(true);
    }));
    QVERIFY(window->shortcutSetsForTest().legacyChannelShortcuts());
    QCOMPARE(window->registry()->shortcuts(kActual), QList<QKeySequence>{key("Ctrl+Alt+0")});
    QVERIFY(window->registry()->shortcuts(kUiReset).isEmpty());

    QCOMPARE(panel->channelShortcutForTest(0), QStringLiteral("Ctrl+~"));
    QCOMPARE(panel->channelShortcutForTest(1), QStringLiteral("Ctrl+1"));
    QCOMPARE(panel->channelShortcutForTest(2), QStringLiteral("Ctrl+2"));
    QCOMPARE(panel->channelShortcutForTest(3), QStringLiteral("Ctrl+3"));
    auto* add = panel->findChild<QToolButton*>(QStringLiteral("channelsNew"));
    QVERIFY(add);
    add->click();
    QCOMPARE(panel->channelShortcutForTest(4), QStringLiteral("Ctrl+4"));

    // Switching it off puts Ctrl+1 back on 100%.
    QVERIFY(runShortcutsDialog(*window, [](KeyboardShortcutsDialog& dialog) {
        QVERIFY(dialog.legacyCheckForTest()->isChecked());
        dialog.legacyCheckForTest()->setChecked(false);
        QCOMPARE(dialog.rowShortcutForTest(kActual), QStringLiteral("Ctrl+1"));
    }));
    QCOMPARE(window->registry()->shortcuts(kActual), QList<QKeySequence>{key("Ctrl+1")});
    QCOMPARE(panel->channelShortcutForTest(0), QStringLiteral("Ctrl+2"));
    QCOMPARE(panel->channelShortcutForTest(4), QStringLiteral("Ctrl+6"));
}

void ShortcutSetsTest::legacyChannelKeysWorkFromCanvas()
{
    QTemporaryDir dir;
    auto window = pictura::test::makeMainWindow();
    QVERIFY(runShortcutsDialog(*window, [](KeyboardShortcutsDialog& dialog) {
        dialog.legacyCheckForTest()->setChecked(true);
    }));
    QVERIFY(openPhoto(*window, dir));
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    pictura::ChannelsPanel* panel = channelsPanel(*window);
    pictura::ImageView* canvas = window->imageView();
    QVERIFY(panel && canvas);
    panel->setView(window->activeView());
    canvas->setFocus();
    QCOMPARE(canvas->channelMask(), 0x7);

    QTest::keyClick(canvas, Qt::Key_1, Qt::ControlModifier);
    QCOMPARE(canvas->channelMask(), 0x6);
    QTest::keyClick(canvas, Qt::Key_5, Qt::ControlModifier);
    QCOMPARE(canvas->channelMask(), 0x6);
    QTest::keyClick(canvas, Qt::Key_QuoteLeft, Qt::ControlModifier);
    QCOMPARE(canvas->channelMask(), 0x7);
}

void ShortcutSetsTest::legacyChoiceSurvivesRelaunch()
{
    {
        auto window = pictura::test::makeMainWindow();
        QVERIFY(runShortcutsDialog(*window, [](KeyboardShortcutsDialog& dialog) {
            dialog.legacyCheckForTest()->setChecked(true);
        }));
    }
    QVERIFY(pictura::loadPreferences().legacyChannelShortcuts);
    pictura::resetToolShortcuts();
    QTemporaryDir dir;
    auto relaunched = pictura::test::makeMainWindow();
    QVERIFY(relaunched->shortcutSetsForTest().legacyChannelShortcuts());
    QCOMPARE(relaunched->registry()->shortcuts(kActual), QList<QKeySequence>{key("Ctrl+Alt+0")});
    QVERIFY(openPhoto(*relaunched, dir));
    pictura::ChannelsPanel* panel = channelsPanel(*relaunched);
    QVERIFY(panel);
    panel->setView(relaunched->activeView());
    QCOMPARE(panel->channelShortcutForTest(0), QStringLiteral("Ctrl+~"));
    QVERIFY(runShortcutsDialog(*relaunched, [](KeyboardShortcutsDialog& dialog) {
        QVERIFY(dialog.legacyChannelShortcuts());
        QVERIFY(dialog.legacyCheckForTest()->isChecked());
    }, false));
}

void ShortcutSetsTest::newWorkspaceDialogOffersCapture()
{
    auto window = pictura::test::makeMainWindow();
    bool seen = false;
    answerModal([&](QWidget* modal) {
        auto* dialog = qobject_cast<pictura::NewWorkspaceDialog*>(modal);
        if (!dialog) {
            return false;
        }
        seen = true;
        auto* name = dialog->findChild<QLineEdit*>(QStringLiteral("newWorkspaceName"));
        auto* shortcuts = dialog->findChild<QCheckBox*>(QStringLiteral("newWorkspaceCaptureShortcuts"));
        auto* menus = dialog->findChild<QCheckBox*>(QStringLiteral("newWorkspaceCaptureMenus"));
        if (!name || !shortcuts || !menus || shortcuts->isChecked() || !menus->isEnabled()
            || menus->isChecked()) {
            seen = false;
        } else {
            name->setText(QStringLiteral("Shots"));
            shortcuts->setChecked(true);
        }
        dialog->accept();
        return true;
    });
    QVERIFY(window->registry()->dispatch(QString::fromLatin1(pictura::command_ids::WindowWorkspaceNew)));
    QVERIFY(seen);
    QCOMPARE(window->activeWorkspaceForTest(), QStringLiteral("Shots"));
    pictura::WorkspaceStore store;
    QVERIFY(pictura::loadWorkspaceStore(&store));
    bool found = false;
    for (const pictura::WorkspaceRecord& record : store.workspaces) {
        if (record.name == QStringLiteral("Shots")) {
            found = true;
            QVERIFY(record.capturesShortcuts);
            QVERIFY(record.shortcutSet.isEmpty());
        }
    }
    QVERIFY(found);
}

namespace {

pictura::WorkspaceRecord recordNamed(const QString& name)
{
    pictura::WorkspaceStore store;
    if (pictura::loadWorkspaceStore(&store)) {
        for (const pictura::WorkspaceRecord& record : store.workspaces) {
            if (record.name == name) {
                return record;
            }
        }
    }
    return {};
}

} // namespace

void ShortcutSetsTest::workspaceCapturesActiveSet()
{
    QVERIFY(pictura::saveShortcutSet(makeSet(QStringLiteral("Retouch"), kNew, QStringLiteral("Ctrl+Alt+N"))));
    auto window = pictura::test::makeMainWindow();
    QVERIFY(runShortcutsDialog(*window, [](KeyboardShortcutsDialog& dialog) {
        chooseSet(dialog, QStringLiteral("Retouch"));
    }));
    QCOMPARE(window->shortcutSetsForTest().name(), QStringLiteral("Retouch"));
    QVERIFY(window->createWorkspaceForTest(QStringLiteral("Wide"), true));
    const pictura::WorkspaceRecord record = recordNamed(QStringLiteral("Wide"));
    QVERIFY(record.capturesShortcuts);
    QCOMPARE(record.shortcutSet, QStringLiteral("Retouch"));
    QCOMPARE(pictura::shortcutSetNames(), QStringList{QStringLiteral("Retouch")});

    QVERIFY(window->createWorkspaceForTest(QStringLiteral("Plain")));
    QVERIFY(!recordNamed(QStringLiteral("Plain")).capturesShortcuts);
}

void ShortcutSetsTest::capturingModifiedShortcutsSavesWorkspaceSet()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(runShortcutsDialog(*window, [](KeyboardShortcutsDialog& dialog) {
        rebind(dialog, kNew, Qt::Key_N, Qt::ControlModifier | Qt::AltModifier);
    }));
    QVERIFY(window->shortcutSetsForTest().name().isEmpty());
    QVERIFY(window->createWorkspaceForTest(QStringLiteral("Macro"), true));
    QCOMPARE(window->shortcutSetsForTest().name(), QStringLiteral("Macro"));
    QCOMPARE(recordNamed(QStringLiteral("Macro")).shortcutSet, QStringLiteral("Macro"));
    pictura::ShortcutSet set;
    QVERIFY(pictura::loadShortcutSet(QStringLiteral("Macro"), &set));
    QCOMPARE(set.commands.value(kNew), QStringList{QStringLiteral("Ctrl+Alt+N")});
    QCOMPARE(pictura::loadPreferences().shortcutSet, QStringLiteral("Macro"));
}

void ShortcutSetsTest::switchingWorkspaceAppliesCapturedSet()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(runShortcutsDialog(*window, [](KeyboardShortcutsDialog& dialog) {
        rebind(dialog, kNew, Qt::Key_N, Qt::ControlModifier | Qt::AltModifier);
    }));
    QVERIFY(window->createWorkspaceForTest(QStringLiteral("Macro"), true));
    // A workspace that captured nothing leaves the bindings alone.
    window->switchWorkspaceForTest(QStringLiteral("Essentials"));
    QCOMPARE(window->registry()->shortcuts(kNew), QList<QKeySequence>{key("Ctrl+Alt+N")});
    QVERIFY(runShortcutsDialog(*window, [](KeyboardShortcutsDialog& dialog) {
        chooseSet(dialog, QString());
    }));
    QCOMPARE(window->registry()->shortcuts(kNew), QList<QKeySequence>{key("Ctrl+N")});

    window->switchWorkspaceForTest(QStringLiteral("Macro"));
    QCOMPARE(window->shortcutSetsForTest().name(), QStringLiteral("Macro"));
    QCOMPARE(window->registry()->shortcuts(kNew), QList<QKeySequence>{key("Ctrl+Alt+N")});
}

void ShortcutSetsTest::missingCapturedSetFallsBack()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(runShortcutsDialog(*window, [](KeyboardShortcutsDialog& dialog) {
        rebind(dialog, kNew, Qt::Key_N, Qt::ControlModifier | Qt::AltModifier);
    }));
    QVERIFY(window->createWorkspaceForTest(QStringLiteral("Macro"), true));
    window->switchWorkspaceForTest(QStringLiteral("Essentials"));
    QVERIFY(pictura::deleteShortcutSet(QStringLiteral("Macro")));
    window->switchWorkspaceForTest(QStringLiteral("Macro"));
    QVERIFY(window->shortcutSetsForTest().name().isEmpty());
    QCOMPARE(window->registry()->shortcuts(kNew), QList<QKeySequence>{key("Ctrl+N")});
    const QString message = window->statusBar()->currentMessage();
    QVERIFY2(message.contains(QStringLiteral("\"Macro\"")), qPrintable(message));
}

void ShortcutSetsTest::workspaceStoreKeepsCapturedSet()
{
    pictura::WorkspaceStore store;
    store.activeWorkspace = QStringLiteral("One");
    for (const QString& name : {QStringLiteral("One"), QStringLiteral("Two"), QStringLiteral("Three")}) {
        pictura::WorkspaceRecord record;
        record.id = QStringLiteral("user-") + name;
        record.name = name;
        record.kind = QStringLiteral("user");
        store.workspaces.append(record);
    }
    store.workspaces[0].capturesShortcuts = true;
    store.workspaces[0].shortcutSet = QStringLiteral("Retouch");
    store.workspaces[2].capturesShortcuts = true;
    QVERIFY(pictura::saveWorkspaceStore(store));

    pictura::WorkspaceStore loaded;
    QVERIFY(pictura::loadWorkspaceStore(&loaded));
    QCOMPARE(loaded.workspaces.size(), 3);
    QVERIFY(loaded.workspaces[0].capturesShortcuts);
    QCOMPARE(loaded.workspaces[0].shortcutSet, QStringLiteral("Retouch"));
    QVERIFY(!loaded.workspaces[1].capturesShortcuts);
    QVERIFY(loaded.workspaces[2].capturesShortcuts);
    QVERIFY(loaded.workspaces[2].shortcutSet.isEmpty());

    store.workspaces[0].capturesShortcuts = false;
    QVERIFY(pictura::saveWorkspaceStore(store));
    QVERIFY(pictura::loadWorkspaceStore(&loaded));
    QVERIFY(!loaded.workspaces[0].capturesShortcuts);
}

// Live edit of New that a capture will turn into a set.
static void rebindNew(pictura::PicturaMainWindow& window)
{
    QVERIFY(runShortcutsDialog(window, [](KeyboardShortcutsDialog& dialog) {
        rebind(dialog, kNew, Qt::Key_N, Qt::ControlModifier | Qt::AltModifier);
    }));
}

void ShortcutSetsTest::captureAsksBeforeReplacingSet()
{
    QVERIFY(pictura::saveShortcutSet(makeSet(QStringLiteral("Macro"), kOpen, QStringLiteral("Ctrl+Alt+O"))));
    auto window = pictura::test::makeMainWindow();
    rebindNew(*window);

    // No keeps the unrelated set and saves under a fresh name.
    answerBox(QMessageBox::No);
    QVERIFY(window->createWorkspaceForTest(QStringLiteral("Macro"), true));
    QCOMPARE(window->shortcutSetsForTest().name(), QStringLiteral("Macro shortcuts"));
    pictura::ShortcutSet kept;
    QVERIFY(pictura::loadShortcutSet(QStringLiteral("Macro"), &kept));
    QCOMPARE(kept.commands.value(kOpen), QStringList{QStringLiteral("Ctrl+Alt+O")});
    QVERIFY(!kept.commands.contains(kNew));
    pictura::ShortcutSet fresh;
    QVERIFY(pictura::loadShortcutSet(QStringLiteral("Macro shortcuts"), &fresh));
    QCOMPARE(fresh.commands.value(kNew), QStringList{QStringLiteral("Ctrl+Alt+N")});

    // Yes replaces it.
    QVERIFY(pictura::saveShortcutSet(makeSet(QStringLiteral("Other"), kOpen, QStringLiteral("Ctrl+Alt+O"))));
    auto second = pictura::test::makeMainWindow();
    QVERIFY(runShortcutsDialog(*second, [](KeyboardShortcutsDialog& dialog) {
        chooseSet(dialog, QString());
    }));
    rebindNew(*second);
    answerBox(QMessageBox::Yes);
    QVERIFY(second->createWorkspaceForTest(QStringLiteral("Other"), true));
    QCOMPARE(second->shortcutSetsForTest().name(), QStringLiteral("Other"));
    pictura::ShortcutSet replaced;
    QVERIFY(pictura::loadShortcutSet(QStringLiteral("Other"), &replaced));
    QVERIFY(replaced.commands.contains(kNew));
    QVERIFY(!replaced.commands.contains(kOpen));
}

void ShortcutSetsTest::captureKeepsGeneratedNamesWithinLimit()
{
    const QString base(64, QLatin1Char('x'));
    QVERIFY(pictura::saveShortcutSet(makeSet(base, kOpen, QStringLiteral("Ctrl+Alt+O"))));
    const QString first = base.left(54) + QStringLiteral(" shortcuts");
    QVERIFY(pictura::saveShortcutSet(makeSet(first, kOpen, QStringLiteral("Ctrl+Alt+O"))));
    auto window = pictura::test::makeMainWindow();
    rebindNew(*window);
    answerBox(QMessageBox::No);
    QVERIFY(window->createWorkspaceForTest(base, true));
    const QString name = window->shortcutSetsForTest().name();
    QCOMPARE(name, base.left(52) + QStringLiteral(" shortcuts 2"));
    QVERIFY(name.size() <= 64);
    QVERIFY(pictura::shortcutSetNameError(name).isEmpty());
    QVERIFY(pictura::shortcutSetExists(name));

    // A name that cannot be saved as it is gets the suffix, not a rejection.
    auto other = pictura::test::makeMainWindow();
    QVERIFY(runShortcutsDialog(*other, [](KeyboardShortcutsDialog& dialog) {
        chooseSet(dialog, QString());
    }));
    rebindNew(*other);
    QVERIFY(other->createWorkspaceForTest(QStringLiteral("Photoshop Defaults"), true));
    QCOMPARE(other->shortcutSetsForTest().name(), QStringLiteral("Photoshop Defaults shortcuts"));
}

void ShortcutSetsTest::captureSaveFailureIsReported()
{
    auto window = pictura::test::makeMainWindow();
    rebindNew(*window);
    // A file where the shortcuts directory belongs makes the save fail.
    QDir(pictura::shortcutSetDirectory()).removeRecursively();
    QFile blocker(pictura::shortcutSetDirectory());
    QVERIFY(blocker.open(QIODevice::WriteOnly));
    blocker.close();
    QVERIFY(window->createWorkspaceForTest(QStringLiteral("Doomed"), true));
    QVERIFY(window->shortcutSetsForTest().name().isEmpty());
    QVERIFY(recordNamed(QStringLiteral("Doomed")).shortcutSet.isEmpty());
    const QString message = window->statusBar()->currentMessage();
    QVERIFY2(message.contains(QStringLiteral("Doomed")), qPrintable(message));
    QVERIFY(pictura::loadPreferences().shortcutSet.isEmpty());
}

void ShortcutSetsTest::legacyMoveIsNotSavedInSets()
{
    auto registry = makeRegistry();
    KeyboardShortcutsDialog dialog(registry.get());
    dialog.legacyCheckForTest()->setChecked(true);
    QCOMPARE(dialog.rowShortcutForTest(kActual), QStringLiteral("Ctrl+Alt+0"));
    rebind(dialog, kNew, Qt::Key_N, Qt::ControlModifier | Qt::AltModifier);
    answerName(QStringLiteral("Lg"));
    click(dialog, "shortcutsSaveSet");
    pictura::ShortcutSet set;
    QVERIFY(pictura::loadShortcutSet(QStringLiteral("Lg"), &set));
    QVERIFY(set.commands.contains(kNew));
    QVERIFY(!set.commands.contains(kActual));
    QVERIFY(!set.commands.contains(kUiReset));
    QCOMPARE(dialog.setLabelForTest(), QStringLiteral("Lg"));
}

void ShortcutSetsTest::applyingSetUnderLegacyKeepsActualPixelsMoved()
{
    QVERIFY(pictura::saveShortcutSet(makeSet(QStringLiteral("Macro"), kNew, QStringLiteral("Ctrl+Alt+N"))));
    auto window = pictura::test::makeMainWindow();
    QVERIFY(runShortcutsDialog(*window, [](KeyboardShortcutsDialog& dialog) {
        dialog.legacyCheckForTest()->setChecked(true);
    }));
    QCOMPARE(window->registry()->shortcuts(kActual), QList<QKeySequence>{key("Ctrl+Alt+0")});
    QVERIFY(runShortcutsDialog(*window, [](KeyboardShortcutsDialog& dialog) {
        chooseSet(dialog, QStringLiteral("Macro"));
    }));
    QVERIFY(window->createWorkspaceForTest(QStringLiteral("WS"), true));
    window->switchWorkspaceForTest(QStringLiteral("Essentials"));
    QVERIFY(runShortcutsDialog(*window, [](KeyboardShortcutsDialog& dialog) {
        chooseSet(dialog, QString());
    }));
    QCOMPARE(window->registry()->shortcuts(kActual), QList<QKeySequence>{key("Ctrl+Alt+0")});
    // Switching to a workspace that captured the set re-derives the move.
    window->switchWorkspaceForTest(QStringLiteral("WS"));
    QCOMPARE(window->shortcutSetsForTest().name(), QStringLiteral("Macro"));
    QCOMPARE(window->registry()->shortcuts(kNew), QList<QKeySequence>{key("Ctrl+Alt+N")});
    QCOMPARE(window->registry()->shortcuts(kActual), QList<QKeySequence>{key("Ctrl+Alt+0")});
    QVERIFY(window->registry()->shortcuts(kUiReset).isEmpty());
    // Capturing under legacy leaves the move out of the saved set.
    QVERIFY(runShortcutsDialog(*window, [](KeyboardShortcutsDialog& dialog) {
        rebind(dialog, kOpen, Qt::Key_O, Qt::ControlModifier | Qt::AltModifier);
    }));
    QVERIFY(window->createWorkspaceForTest(QStringLiteral("Cap"), true));
    pictura::ShortcutSet captured;
    QVERIFY(pictura::loadShortcutSet(QStringLiteral("Cap"), &captured));
    QVERIFY(captured.commands.contains(kOpen));
    QVERIFY(!captured.commands.contains(kActual));
    QVERIFY(!captured.commands.contains(kUiReset));
}

void ShortcutSetsTest::loadingSetUnderLegacyIsNotModified()
{
    QVERIFY(pictura::saveShortcutSet(makeSet(QStringLiteral("Macro"), kNew, QStringLiteral("Ctrl+Alt+N"))));
    auto window = pictura::test::makeMainWindow();
    QVERIFY(runShortcutsDialog(*window, [](KeyboardShortcutsDialog& dialog) {
        dialog.legacyCheckForTest()->setChecked(true);
    }));
    QVERIFY(runShortcutsDialog(*window, [](KeyboardShortcutsDialog& dialog) {
        chooseSet(dialog, QStringLiteral("Macro"));
        QCOMPARE(dialog.rowShortcutForTest(kActual), QStringLiteral("Ctrl+Alt+0"));
        QCOMPARE(dialog.setLabelForTest(), QStringLiteral("Macro"));
    }));
    QCOMPARE(window->shortcutSetsForTest().name(), QStringLiteral("Macro"));
    QCOMPARE(window->registry()->shortcuts(kActual), QList<QKeySequence>{key("Ctrl+Alt+0")});
    // Reopening with that set active and legacy on shows it unmodified.
    QVERIFY(runShortcutsDialog(*window, [](KeyboardShortcutsDialog& dialog) {
        QCOMPARE(dialog.setLabelForTest(), QStringLiteral("Macro"));
    }, false));
}

void ShortcutSetsTest::startupDerivesLegacyMove()
{
    pictura::Preferences before = pictura::loadPreferences();
    pictura::Preferences after = before;
    after.legacyChannelShortcuts = true;
    QVERIFY(after.shortcuts.isEmpty());
    QVERIFY(pictura::savePreferences(before, after));
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window->shortcutSetsForTest().legacyChannelShortcuts());
    QCOMPARE(window->registry()->shortcuts(kActual), QList<QKeySequence>{key("Ctrl+Alt+0")});
    QVERIFY(window->registry()->shortcuts(kUiReset).isEmpty());
    for (const QString& id : window->registry()->shortcutOverrides().keys()) {
        QVERIFY2(id == kActual || id == kUiReset, qPrintable(id));
    }
}

void ShortcutSetsTest::workspaceCommandTakesShortcut()
{
    const QString painting = QString::fromLatin1(pictura::command_ids::WindowWorkspacePainting);
    auto window = pictura::test::makeMainWindow();
    QVERIFY(runShortcutsDialog(*window, [&painting](KeyboardShortcutsDialog& dialog) {
        QVERIFY(dialog.selectRowForTest(painting));
        type(dialog, Qt::Key_F7, Qt::ControlModifier | Qt::ShiftModifier);
        QVERIFY(!dialog.buttonForTest(QStringLiteral("shortcutsGoToConflict"))->isVisibleTo(&dialog));
        click(dialog, "shortcutsAccept");
    }));
    QCOMPARE(window->registry()->shortcuts(painting),
             QList<QKeySequence>{key("Ctrl+Shift+F7")});
    QVERIFY(window->activeWorkspaceForTest() != QStringLiteral("Painting"));
    window->show();
    window->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(window.get()));
    QTest::keyClick(window.get(), Qt::Key_F7, Qt::ControlModifier | Qt::ShiftModifier);
    QCOMPARE(window->activeWorkspaceForTest(), QStringLiteral("Painting"));
}

PICTURA_QT_TEST_MAIN(ShortcutSetsTest)
#include "tst_shortcut_sets.moc"
