// The start screen (#1804): the branded card over the empty document area with
// New, Open, and the ten most recent files.

#include <QtTest/QtTest>

#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtGui/QFontInfo>
#include <QtWidgets/QApplication>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QStackedWidget>

#include "api/document_api.h"
#include "api/view_bridge.h"
#include "frame.h"
#include "new_document_dialog.h"
#include "start_screen.h"

#include "qt_test_support.h"

#include <functional>

using namespace pictura;

namespace {

bool writePsd(const QString& path)
{
    PictureView view;
    return document_api::newDocument(view, 4, 4, QStringLiteral("rgb"), 8,
                                     QStringLiteral("white"))
        && document_api::save(view, path);
}

// Rejects the first visible top-level dialog `match` accepts while `trigger`
// runs (the dialogs run their own event loop), and reports whether one came.
bool rejectDialogDuring(const std::function<bool(QWidget*)>& match,
                        const std::function<void()>& trigger)
{
    bool seen = false;
    int ticks = 0;
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, [&]() {
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            auto* dialog = qobject_cast<QDialog*>(widget);
            if (dialog && dialog->isVisible() && match(dialog)) {
                seen = true;
                timer.stop();
                dialog->reject();
                return;
            }
        }
        // A different modal would otherwise hold the test forever.
        if (++ticks > 300) {
            timer.stop();
            if (auto* modal = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
                modal->reject();
            }
        }
    });
    timer.start(10);
    trigger();
    timer.stop();
    return seen;
}

bool isNewDialog(QWidget* widget)
{
    return qobject_cast<NewDocumentDialog*>(widget) != nullptr;
}

bool isFileDialog(QWidget* widget)
{
    return qobject_cast<QFileDialog*>(widget) != nullptr;
}

} // namespace

class StartScreenTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void cleanupTestCase();

    void shownOnEmptyWorkspace();
    void hiddenWhileDocumentOpen();
    void buttonsRunNewAndOpen();
    void doubleClickOpens();
    void recentListShowsTenExisting();
    void recentEntryOpensFile();
    void brandFontsAreBundled();
    void cardScalesWithArea();

private:
    StartScreen* screen() const;
    QStackedWidget* area() const;

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<PicturaMainWindow> window_;
};

StartScreen* StartScreenTest::screen() const
{
    return window_->findChild<StartScreen*>(QStringLiteral("startScreen"));
}

QStackedWidget* StartScreenTest::area() const
{
    return window_->findChild<QStackedWidget*>(QStringLiteral("documentArea"));
}

void StartScreenTest::initTestCase()
{
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    window_->resize(1400, 900);
    window_->show();
    QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
}

void StartScreenTest::cleanup()
{
    window_->cancelAllOpens();
    while (window_->documentCount() > 0) {
        window_->closeDocument(0, false);
    }
    window_->setRecentFiles({});
}

void StartScreenTest::cleanupTestCase()
{
    window_.reset();
}

void StartScreenTest::shownOnEmptyWorkspace()
{
    QCOMPARE(window_->documentCount(), 0);
    StartScreen* start = screen();
    QVERIFY(start);
    QVERIFY(area());
    QCOMPARE(start->parentWidget(), static_cast<QWidget*>(area()));
    QVERIFY(start->isVisible());
    QTRY_COMPARE(start->geometry(), area()->rect());
    const QRectF card = start->cardRect();
    QVERIFY(!card.isEmpty());
    QVERIFY(QRectF(start->rect()).contains(card));
    // Nothing in the document area sits above the card.
    QWidget* top = area()->childAt(card.center().toPoint());
    QVERIFY(top == start || start->isAncestorOf(top));
}

void StartScreenTest::hiddenWhileDocumentOpen()
{
    StartScreen* start = screen();
    QVERIFY(start);
    QVERIFY(window_->newDocument(QStringLiteral("Doc"), 32, 32, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    QVERIFY(!start->isVisible());
    window_->closeDocument(0, false);
    QTRY_VERIFY(start->isVisible());
    QWidget* top = area()->childAt(start->cardRect().center().toPoint());
    QVERIFY(top == start || start->isAncestorOf(top));
}

void StartScreenTest::buttonsRunNewAndOpen()
{
    StartScreen* start = screen();
    QVERIFY(start);
    auto* newButton = start->findChild<QPushButton*>(QStringLiteral("startNew"));
    auto* openButton = start->findChild<QPushButton*>(QStringLiteral("startOpen"));
    QVERIFY(newButton && openButton);
    QCOMPARE(newButton->text(), QStringLiteral("New..."));
    QCOMPARE(openButton->text(), QStringLiteral("Open..."));
    QVERIFY(newButton->isVisible() && openButton->isVisible());
    QVERIFY(start->cardRect().contains(QRectF(newButton->geometry())));
    QVERIFY(start->cardRect().contains(QRectF(openButton->geometry())));

    QVERIFY(rejectDialogDuring(isNewDialog, [&]() { QTest::mouseClick(newButton, Qt::LeftButton); }));
    QCOMPARE(window_->documentCount(), 0);
    QVERIFY(rejectDialogDuring(isFileDialog, [&]() { QTest::mouseClick(openButton, Qt::LeftButton); }));
    QCOMPARE(window_->documentCount(), 0);
    QVERIFY(start->isVisible());
}

void StartScreenTest::doubleClickOpens()
{
    StartScreen* start = screen();
    QVERIFY(start);
    // The dark margin outside the card keeps the empty-workspace gesture.
    const QPoint margin(2, 2);
    QVERIFY(!start->cardRect().contains(margin));
    QVERIFY(rejectDialogDuring(isFileDialog, [&]() {
        QTest::mouseDClick(start, Qt::LeftButton, Qt::NoModifier, margin);
    }));
}

void StartScreenTest::recentListShowsTenExisting()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QStringList recent{dir.filePath(QStringLiteral("gone.psd"))};
    for (int i = 0; i < 12; ++i) {
        const QString path = dir.filePath(QStringLiteral("recent-%1.psd").arg(i));
        QVERIFY(writePsd(path));
        recent.append(path);
    }
    window_->setRecentFiles(recent);

    StartScreen* start = screen();
    QVERIFY(start);
    const QStringList expected = recent.mid(1, StartScreen::kRecentShown);
    QCOMPARE(start->shownRecentFiles(), expected);
    auto* title = start->findChild<QLabel*>(QStringLiteral("startRecentTitle"));
    QVERIFY(title && title->isVisible());
    QCOMPARE(title->text(), QStringLiteral("Recent Files"));
    for (int row = 0; row < StartScreen::kRecentShown; ++row) {
        auto* entry = start->findChild<QPushButton*>(QStringLiteral("startRecent%1").arg(row));
        QVERIFY(entry);
        QVERIFY(entry->isVisible());
        QCOMPARE(entry->text(), QFileInfo(expected.at(row)).fileName());
        QCOMPARE(entry->toolTip(), expected.at(row));
        QVERIFY(start->cardRect().contains(QRectF(entry->geometry())));
    }

    // A shorter list hides the unused rows.
    window_->setRecentFiles(recent.mid(1, 2));
    QCOMPARE(start->shownRecentFiles().size(), 2);
    auto* third = start->findChild<QPushButton*>(QStringLiteral("startRecent2"));
    QVERIFY(third && !third->isVisible());
}

void StartScreenTest::recentEntryOpensFile()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString first = dir.filePath(QStringLiteral("first.psd"));
    const QString second = dir.filePath(QStringLiteral("second.psd"));
    QVERIFY(writePsd(first) && writePsd(second));
    window_->setRecentFiles({first, second});

    StartScreen* start = screen();
    QVERIFY(start);
    auto* entry = start->findChild<QPushButton*>(QStringLiteral("startRecent1"));
    QVERIFY(entry && entry->isVisible());
    QTest::mouseClick(entry, Qt::LeftButton);
    QTRY_COMPARE(window_->documentCount(), 1);
    QTRY_VERIFY(!window_->isLoadingDocument(0));
    QVERIFY(window_->documentName(0).startsWith(QStringLiteral("second")));
    QVERIFY(!start->isVisible());

    // The opened file moves to the top of the list the card shows next.
    window_->closeDocument(0, false);
    QTRY_VERIFY(start->isVisible());
    QCOMPARE(start->shownRecentFiles().value(0), second);
}

void StartScreenTest::brandFontsAreBundled()
{
    QVERIFY(QFile::exists(QStringLiteral(":/fonts/Cinzel-Black.ttf")));
    QVERIFY(QFile::exists(QStringLiteral(":/fonts/Cantarell-Light.otf")));
    const QFontInfo title(StartScreen::titleFont());
    QVERIFY2(title.family().startsWith(QStringLiteral("Cinzel")), qPrintable(title.family()));
    QCOMPARE(title.weight(), int(QFont::Black));
    const QFontInfo studio(StartScreen::studioFont());
    QVERIFY2(studio.family().startsWith(QStringLiteral("Cantarell")), qPrintable(studio.family()));
    QCOMPARE(studio.weight(), int(QFont::Light));
}

void StartScreenTest::cardScalesWithArea()
{
    QWidget host;
    host.resize(800, 500);
    StartScreen start(&host);
    // A hidden widget defers its resize events, so the host is shown.
    host.show();
    QVERIFY(QTest::qWaitForWindowExposed(&host));
    QCOMPARE(start.geometry(), host.rect());
    const auto checkCard = [&start](qreal maxWidth) {
        const QRectF card = start.cardRect();
        QVERIFY(QRectF(start.rect()).contains(card));
        QVERIFY(card.width() <= maxWidth + 0.5);
        QVERIFY(qAbs(card.width() / card.height() - 1112.0 / 665.0) < 0.01);
        QVERIFY(qAbs(card.center().x() - start.width() / 2.0) < 1.0);
        QVERIFY(qAbs(card.center().y() - start.height() / 2.0) < 1.0);
    };
    checkCard(800.0);

    host.resize(2400, 1600);
    QCOMPARE(start.geometry(), host.rect());
    checkCard(1280.0);
    QCOMPARE(qRound(start.cardRect().width()), 1280);

    host.resize(1200, 400);
    QCOMPARE(start.geometry(), host.rect());
    checkCard(1200.0);
    // The height binds: the card keeps its aspect and its margin.
    QVERIFY(start.cardRect().height() <= 400.0 * 0.9 + 0.5);
}

namespace picturaQtTest_StartScreenTest {
int main(int argc, char* argv[])
{
    return pictura::test::shardedMain<StartScreenTest>(argc, argv);
}
PICTURA_QT_TEST_REGISTER(StartScreenTest)
}
#include "tst_start_screen.moc"
