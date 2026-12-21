// Floating document window chrome (#1771): the header's minimize and maximize
// controls, and the bottom status bar's editable zoom field and Doc sizes
// readout. The suite shares one frame; floats are hosted as in-frame child
// overlays so their geometry is in the document area.

#include <QtTest/QtTest>

#include <QtCore/QPointF>
#include <QtCore/QTemporaryDir>
#include <QtGui/QAction>
#include <QtGui/QGuiApplication>
#include <QtGui/QMouseEvent>
#include <QtGui/QScreen>
#include <QtGui/QShortcut>
#include <QtWidgets/QAbstractButton>
#include <QtWidgets/QApplication>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMenu>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QTabBar>
#include <QtWidgets/QToolButton>

#include "api/document_api.h"
#include "api/view_bridge.h"
#include "commands.h"
#include "document_float_window.h"
#include "document_tile_host.h"
#include "frame.h"
#include "image_view.h"
#include "panels/numeric_field.h"
#include "panels/panel_column.h"
#include "qt_test_support.h"

using namespace pictura;

namespace {

const QString kNewWindow = QStringLiteral("window.arrange.new.window.for.file");
const QString kFloatInWindow = QStringLiteral("window.arrange.float.in.window");
const QString kConsolidate = QStringLiteral("window.arrange.consolidate.all.to.tabs");
const QString kTile = QStringLiteral("window.arrange.tile");

// The `documentFocus` style property of a document label (#1900).
bool hasFocusStyle(const QWidget* widget)
{
    return widget && widget->property("documentFocus").toBool();
}

// A header title reads bold only while its document has focus.
bool titleBold(const QWidget* title)
{
    return title && title->font().bold();
}

bool trigger(PicturaMainWindow& window, const QString& id)
{
    window.registry()->refresh();
    QAction* action = window.registry()->action(id);
    if (!action || !action->isEnabled()) {
        return false;
    }
    action->trigger();
    QCoreApplication::processEvents();
    return true;
}

bool writePsd(const QString& path)
{
    PictureView view;
    return document_api::newDocument(view, 4, 4, QStringLiteral("rgb"), 8,
                                     QStringLiteral("white"))
        && document_api::save(view, path);
}

void sendMouse(QWidget* target, QEvent::Type type, const QPoint& global, Qt::MouseButton button,
               Qt::MouseButtons held)
{
    QMouseEvent event(type, QPointF(target->mapFromGlobal(global)), QPointF(global), button,
                      held, Qt::NoModifier);
    QApplication::sendEvent(target, &event);
}

void dragTabOut(PicturaMainWindow& window, int tab)
{
    auto* bar = window.findChild<QTabBar*>(QStringLiteral("documentTabBar"));
    QVERIFY(bar != nullptr);
    const QPoint from = bar->mapToGlobal(bar->tabRect(tab).center());
    const QPoint to =
        bar->mapToGlobal(QPoint(bar->tabRect(tab).center().x(), bar->height() + 120));
    sendMouse(bar, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
    for (int i = 1; i <= 10; ++i) {
        sendMouse(bar, QEvent::MouseMove, from + (to - from) * i / 10, Qt::NoButton,
                  Qt::LeftButton);
    }
    sendMouse(bar, QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton);
}

QAction* actionWithData(QMenu* menu, const QString& key)
{
    if (!menu) {
        return nullptr;
    }
    for (QAction* action : menu->actions()) {
        if (action->data().toString() == key) {
            return action;
        }
    }
    return nullptr;
}

QStringList menuLabels(QMenu* menu)
{
    QStringList labels;
    if (menu) {
        for (QAction* action : menu->actions()) {
            labels << action->text();
        }
    }
    return labels;
}

const QStringList kReadoutLabels = {
    QStringLiteral("Document Sizes"),   QStringLiteral("Document Profile"),
    QStringLiteral("Document Dimensions"), QStringLiteral("Measurement Scale"),
    QStringLiteral("Scratch Sizes"),    QStringLiteral("Efficiency"),
    QStringLiteral("Timing"),           QStringLiteral("Current Tool"),
    QStringLiteral("32-bit Exposure"),  QStringLiteral("Save Progress"),
    QStringLiteral("Smart Objects"),    QStringLiteral("Layer Count"),
};

} // namespace

class DocumentFloatChromeTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void cleanupTestCase();

    void floatIsItsOwnWindow();
    void minimizeSendsToTaskbar();
    void maximizeFillsScreenAndRestores();
    void statusZoomFollowsAndDrivesTheWindow();
    void statusShowsDocumentSizes();
    void detachedWindowIsStandalone();
    void floatReadoutMenuEntries();
    void floatReadoutDefaultsAndSwitches();
    void floatReadoutFollowsDocument();
    void floatRedocksAsTab();
    void mainStatusReadoutMenuEntries();
    void newImageOpensAsTabInActiveFloat();
    void openedFileJoinsActiveFloat();
    void tabbedDocumentHasFocus();
    void floatingDocumentHasFocus();
    void cyclingMovesFocusEmphasis();
    void dockingKeepsFocusEmphasis();
    void closingFloatFocusesRemainingTab();
    void tileHeadersFollowFocus();
    void themeGreysUnfocusedLabels();
    void singleDocumentFloatHasNoTabs();
    void secondDocumentShowsFloatTabs();

private:
    bool newDoc(const QString& name);
    DocumentFloatWindow* floatFirstDocument();
    DocumentFloatWindow* floatFirstDocumentTopLevel();
    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<PicturaMainWindow> window_;
};

bool DocumentFloatChromeTest::newDoc(const QString& name)
{
    return window_->newDocument(name, 64, 64, QStringLiteral("rgb"), 8,
                                QStringLiteral("white"));
}

DocumentFloatWindow* DocumentFloatChromeTest::floatFirstDocument()
{
    PanelFloat::setForceChildOverlayForTest(true);
    if (!window_->floatDocumentForTest(0)) {
        return nullptr;
    }
    QCoreApplication::processEvents();
    return window_->floatWindowForTest(0);
}

DocumentFloatWindow* DocumentFloatChromeTest::floatFirstDocumentTopLevel()
{
    PanelFloat::setForceChildOverlayForTest(false);
    if (!window_->floatDocumentForTest(0)) {
        return nullptr;
    }
    QCoreApplication::processEvents();
    return window_->floatWindowForTest(0);
}

void DocumentFloatChromeTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    window_->resize(1100, 700);
    window_->show();
}

void DocumentFloatChromeTest::init()
{
    PanelFloat::setForceChildOverlayForTest(true);
    QVERIFY(window_ != nullptr);
    QCOMPARE(window_->documentCount(), 0);
    window_->resize(1100, 700);
    QTRY_COMPARE(window_->size(), QSize(1100, 700));
    window_->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(window_.get()));
}

void DocumentFloatChromeTest::cleanup()
{
    if (window_) {
        while (window_->documentCount() > 0) {
            window_->closeDocument(0, false);
        }
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }
    PanelFloat::setForceChildOverlayForTest(false);
}

void DocumentFloatChromeTest::cleanupTestCase()
{
    window_.reset();
}

void DocumentFloatChromeTest::floatIsItsOwnWindow()
{
    QVERIFY(newDoc(QStringLiteral("Own")));
    DocumentFloatWindow* floating = floatFirstDocumentTopLevel();
    QVERIFY(floating != nullptr);
    QVERIFY(floating->isWindow());
    QCOMPARE(floating->windowType(), Qt::Window);
    QVERIFY(floating->windowFlags().testFlag(Qt::FramelessWindowHint));
    QVERIFY2(!floating->windowIcon().isNull(), "the float carries the Pictura icon");
}

void DocumentFloatChromeTest::minimizeSendsToTaskbar()
{
    QVERIFY(newDoc(QStringLiteral("Min")));
    DocumentFloatWindow* floating = floatFirstDocumentTopLevel();
    QVERIFY(floating != nullptr);
    QAbstractButton* minimize = floating->minimizeButton();
    QVERIFY(minimize != nullptr);
    QVERIFY(floating->isVisible());
    QVERIFY(!floating->isMinimized());

    QTest::mouseClick(minimize, Qt::LeftButton);
    QVERIFY2(floating->isMinimized(), "minimize sends the window to the taskbar");

    // Activating the document again (Window menu or cycling) restores it.
    window_->documentRegistry()->activateWindowForTest(0, 0);
    QCoreApplication::processEvents();
    QVERIFY(!floating->isMinimized());
    QVERIFY(floating->isVisible());
}

void DocumentFloatChromeTest::maximizeFillsScreenAndRestores()
{
    QVERIFY(newDoc(QStringLiteral("Max")));
    DocumentFloatWindow* floating = floatFirstDocumentTopLevel();
    QVERIFY(floating != nullptr);
    QAbstractButton* maximize = floating->maximizeButton();
    QVERIFY(maximize != nullptr);
    const QRect before = floating->globalGeometry();
    QScreen* screen = floating->screen() ? floating->screen() : QGuiApplication::primaryScreen();
    QVERIFY(screen != nullptr);
    const QRect available = screen->availableGeometry();
    QVERIFY(available.isValid());

    QTest::mouseClick(maximize, Qt::LeftButton);
    QVERIFY(floating->isMaximized());
    QCOMPARE(floating->globalGeometry(), available);

    QTest::mouseClick(maximize, Qt::LeftButton);
    QVERIFY(!floating->isMaximized());
    QCOMPARE(floating->globalGeometry(), before);
}

void DocumentFloatChromeTest::statusZoomFollowsAndDrivesTheWindow()
{
    QVERIFY(newDoc(QStringLiteral("Zoom")));
    QVERIFY(trigger(*window_, kNewWindow));
    QCOMPARE(window_->windowCountForTest(0), 2);
    QVERIFY(trigger(*window_, kFloatInWindow));
    DocumentFloatWindow* floating = window_->windowFloatForTest(0, 1);
    QVERIFY(floating != nullptr);
    ImageView* floated = window_->windowCanvasForTest(0, 1);
    ImageView* tabbed = window_->windowCanvasForTest(0, 0);
    QVERIFY(floated && tabbed);
    QCoreApplication::processEvents();

    floated->setZoom(2.0, QPointF(floated->width() / 2.0, floated->height() / 2.0));
    QCoreApplication::processEvents();
    auto* field = qobject_cast<NumericField*>(floating->zoomField());
    QVERIFY(field != nullptr);
    QCOMPARE(qRound(field->value()), 200);

    auto* edit = field->findChild<QLineEdit*>(QStringLiteral("documentFloatZoomEdit"));
    QVERIFY(edit != nullptr);
    edit->setText(QStringLiteral("50"));
    QTest::keyClick(edit, Qt::Key_Return);
    QCoreApplication::processEvents();
    QCOMPARE(qRound(floated->zoom() * 100.0), 50);
    QCOMPARE(qRound(tabbed->zoom() * 100.0), 100);
}

void DocumentFloatChromeTest::statusShowsDocumentSizes()
{
    QVERIFY(newDoc(QStringLiteral("Sizes")));
    DocumentFloatWindow* floating = floatFirstDocument();
    QVERIFY(floating != nullptr);
    window_->registry()->refresh();
    QAction* sizes = actionWithData(floating->readoutMenu(), QStringLiteral("sizes"));
    QVERIFY(sizes != nullptr);
    sizes->trigger();
    QCoreApplication::processEvents();
    auto* label = qobject_cast<QLabel*>(floating->docSizesLabel());
    QVERIFY(label != nullptr);
    QVERIFY2(label->text().startsWith(QStringLiteral("Doc: ")), qPrintable(label->text()));
    QVERIFY(label->text().contains(QLatin1Char('/')));
}

void DocumentFloatChromeTest::detachedWindowIsStandalone()
{
    QVERIFY(newDoc(QStringLiteral("First")));
    QVERIFY(newDoc(QStringLiteral("Second")));
    dragTabOut(*window_, 1);
    QTRY_VERIFY(window_->floatWindowForTest(1) != nullptr);
    QCOMPARE(window_->tabOfDocumentForTest(1), -1);
    QCOMPARE(window_->tabOfDocumentForTest(0), 0);
    QCOMPARE(window_->findChildren<DocumentFloatWindow*>().size(), 1);

    DocumentFloatWindow* floating = window_->floatWindowForTest(1);
    QVERIFY(floating != nullptr);
    QVERIFY(floating->isVisible());
    QVERIFY(!floating->tabBar()->isVisible());
    QWidget* icon = floating->headerIcon();
    QVERIFY(icon != nullptr);
    auto* iconLabel = qobject_cast<QLabel*>(icon);
    QVERIFY(iconLabel != nullptr);
    QVERIFY(!iconLabel->pixmap().isNull());
    QVERIFY(floating->headerTitle() != nullptr);
    QVERIFY(floating->headerText().startsWith(QStringLiteral("Untitled-")));
    QVERIFY(floating->minimizeButton() != nullptr);
    QVERIFY(floating->maximizeButton() != nullptr);
    QVERIFY(floating->closeButton() != nullptr);
    QVERIFY(floating->zoomField() != nullptr);
    QVERIFY(floating->statusOptionsButton() != nullptr);
    QVERIFY(floating->readoutLabel() != nullptr);
    QWidget* separator =
        floating->findChild<QWidget*>(QStringLiteral("documentFloatStatusSeparator"));
    QVERIFY(separator != nullptr && separator->isVisible());
}

void DocumentFloatChromeTest::floatReadoutMenuEntries()
{
    QVERIFY(newDoc(QStringLiteral("Menu")));
    DocumentFloatWindow* floating = floatFirstDocument();
    QVERIFY(floating != nullptr);
    QMenu* menu = floating->readoutMenu();
    QVERIFY(menu != nullptr);
    QCOMPARE(menuLabels(menu), kReadoutLabels);

    int checked = 0;
    QAction* active = nullptr;
    for (QAction* action : menu->actions()) {
        if (action->isChecked()) {
            ++checked;
            active = action;
        }
    }
    QCOMPARE(checked, 1);
    QVERIFY(active != nullptr);
    QCOMPARE(active->data().toString(), QStringLiteral("dimensions"));
}

void DocumentFloatChromeTest::floatReadoutDefaultsAndSwitches()
{
    QVERIFY(newDoc(QStringLiteral("Defaults")));
    DocumentFloatWindow* floating = floatFirstDocument();
    QVERIFY(floating != nullptr);
    window_->registry()->refresh();
    auto* label = qobject_cast<QLabel*>(floating->docSizesLabel());
    QVERIFY(label != nullptr);
    QCOMPARE(label->text(), QStringLiteral("64 px x 64 px (72 ppi)"));
    auto* zoom = qobject_cast<NumericField*>(floating->zoomField());
    QVERIFY(zoom != nullptr);
    QCOMPARE(qRound(zoom->value()), 100);

    QAction* sizes = actionWithData(floating->readoutMenu(), QStringLiteral("sizes"));
    QVERIFY(sizes != nullptr);
    sizes->trigger();
    QCoreApplication::processEvents();
    QVERIFY2(label->text().startsWith(QStringLiteral("Doc: ")), qPrintable(label->text()));
    QVERIFY(sizes->isChecked());
    QAction* dimensions =
        actionWithData(floating->readoutMenu(), QStringLiteral("dimensions"));
    QVERIFY(dimensions != nullptr && !dimensions->isChecked());

    QAction* layers = actionWithData(floating->readoutMenu(), QStringLiteral("layerCount"));
    QVERIFY(layers != nullptr);
    layers->trigger();
    QCoreApplication::processEvents();
    QCOMPARE(label->text(), QStringLiteral("1 Layer"));
    QVERIFY(layers->isChecked());
    QVERIFY(!sizes->isChecked());
}

void DocumentFloatChromeTest::floatReadoutFollowsDocument()
{
    QVERIFY(newDoc(QStringLiteral("Follow")));
    DocumentFloatWindow* floating = floatFirstDocument();
    QVERIFY(floating != nullptr);
    window_->registry()->refresh();
    auto* label = qobject_cast<QLabel*>(floating->docSizesLabel());
    QVERIFY(label != nullptr);
    QCOMPARE(label->text(), QStringLiteral("64 px x 64 px (72 ppi)"));

    CommandParams params;
    params.values.insert(QStringLiteral("width"), 32);
    params.values.insert(QStringLiteral("height"), 24);
    params.values.insert(QStringLiteral("resample"), QStringLiteral("bicubic"));
    QVERIFY(window_->registry()->executeRecorded(
        commandIdForPath({QStringLiteral("Image"), QStringLiteral("Image Size…")}), params));
    QCoreApplication::processEvents();
    window_->refresh();
    QCOMPARE(label->text(), QStringLiteral("32 px x 24 px (72 ppi)"));

    QAction* layers = actionWithData(floating->readoutMenu(), QStringLiteral("layerCount"));
    QVERIFY(layers != nullptr);
    layers->trigger();
    QCoreApplication::processEvents();
    QCOMPARE(label->text(), QStringLiteral("1 Layer"));
    QVERIFY(window_->activeView()->add_layer(-1) >= 0);
    window_->refresh();
    QCOMPARE(label->text(), QStringLiteral("2 Layers"));

    QAction* currentTool = actionWithData(floating->readoutMenu(), QStringLiteral("currentTool"));
    QVERIFY(currentTool != nullptr);
    currentTool->trigger();
    QCoreApplication::processEvents();
    QCOMPARE(label->text(), QString::fromLatin1(toolInfo(ToolId::Move).label));
    window_->setActiveTool(ToolId::Brush);
    QCoreApplication::processEvents();
    QCOMPARE(label->text(), QString::fromLatin1(toolInfo(ToolId::Brush).label));
}

void DocumentFloatChromeTest::floatRedocksAsTab()
{
    QVERIFY(newDoc(QStringLiteral("First")));
    QVERIFY(newDoc(QStringLiteral("Second")));
    dragTabOut(*window_, 1);
    QTRY_VERIFY(window_->floatWindowForTest(1) != nullptr);
    DocumentFloatWindow* floating = window_->floatWindowForTest(1);
    QVERIFY(floating != nullptr);
    QWidget* header = floating->header();
    const QPoint at = header->mapToGlobal(QPoint(header->width() / 2, header->height() / 2));
    sendMouse(header, QEvent::MouseButtonDblClick, at, Qt::LeftButton, Qt::LeftButton);
    QTRY_VERIFY(window_->floatWindowForTest(1) == nullptr);
    auto* bar = window_->findChild<QTabBar*>(QStringLiteral("documentTabBar"));
    QVERIFY(bar != nullptr);
    QCOMPARE(bar->count(), 2);
    QCOMPARE(window_->tabOfDocumentForTest(1), 1);
    QCOMPARE(window_->activeDocumentIndex(), 1);
}

void DocumentFloatChromeTest::mainStatusReadoutMenuEntries()
{
    QVERIFY(newDoc(QStringLiteral("MainMenu")));
    auto* button = window_->findChild<QToolButton*>(QStringLiteral("statusOptionsButton"));
    QVERIFY(button != nullptr);
    QMenu* menu = button->menu();
    QVERIFY(menu != nullptr);
    QCOMPARE(menuLabels(menu), kReadoutLabels);
    QAction* sizes = actionWithData(menu, QStringLiteral("sizes"));
    QAction* dimensions = actionWithData(menu, QStringLiteral("dimensions"));
    QVERIFY(sizes && dimensions);
    QVERIFY(sizes->isChecked());
    dimensions->trigger();
    QCoreApplication::processEvents();
    auto* label = window_->findChild<QLabel*>(QStringLiteral("statusSizeLabel"));
    QVERIFY(label != nullptr);
    QCOMPARE(label->text(), QStringLiteral("64 px x 64 px (72 ppi)"));
    QVERIFY(dimensions->isChecked());
    sizes->trigger();
    QCoreApplication::processEvents();
    QVERIFY2(label->text().startsWith(QStringLiteral("Doc: ")), qPrintable(label->text()));
}

// A new document created while a float is active opens as a tab in that float,
// not in the hidden tab strip behind it.
void DocumentFloatChromeTest::newImageOpensAsTabInActiveFloat()
{
    QVERIFY(newDoc(QStringLiteral("First")));
    DocumentFloatWindow* floating = floatFirstDocument();
    QVERIFY(floating != nullptr);
    QCOMPARE(floating->windows().size(), 1);

    QVERIFY(newDoc(QStringLiteral("Second")));
    QCoreApplication::processEvents();
    QCOMPARE(window_->documentCount(), 2);
    QCOMPARE(floating->windows().size(), 2);
    QCOMPARE(window_->windowFloatForTest(1, 0), floating);
    QCOMPARE(window_->activeDocumentIndex(), 1);
    QVERIFY(floating->isAncestorOf(window_->imageView()));
    QCOMPARE(window_->tabOfDocumentForTest(0), -1);
    QCOMPARE(window_->tabOfDocumentForTest(1), -1);
}

// Opening a file while a float is active adds the loaded document as a tab in
// that float, so it is not hidden in the tab strip behind the float.
void DocumentFloatChromeTest::openedFileJoinsActiveFloat()
{
    QVERIFY(newDoc(QStringLiteral("Floating")));
    DocumentFloatWindow* floating = floatFirstDocument();
    QVERIFY(floating != nullptr);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("open.psd"));
    QVERIFY(writePsd(path));
    window_->startOpenPath(path);
    QTRY_VERIFY(window_->isLoadingDocument(1));
    QTRY_VERIFY(!window_->isLoadingDocument(1));

    QTRY_COMPARE(floating->windows().size(), 2);
    QCOMPARE(window_->windowFloatForTest(1, 0), floating);
    QVERIFY(floating->isAncestorOf(window_->canvasAt(1)));
    QVERIFY(floating->isAncestorOf(window_->canvasAt(0)));
    QCOMPARE(window_->tabOfDocumentForTest(1), -1);
}

void DocumentFloatChromeTest::tabbedDocumentHasFocus()
{
    QVERIFY(newDoc(QStringLiteral("Tabbed")));
    QVERIFY(newDoc(QStringLiteral("Floating")));
    QVERIFY(window_->floatDocumentForTest(1));
    DocumentFloatWindow* floating = window_->floatWindowForTest(1);
    QVERIFY(floating != nullptr);
    auto* strip = window_->findChild<QTabBar*>(QStringLiteral("documentTabBar"));
    QVERIFY(strip != nullptr);

    window_->setActiveDocumentIndex(0);
    QCOMPARE(window_->activeDocumentIndex(), 0);
    QVERIFY(hasFocusStyle(strip));
    QVERIFY(!hasFocusStyle(floating->headerTitle()));
    QVERIFY(!titleBold(floating->headerTitle()));
}

void DocumentFloatChromeTest::floatingDocumentHasFocus()
{
    QVERIFY(newDoc(QStringLiteral("Tabbed")));
    QVERIFY(newDoc(QStringLiteral("Floating")));
    QVERIFY(window_->floatDocumentForTest(1));
    DocumentFloatWindow* floating = window_->floatWindowForTest(1);
    QVERIFY(floating != nullptr);
    auto* strip = window_->findChild<QTabBar*>(QStringLiteral("documentTabBar"));
    QVERIFY(strip != nullptr);
    window_->setActiveDocumentIndex(0);
    QVERIFY(!titleBold(floating->headerTitle()));

    window_->setActiveDocumentIndex(1);
    QCOMPARE(window_->activeDocumentIndex(), 1);
    QVERIFY(titleBold(floating->headerTitle()));
    QVERIFY(hasFocusStyle(floating->headerTitle()));
    QVERIFY(!hasFocusStyle(strip));
    // The strip's current tab paints unselected, so it greys like the others.
    QVERIFY(!paintTabAsSelected(strip, strip->currentIndex()));
}

void DocumentFloatChromeTest::cyclingMovesFocusEmphasis()
{
    QVERIFY(newDoc(QStringLiteral("Tabbed")));
    QVERIFY(newDoc(QStringLiteral("Floating")));
    QVERIFY(window_->floatDocumentForTest(1));
    DocumentFloatWindow* floating = window_->floatWindowForTest(1);
    QVERIFY(floating != nullptr);
    auto* strip = window_->findChild<QTabBar*>(QStringLiteral("documentTabBar"));
    QVERIFY(strip != nullptr);
    window_->setActiveDocumentIndex(0);
    QShortcut* next = nullptr;
    for (QShortcut* shortcut : window_->findChildren<QShortcut*>()) {
        if (shortcut->key() == QKeySequence(Qt::CTRL | Qt::Key_Tab)) {
            next = shortcut;
        }
    }
    QVERIFY(next != nullptr);
    // Focus changes must not repolish the strip: its font measures and elides
    // the inactive tabs.
    const QFont stripFont = strip->font();

    emit next->activated();
    QCOMPARE(window_->activeDocumentIndex(), 1);
    QVERIFY(titleBold(floating->headerTitle()));
    QVERIFY(!hasFocusStyle(strip));

    emit next->activated();
    QCOMPARE(window_->activeDocumentIndex(), 0);
    QVERIFY(!titleBold(floating->headerTitle()));
    QVERIFY(hasFocusStyle(strip));
    QVERIFY(paintTabAsSelected(strip, strip->currentIndex()));
    QCOMPARE(strip->font(), stripFont);
}

void DocumentFloatChromeTest::dockingKeepsFocusEmphasis()
{
    QVERIFY(newDoc(QStringLiteral("Tabbed")));
    QVERIFY(newDoc(QStringLiteral("Floating")));
    QVERIFY(window_->floatDocumentForTest(1));
    window_->setActiveDocumentIndex(1);
    auto* strip = window_->findChild<QTabBar*>(QStringLiteral("documentTabBar"));
    QVERIFY(strip != nullptr);
    QVERIFY(!hasFocusStyle(strip));

    QVERIFY(trigger(*window_, kConsolidate));
    QCOMPARE(window_->activeDocumentIndex(), 1);
    QVERIFY(hasFocusStyle(strip));
}

void DocumentFloatChromeTest::closingFloatFocusesRemainingTab()
{
    QVERIFY(newDoc(QStringLiteral("Tabbed")));
    QVERIFY(newDoc(QStringLiteral("Floating")));
    QVERIFY(window_->floatDocumentForTest(1));
    window_->setActiveDocumentIndex(1);
    auto* strip = window_->findChild<QTabBar*>(QStringLiteral("documentTabBar"));
    QVERIFY(strip != nullptr);
    QVERIFY(!hasFocusStyle(strip));

    window_->closeDocument(1, false);
    QCoreApplication::processEvents();
    QCOMPARE(window_->documentCount(), 1);
    QCOMPARE(window_->activeDocumentIndex(), 0);
    QVERIFY(hasFocusStyle(strip));
    QVERIFY(paintTabAsSelected(strip, strip->currentIndex()));
}

void DocumentFloatChromeTest::tileHeadersFollowFocus()
{
    QVERIFY(newDoc(QStringLiteral("One")));
    QVERIFY(newDoc(QStringLiteral("Two")));
    QVERIFY(newDoc(QStringLiteral("Three")));
    QVERIFY(trigger(*window_, kTile));
    DocumentTilePane* second = window_->tilePaneForTest(1);
    QVERIFY(second != nullptr && second->onActivated);

    second->onActivated();
    QCOMPARE(window_->activeDocumentIndex(), 1);
    for (int i = 0; i < 3; ++i) {
        DocumentTilePane* pane = window_->tilePaneForTest(i);
        QVERIFY(pane != nullptr);
        QCOMPARE(titleBold(pane->headerTitle()), i == 1);
    }
}

void DocumentFloatChromeTest::themeGreysUnfocusedLabels()
{
    const QString sheet = qApp->styleSheet();
    QVERIFY(sheet.contains(QStringLiteral("QTabBar#documentTabBar::tab:!selected {")));
    QVERIFY(sheet.contains(QStringLiteral(
        "QLabel#documentFloatTitle[documentFocus=\"false\"], "
        "QLabel#documentTileTitle[documentFocus=\"false\"]")));
    QVERIFY(sheet.contains(QStringLiteral("QTabWidget#documentFloatTabs QTabBar::tab:!selected {")));
}

void DocumentFloatChromeTest::singleDocumentFloatHasNoTabs()
{
    QVERIFY(newDoc(QStringLiteral("Alone")));
    DocumentFloatWindow* floating = floatFirstDocument();
    QVERIFY(floating != nullptr);
    QCOMPARE(floating->tabBar()->count(), 1);
    QVERIFY(!floating->tabBar()->isVisible());
    QVERIFY(floating->headerText().startsWith(QStringLiteral("Untitled-")));
    QCOMPARE(floating->headerText(), floating->windowTitle());
}

void DocumentFloatChromeTest::secondDocumentShowsFloatTabs()
{
    QVERIFY(newDoc(QStringLiteral("First")));
    DocumentFloatWindow* floating = floatFirstDocument();
    QVERIFY(floating != nullptr);
    QVERIFY(!floating->tabBar()->isVisible());
    window_->setActiveDocumentIndex(0);

    QVERIFY(newDoc(QStringLiteral("Second")));
    QCoreApplication::processEvents();
    QCOMPARE(floating->tabBar()->count(), 2);
    QVERIFY(floating->tabBar()->isVisible());

    window_->closeDocument(1, false);
    QCoreApplication::processEvents();
    QCOMPARE(floating->tabBar()->count(), 1);
    QVERIFY(!floating->tabBar()->isVisible());
}

PICTURA_QT_TEST_MAIN(DocumentFloatChromeTest)
#include "tst_document_float_chrome.moc"
