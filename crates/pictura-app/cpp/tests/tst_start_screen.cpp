// The start screen (#1804): the branded card over the empty document area with
// New, Open, and the ten most recent files.

#include <QtTest/QtTest>

#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtCore/QStandardPaths>
#include <QtGui/QFontDatabase>
#include <QtGui/QRawFont>
#include <QtWidgets/QApplication>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QMenu>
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

// A one-page vector PDF, so opening it runs the PDF probe and its dialog.
QByteArray onePagePdf()
{
    const QByteArray content("1 0 0 rg 20 20 60 30 re f");
    const QList<QByteArray> objects{
        "<< /Type /Catalog /Pages 2 0 R >>",
        "<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
        "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 144 72] /Contents 4 0 R >>",
        "<< /Length " + QByteArray::number(content.size()) + " >>\nstream\n" + content
            + "\nendstream",
    };
    QByteArray out("%PDF-1.7\n");
    QList<qsizetype> offsets;
    for (int i = 0; i < objects.size(); ++i) {
        offsets.append(out.size());
        out += QByteArray::number(i + 1) + " 0 obj\n" + objects[i] + "\nendobj\n";
    }
    const qsizetype xref = out.size();
    out += "xref\n0 " + QByteArray::number(objects.size() + 1) + "\n0000000000 65535 f \n";
    for (qsizetype offset : offsets) {
        out += QByteArray::number(offset).rightJustified(10, '0') + " 00000 n \n";
    }
    out += "trailer\n<< /Size " + QByteArray::number(objects.size() + 1)
           + " /Root 1 0 R >>\nstartxref\n" + QByteArray::number(xref) + "\n%%EOF\n";
    return out;
}

// The face's OS/2 usWeightClass; QRawFont::weight() does not read it for a
// font loaded from data.
int weightClass(const QRawFont& face)
{
    const QByteArray os2 = face.fontTable("OS/2");
    return os2.size() >= 6 ? (quint8(os2[4]) << 8) | quint8(os2[5]) : -1;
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
    void openRecentMenuShowsAmpersands();
    void brandFontsAreBundled();
    void brandFacesStayPrivate();
    void cardScalesWithArea();
    void wordmarkDrawsAtEveryCardSize();
    void tabCyclesInsideCard();
    void pendingOpenHidesCard();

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
    // The existence checks run off the GUI thread.
    QTRY_COMPARE(start->shownRecentFiles(), expected);
    QCOMPARE(start->recentTitle(), QStringLiteral("Recent Files"));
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
    QTRY_COMPARE(start->shownRecentFiles().size(), 2);
    auto* third = start->findChild<QPushButton*>(QStringLiteral("startRecent2"));
    QVERIFY(third && !third->isVisible());
}

// [mcl_user_named]
void StartScreenTest::openRecentMenuShowsAmpersands()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("R&D.psd"));
    QVERIFY(writePsd(path));
    window_->setRecentFiles({path});

    bool listed = false;
    for (QMenu* menu : window_->findChildren<QMenu*>()) {
        if (menu->title() != QStringLiteral("Open Recent")) {
            continue;
        }
        QVERIFY(QMetaObject::invokeMethod(menu, "aboutToShow"));
        for (const QAction* action : menu->actions()) {
            listed = listed || action->text() == QStringLiteral("R&&D.psd");
        }
    }
    QVERIFY(listed);
}

void StartScreenTest::recentEntryOpensFile()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString first = dir.filePath(QStringLiteral("first.psd"));
    const QString second = dir.filePath(QStringLiteral("second.psd"));
    QVERIFY(writePsd(first) && writePsd(second));
    window_->setRecentFiles({first, second});
    QTRY_COMPARE(screen()->shownRecentFiles(), (QStringList{first, second}));

    StartScreen* start = screen();
    QVERIFY(start);
    auto* entry = start->findChild<QPushButton*>(QStringLiteral("startRecent1"));
    QVERIFY(entry);
    QTRY_VERIFY(entry->isVisible());
    QTest::mouseClick(entry, Qt::LeftButton);
    QTRY_COMPARE(window_->documentCount(), 1);
    QTRY_VERIFY(!window_->isLoadingDocument(0));
    QVERIFY(window_->documentName(0).startsWith(QStringLiteral("second")));
    QVERIFY(!start->isVisible());

    // The opened file moves to the top of the list the card shows next.
    window_->closeDocument(0, false);
    QTRY_VERIFY(start->isVisible());
    QTRY_COMPARE(start->shownRecentFiles().value(0), second);
}

void StartScreenTest::brandFontsAreBundled()
{
    QVERIFY(QFile::exists(QStringLiteral(":/fonts/Cinzel-Black.ttf")));
    QVERIFY(QFile::exists(QStringLiteral(":/fonts/Cantarell-Light.otf")));
    const QRawFont title = StartScreen::titleFace(40.0);
    QVERIFY(title.isValid());
    QVERIFY2(title.familyName().startsWith(QStringLiteral("Cinzel")), qPrintable(title.familyName()));
    QCOMPARE(weightClass(title), 900);
    const QRawFont studio = StartScreen::studioFace(40.0);
    QVERIFY(studio.isValid());
    QVERIFY2(studio.familyName().startsWith(QStringLiteral("Cantarell")),
             qPrintable(studio.familyName()));
    QCOMPARE(weightClass(studio), 300);
    QVERIFY(!title.glyphIndexesForString(QStringLiteral("Pictura")).contains(0u));
    QVERIFY(!studio.glyphIndexesForString(QStringLiteral("Kooka Studio")).contains(0u));
}

void StartScreenTest::brandFacesStayPrivate()
{
    const QStringList before = QFontDatabase::families();
    QWidget host;
    host.resize(900, 600);
    StartScreen start(&host);
    host.show();
    QVERIFY(QTest::qWaitForWindowExposed(&host));
    const QImage image = start.grab().toImage();
    QVERIFY(!image.isNull());
    QCOMPARE(QFontDatabase::families(), before);
}

void StartScreenTest::tabCyclesInsideCard()
{
    StartScreen* start = screen();
    QVERIFY(start && start->isVisible());
    auto* newButton = start->findChild<QPushButton*>(QStringLiteral("startNew"));
    auto* openButton = start->findChild<QPushButton*>(QStringLiteral("startOpen"));
    QVERIFY(newButton && openButton);
    QTRY_VERIFY(start->shownRecentFiles().isEmpty());
    window_->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(window_.get()));
    const bool panelsHidden = window_->panelsHidden();

    QCOMPARE(newButton->focusPolicy(), Qt::StrongFocus);
    newButton->setFocus(Qt::MouseFocusReason);
    QTRY_COMPARE(QApplication::focusWidget(), static_cast<QWidget*>(newButton));

    // The panel Tab shortcut yields: Tab moves focus and the panels stay.
    QTest::keyClick(QApplication::focusWidget(), Qt::Key_Tab);
    QTRY_COMPARE(QApplication::focusWidget(), static_cast<QWidget*>(openButton));
    QCOMPARE(window_->panelsHidden(), panelsHidden);
    // With no recent files Open is the last control, so Tab wraps to New.
    QTest::keyClick(QApplication::focusWidget(), Qt::Key_Tab);
    QTRY_COMPARE(QApplication::focusWidget(), static_cast<QWidget*>(newButton));
    QTest::keyClick(QApplication::focusWidget(), Qt::Key_Tab, Qt::ShiftModifier);
    QTRY_COMPARE(QApplication::focusWidget(), static_cast<QWidget*>(openButton));
    QCOMPARE(window_->panelsHidden(), panelsHidden);

    // Space activates the focused control.
    QVERIFY(rejectDialogDuring(isFileDialog, [&]() { QTest::keyClick(openButton, Qt::Key_Space); }));
    newButton->clearFocus();
    openButton->clearFocus();
}

void StartScreenTest::pendingOpenHidesCard()
{
    if (QStandardPaths::findExecutable(QStringLiteral("gs")).isEmpty()) {
        QSKIP("Ghostscript (gs) is not installed");
    }
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("probe.pdf"));
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QVERIFY(file.write(onePagePdf()) > 0);
    }
    window_->setRecentFiles({path});
    StartScreen* start = screen();
    QVERIFY(start);
    QTRY_COMPARE(start->shownRecentFiles(), QStringList{path});
    auto* entry = start->findChild<QPushButton*>(QStringLiteral("startRecent0"));
    QVERIFY(entry);
    QTRY_VERIFY(entry->isVisible());

    // The PDF probe has no tab, yet the card hides until the import dialog is
    // answered, so a second click cannot start a second open.
    int dialogs = 0;
    bool hiddenDuringProbe = false;
    window_->setImportDialogDriverForTest([&](QDialog&) {
        ++dialogs;
        hiddenDuringProbe = window_->documentCount() == 0 && !start->isVisible();
        return false;
    });
    QTest::mouseClick(entry, Qt::LeftButton);
    QVERIFY(!start->isVisible());
    QTRY_VERIFY(dialogs > 0);
    QVERIFY(hiddenDuringProbe);
    // Cancelled: nothing opened and the card returns.
    QTRY_VERIFY(start->isVisible());
    QCOMPARE(window_->documentCount(), 0);
    window_->setImportDialogDriverForTest({});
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

void StartScreenTest::wordmarkDrawsAtEveryCardSize()
{
    // A large card runs the title face above Qt's glyph-cache size, where
    // drawGlyphRun drew nothing (#1816).
    QWidget host;
    StartScreen start(&host);
    host.show();
    QVERIFY(QTest::qWaitForWindowExposed(&host));
    for (const QSize size : {QSize(800, 500), QSize(2400, 1600)}) {
        host.resize(size);
        QCOMPARE(start.geometry(), host.rect());
        const QImage image = start.grab().toImage().convertToFormat(QImage::Format_RGB32);
        const QRectF card = start.cardRect();
        const qreal s = card.width() / 1112.0;
        // The title band under "Kooka Studio": mockup x 654..1020, y 540..615.
        const QRect band = QRectF(card.left() + 654.0 * s, card.top() + 540.0 * s,
                                  366.0 * s, 75.0 * s)
                               .toAlignedRect()
                               .intersected(image.rect());
        int titleInk = 0;
        for (int y = band.top(); y <= band.bottom(); ++y) {
            for (int x = band.left(); x <= band.right(); ++x) {
                const QColor c = QColor::fromRgb(image.pixel(x, y));
                if (qAbs(c.red() - 0x1e) < 24 && qAbs(c.green() - 0x24) < 24
                    && qAbs(c.blue() - 0x33) < 24) {
                    ++titleInk;
                }
            }
        }
        QVERIFY2(titleInk > band.width() * band.height() / 20,
                 qPrintable(QStringLiteral("%1x%2: %3 title pixels in %4x%5")
                                .arg(size.width())
                                .arg(size.height())
                                .arg(titleInk)
                                .arg(band.width())
                                .arg(band.height())));
    }
}

namespace picturaQtTest_StartScreenTest {
int main(int argc, char* argv[])
{
    return pictura::test::shardedMain<StartScreenTest>(argc, argv);
}
PICTURA_QT_TEST_REGISTER(StartScreenTest)
}
#include "tst_start_screen.moc"
