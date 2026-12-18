// Floating document window chrome (#1771): the header's minimize and maximize
// controls, and the bottom status bar's editable zoom field and Doc sizes
// readout. The suite shares one frame; floats are hosted as in-frame child
// overlays so their geometry is in the document area.

#include <QtTest/QtTest>

#include <QtCore/QPointF>
#include <QtCore/QTemporaryDir>
#include <QtGui/QAction>
#include <QtGui/QGuiApplication>
#include <QtGui/QScreen>
#include <QtGui/QShortcut>
#include <QtWidgets/QAbstractButton>
#include <QtWidgets/QApplication>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QTabBar>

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
    auto* label = qobject_cast<QLabel*>(floating->docSizesLabel());
    QVERIFY(label != nullptr);
    QVERIFY2(label->text().startsWith(QStringLiteral("Doc: ")), qPrintable(label->text()));
    QVERIFY(label->text().contains(QLatin1Char('/')));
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
