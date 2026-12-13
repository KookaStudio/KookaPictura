// Window > Arrange layout presets (#1836): Tile All Vertically/Horizontally,
// the 2-up and 3-up blocks, 3-up Stacked, 4-up, 6-up, Match Rotation, and the
// submenu's section separators. The suite shares one frame; cleanup() closes
// every document so each function starts empty.

#include <QtTest/QtTest>

#include <QtGui/QAction>
#include <QtWidgets/QApplication>
#include <QtWidgets/QMenu>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QTabBar>

#include "commands.h"
#include "dialogs.h"
#include "document_tile_host.h"
#include "frame.h"
#include "image_view.h"
#include "panels/panel_column.h"

#include "qt_test_support.h"

using namespace pictura;

namespace {

const QString kTile = QStringLiteral("window.arrange.tile");
const QString kTileAllVertically = QStringLiteral("window.arrange.tile.all.vertically");
const QString kTileAllHorizontally = QStringLiteral("window.arrange.tile.all.horizontally");
const QString kTwoUpHorizontal = QStringLiteral("window.arrange.2.up.horizontal");
const QString kTwoUpVertical = QStringLiteral("window.arrange.2.up.vertical");
const QString kThreeUpHorizontal = QStringLiteral("window.arrange.3.up.horizontal");
const QString kThreeUpVertical = QStringLiteral("window.arrange.3.up.vertical");
const QString kThreeUpStacked = QStringLiteral("window.arrange.3.up.stacked");
const QString kFourUp = QStringLiteral("window.arrange.4.up");
const QString kSixUp = QStringLiteral("window.arrange.6.up");
const QString kMatchRotation = QStringLiteral("window.arrange.match.rotation");

const QStringList kLayoutIds = {
    kTileAllVertically,     kTileAllHorizontally, kTwoUpHorizontal,
    kTwoUpVertical,         kThreeUpHorizontal,   kThreeUpVertical,
    kThreeUpStacked,        kFourUp,              kSixUp,
};

bool sameRow(const DocumentTilePane* first, const DocumentTilePane* second)
{
    return qAbs(first->y() - second->y()) <= 1;
}

bool sameColumn(const DocumentTilePane* first, const DocumentTilePane* second)
{
    return qAbs(first->x() - second->x()) <= 1;
}

} // namespace

class DocumentArrangeLayoutsTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void cleanupTestCase();

    void arrangeLayoutsColumns();
    void arrangeLayoutsStacked();
    void arrangeLayoutsGrid();
    void arrangeLayoutsExtra();
    void arrangeLayoutsSwitch();
    void layoutCommandsDisabled();
    void matchRotation();
    void arrangeMenuSections();

private:
    bool newDoc(const QString& name);
    bool trigger(const QString& id);
    bool enabled(const QString& id);
    DocumentTileHost* host() const;
    void closeAll();

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<PicturaMainWindow> window_;
    int counter_ = 0;
};

void DocumentArrangeLayoutsTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    setUnsavedPromptInteractive(false);
    PanelFloat::setForceChildOverlayForTest(true);
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    window_->resize(1100, 700);
    window_->show();
}

void DocumentArrangeLayoutsTest::init()
{
    QVERIFY(window_ != nullptr);
    QCOMPARE(window_->documentCount(), 0);
    window_->resize(1100, 700);
    QTRY_COMPARE(window_->size(), QSize(1100, 700));
    window_->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(window_.get()));
}

void DocumentArrangeLayoutsTest::cleanup()
{
    if (window_) {
        window_->setOpenDelayForTest(0);
        window_->cancelAllOpens();
        closeAll();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }
    PanelFloat::setForceChildOverlayForTest(false);
}

void DocumentArrangeLayoutsTest::cleanupTestCase()
{
    window_.reset();
}

bool DocumentArrangeLayoutsTest::newDoc(const QString& name)
{
    if (!window_->newDocument(name, 32, 32, QStringLiteral("rgb"), 8,
                              QStringLiteral("white"))) {
        return false;
    }
    window_->setDocumentNameForTest(window_->documentCount() - 1, name);
    return true;
}

bool DocumentArrangeLayoutsTest::enabled(const QString& id)
{
    window_->registry()->refresh();
    QAction* action = window_->registry()->action(id);
    return action && action->isEnabled();
}

bool DocumentArrangeLayoutsTest::trigger(const QString& id)
{
    if (!enabled(id)) {
        return false;
    }
    window_->registry()->action(id)->trigger();
    QCoreApplication::processEvents();
    return true;
}

DocumentTileHost* DocumentArrangeLayoutsTest::host() const
{
    return window_->tileHostForTest();
}

void DocumentArrangeLayoutsTest::closeAll()
{
    while (window_->documentCount() > 0) {
        window_->closeDocument(0, false);
    }
}

void DocumentArrangeLayoutsTest::arrangeLayoutsColumns()
{
    for (int i = 0; i < 3; ++i) {
        QVERIFY(newDoc(QStringLiteral("Doc%1").arg(++counter_)));
    }

    QVERIFY(trigger(kTileAllVertically));
    QCOMPARE(host()->layout(), DocumentTileHost::Layout::TileAllVertically);
    QCOMPARE(host()->columnCount(), 3);
    QCOMPARE(host()->rowCount(), 1);
    QList<DocumentTilePane*> panes = host()->panes();
    QCOMPARE(panes.size(), 3);
    QTRY_VERIFY(panes.at(1)->x() > panes.at(0)->x());
    QTRY_VERIFY(panes.at(2)->x() > panes.at(1)->x());
    QTRY_VERIFY(sameRow(panes.at(0), panes.at(1)));
    QTRY_VERIFY(sameRow(panes.at(1), panes.at(2)));

    QVERIFY(trigger(kTileAllHorizontally));
    QCOMPARE(host()->layout(), DocumentTileHost::Layout::TileAllHorizontally);
    QCOMPARE(host()->columnCount(), 1);
    QCOMPARE(host()->rowCount(), 3);
    panes = host()->panes();
    QTRY_VERIFY(panes.at(1)->y() > panes.at(0)->y());
    QTRY_VERIFY(panes.at(2)->y() > panes.at(1)->y());
    QTRY_VERIFY(sameColumn(panes.at(0), panes.at(1)));
    QTRY_VERIFY(sameColumn(panes.at(1), panes.at(2)));

    QVERIFY(trigger(kThreeUpHorizontal));
    QCOMPARE(host()->columnCount(), 1);
    QCOMPARE(host()->rowCount(), 3);

    QVERIFY(trigger(kThreeUpVertical));
    QCOMPARE(host()->columnCount(), 3);
    QCOMPARE(host()->rowCount(), 1);

    closeAll();
    QVERIFY(newDoc(QStringLiteral("Doc%1").arg(++counter_)));
    QVERIFY(newDoc(QStringLiteral("Doc%1").arg(++counter_)));

    QVERIFY(trigger(kTwoUpHorizontal));
    QCOMPARE(host()->layout(), DocumentTileHost::Layout::TwoUpHorizontal);
    QCOMPARE(host()->columnCount(), 1);
    QCOMPARE(host()->rowCount(), 2);
    panes = host()->panes();
    QTRY_VERIFY(panes.at(1)->y() > panes.at(0)->y());
    QTRY_VERIFY(sameColumn(panes.at(0), panes.at(1)));

    QVERIFY(trigger(kTwoUpVertical));
    QCOMPARE(host()->layout(), DocumentTileHost::Layout::TwoUpVertical);
    QCOMPARE(host()->columnCount(), 2);
    QCOMPARE(host()->rowCount(), 1);
    panes = host()->panes();
    QTRY_VERIFY(panes.at(1)->x() > panes.at(0)->x());
    QTRY_VERIFY(sameRow(panes.at(0), panes.at(1)));
}

void DocumentArrangeLayoutsTest::arrangeLayoutsStacked()
{
    for (int i = 0; i < 3; ++i) {
        QVERIFY(newDoc(QStringLiteral("Doc%1").arg(++counter_)));
    }
    window_->setActiveDocumentIndex(1);
    QCOMPARE(window_->activeDocumentIndex(), 1);

    QVERIFY(trigger(kThreeUpStacked));
    QCOMPARE(host()->layout(), DocumentTileHost::Layout::ThreeUpStacked);
    QCOMPARE(host()->columnCount(), 2);
    QCOMPARE(host()->rowCount(), 2);
    const QList<DocumentTilePane*> panes = host()->panes();
    QCOMPARE(panes.size(), 3);

    DocumentTilePane* large = window_->tilePaneForTest(1);
    QVERIFY(large != nullptr);
    DocumentTilePane* first = window_->tilePaneForTest(0);
    DocumentTilePane* second = window_->tilePaneForTest(2);
    QVERIFY(first != nullptr && second != nullptr);
    QTRY_VERIFY2(large->height() > first->height(), "the active pane spans both rows");
    QTRY_VERIFY2(large->x() < first->x(), "the active pane is in the left column");
    QTRY_VERIFY2(first->y() < second->y(), "the other panes stack down the right column");
    QTRY_VERIFY2(sameColumn(first, second), "the other panes share the right column");
    QCOMPARE(window_->activeDocumentIndex(), 1);
}

void DocumentArrangeLayoutsTest::arrangeLayoutsGrid()
{
    for (int i = 0; i < 4; ++i) {
        QVERIFY(newDoc(QStringLiteral("Doc%1").arg(++counter_)));
    }
    QVERIFY(trigger(kFourUp));
    QCOMPARE(host()->layout(), DocumentTileHost::Layout::FourUp);
    QCOMPARE(host()->columnCount(), 2);
    QCOMPARE(host()->rowCount(), 2);
    QList<DocumentTilePane*> panes = host()->panes();
    QTRY_VERIFY(panes.at(1)->x() > panes.at(0)->x());
    QTRY_VERIFY(sameRow(panes.at(0), panes.at(1)));
    QTRY_VERIFY(panes.at(2)->y() > panes.at(0)->y());
    QTRY_VERIFY(sameColumn(panes.at(0), panes.at(2)));
    QTRY_VERIFY(sameColumn(panes.at(1), panes.at(3)));
    QTRY_VERIFY(sameRow(panes.at(2), panes.at(3)));

    closeAll();
    for (int i = 0; i < 6; ++i) {
        QVERIFY(newDoc(QStringLiteral("Doc%1").arg(++counter_)));
    }
    QVERIFY(trigger(kSixUp));
    QCOMPARE(host()->layout(), DocumentTileHost::Layout::SixUp);
    QCOMPARE(host()->columnCount(), 3);
    QCOMPARE(host()->rowCount(), 2);
    panes = host()->panes();
    QTRY_VERIFY(panes.at(1)->x() > panes.at(0)->x());
    QTRY_VERIFY(panes.at(2)->x() > panes.at(1)->x());
    QTRY_VERIFY(sameRow(panes.at(0), panes.at(2)));
    QTRY_VERIFY(panes.at(3)->y() > panes.at(0)->y());
    QTRY_VERIFY(sameColumn(panes.at(0), panes.at(3)));
    QTRY_VERIFY(sameColumn(panes.at(2), panes.at(5)));
}

void DocumentArrangeLayoutsTest::arrangeLayoutsExtra()
{
    for (int i = 0; i < 3; ++i) {
        QVERIFY(newDoc(QStringLiteral("Doc%1").arg(++counter_)));
    }
    QVERIFY(trigger(kTwoUpVertical));
    QCOMPARE(host()->columnCount(), 2);
    QCOMPARE(host()->rowCount(), 2);
    const QList<DocumentTilePane*> panes = host()->panes();
    QCOMPARE(panes.size(), 3);
    QTRY_VERIFY(sameRow(panes.at(0), panes.at(1)));
    QTRY_VERIFY(sameColumn(panes.at(0), panes.at(2)));
    QTRY_VERIFY(panes.at(2)->y() > panes.at(0)->y());
}

void DocumentArrangeLayoutsTest::arrangeLayoutsSwitch()
{
    for (int i = 0; i < 4; ++i) {
        QVERIFY(newDoc(QStringLiteral("Doc%1").arg(++counter_)));
    }
    QVERIFY(trigger(kTile));
    QCOMPARE(host()->layout(), DocumentTileHost::Layout::Grid);
    QCOMPARE(host()->columnCount(), 2);
    QCOMPARE(host()->rowCount(), 2);

    QVERIFY(trigger(kTileAllHorizontally));
    QCOMPARE(host()->layout(), DocumentTileHost::Layout::TileAllHorizontally);
    QCOMPARE(host()->columnCount(), 1);
    QCOMPARE(host()->rowCount(), 4);
    QCOMPARE(host()->paneCount(), 4);

    QVERIFY(trigger(kTwoUpVertical));
    QCOMPARE(host()->columnCount(), 2);
    QCOMPARE(host()->rowCount(), 2);
}

void DocumentArrangeLayoutsTest::layoutCommandsDisabled()
{
    QVERIFY(newDoc(QStringLiteral("Doc%1").arg(++counter_)));
    for (const QString& id : kLayoutIds) {
        QVERIFY2(window_->registry()->action(id) != nullptr, qPrintable(id));
        QVERIFY2(!enabled(id), qPrintable(id + QStringLiteral(" enabled with one window")));
    }

    QVERIFY(newDoc(QStringLiteral("Doc%1").arg(++counter_)));
    for (const QString& id : kLayoutIds) {
        QVERIFY2(enabled(id), qPrintable(id + QStringLiteral(" disabled with two windows")));
    }
}

void DocumentArrangeLayoutsTest::matchRotation()
{
    QVERIFY(newDoc(QStringLiteral("Doc%1").arg(++counter_)));
    QVERIFY(newDoc(QStringLiteral("Doc%1").arg(++counter_)));
    window_->setActiveDocumentIndex(0);
    ImageView* active = window_->imageView();
    ImageView* other = window_->canvasAt(1);
    QVERIFY(active != nullptr && other != nullptr);
    active->setRotation(30.0);
    other->setRotation(0.0);

    QVERIFY(trigger(kMatchRotation));
    QCOMPARE(other->rotation(), 30.0);
    QCOMPARE(active->rotation(), 30.0);
}

void DocumentArrangeLayoutsTest::arrangeMenuSections()
{
    QVERIFY(newDoc(QStringLiteral("Doc%1").arg(++counter_)));
    window_->registry()->refresh();
    QMenu* arrange = window_->registry()->menu(
        {QStringLiteral("Window"), QStringLiteral("Arrange")});
    QVERIFY(arrange != nullptr);

    const QStringList expected = {
        QStringLiteral("Tile All Vertically"),
        QStringLiteral("Tile All Horizontally"),
        QStringLiteral("2-up Horizontal"),
        QStringLiteral("2-up Vertical"),
        QStringLiteral("3-up Horizontal"),
        QStringLiteral("3-up Vertical"),
        QStringLiteral("3-up Stacked"),
        QStringLiteral("4-up"),
        QStringLiteral("6-up"),
        QStringLiteral("Consolidate All to Tabs"),
        QStringLiteral("Cascade"),
        QStringLiteral("Tile"),
        QStringLiteral("Float in Window"),
        QStringLiteral("Float All in Windows"),
        QStringLiteral("Match Zoom"),
        QStringLiteral("Match Location"),
        QStringLiteral("Match Rotation"),
        QStringLiteral("Match All"),
    };
    QStringList texts;
    QList<int> separators;
    const QList<QAction*> actions = arrange->actions();
    for (int i = 0; i < actions.size(); ++i) {
        if (actions.at(i)->isSeparator()) {
            separators.append(i);
        } else {
            texts.append(actions.at(i)->text());
        }
    }
    QCOMPARE(texts.mid(0, expected.size()), expected);
    QVERIFY2(texts.size() == expected.size() + 1, "one trailing New Window entry");
    QVERIFY2(texts.last().startsWith(QStringLiteral("New Window For")),
             qPrintable(texts.last()));
    QCOMPARE(separators, (QList<int>{10, 15, 20}));
}

PICTURA_QT_TEST_MAIN(DocumentArrangeLayoutsTest)
#include "tst_document_arrange_layouts.moc"
