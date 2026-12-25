// SVG import through the document open routes (#1511).

#include <QtTest/QtTest>

#include <QtCore/QFile>
#include <QtCore/QTemporaryDir>
#include <QtGui/QImage>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QStatusBar>

#include "dialogs.h"
#include "frame.h"

#include "api/document_api.h"
#include "api/document_bridge.h"

#include "qt_test_support.h"

using namespace pictura;

namespace {

const QByteArray kShapes = QByteArrayLiteral(
    "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"40\" height=\"30\">"
    "<rect id=\"back\" width=\"40\" height=\"30\" fill=\"#2060a0\"/>"
    "<circle id=\"dot\" cx=\"20\" cy=\"15\" r=\"8\" fill=\"#f0c020\"/>"
    "%1</svg>");

} // namespace

class SvgImportTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void opensAsUntitledLayers();
    void warnsAboutSkippedContent();
    void refusesMalformedFiles();
    void openAsForcesTheImporter();
    void longHeadersAreRecognized();

private:
    QString write(const QString& name, const QByteArray& bytes);
    QString shapes(const QString& name, const QByteArray& extra = {})
    {
        return write(name, QByteArray(kShapes).replace("%1", extra));
    }
    QList<QMessageBox*> alerts() const
    {
        return window_->findChildren<QMessageBox*>(QStringLiteral("svgImportWarnings"));
    }

    test::ScopedStateHome stateHome_;
    std::unique_ptr<PicturaMainWindow> window_;
    QTemporaryDir dir_;
};

void SvgImportTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    QVERIFY(dir_.isValid());
    window_ = test::makeMainWindow();
    QVERIFY(window_);
}

void SvgImportTest::cleanup()
{
    qDeleteAll(alerts());
    while (window_->documentCount() > 0) {
        QVERIFY(window_->closeDocument(0, false));
    }
}

QString SvgImportTest::write(const QString& name, const QByteArray& bytes)
{
    const QString path = dir_.filePath(name);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size()) {
        return {};
    }
    return path;
}

void SvgImportTest::opensAsUntitledLayers()
{
    const QString path = shapes(QStringLiteral("shapes.svg"));
    QVERIFY(!path.isEmpty());
    QVERIFY(window_->openDocumentAtPath(path, true));
    PictureView* view = window_->activeView();
    QVERIFY(view);
    QCOMPARE(view->document_width(), 40);
    QCOMPARE(view->document_height(), 30);
    QCOMPARE(view->layer_count(), 2);
    QCOMPARE(view->layer_name(0), QStringLiteral("back"));
    QCOMPARE(view->layer_name(1), QStringLiteral("dot"));
    QCOMPARE(view->sample_argb(2, 2) & 0xFFFFFFu, 0x2060A0u);
    QCOMPARE(view->sample_argb(20, 15) & 0xFFFFFFu, 0xF0C020u);
    QVERIFY(document_api::filePath(*view).isEmpty());
    QVERIFY(window_->recentFiles().contains(path));
    QVERIFY(alerts().isEmpty());
}

void SvgImportTest::warnsAboutSkippedContent()
{
    QImage red(40, 30, QImage::Format_RGB32);
    red.fill(Qt::red);
    QVERIFY(red.save(dir_.filePath(QStringLiteral("linked.png")), "PNG"));
    const QString path = shapes(QStringLiteral("skipped.svg"),
                                "<script>1</script><script>2</script>"
                                "<image href=\"linked.png\" width=\"40\" height=\"30\"/>");
    QVERIFY(window_->openDocumentAtPath(path, true));
    QCOMPARE(window_->activeView()->layer_count(), 2);
    QCOMPARE(window_->activeView()->sample_argb(2, 2) & 0xFFFFFFu, 0x2060A0u);
    QCOMPARE(alerts().size(), 1);
    const QString text = alerts().constFirst()->text();
    QCOMPARE(text.count(QStringLiteral("Scripts")), 1);
    QVERIFY(text.contains(QStringLiteral("Linked images")));
}

void SvgImportTest::refusesMalformedFiles()
{
    const QByteArray open = "<svg xmlns=\"http://www.w3.org/2000/svg\" ";
    for (const QByteArray& bytes : {open + "><rect", open + "width=\"1000000\" height=\"9\"/>"}) {
        const QString path = write(QStringLiteral("bad.svg"), bytes);
        QVERIFY(!window_->openDocumentAtPath(path, true));
        QCOMPARE(window_->documentCount(), 0);
        QVERIFY2(window_->statusBar()->currentMessage().contains(QStringLiteral("bad.svg")),
                 qPrintable(window_->statusBar()->currentMessage()));
    }
}

void SvgImportTest::openAsForcesTheImporter()
{
    const QString filter = QStringLiteral("SVG (*.SVG)");
    const int format = int(openAsFileFilters().indexOf(filter));
    QVERIFY(format >= 0);
    QVERIFY(openFileFilters().contains(filter));
    QVERIFY(openFileFilters().first().contains(QStringLiteral("*.SVG")));

    QVERIFY(window_->openAsPath(shapes(QStringLiteral("drawing.dat")), format));
    QCOMPARE(window_->activeView()->layer_count(), 2);

    QImage image(4, 4, QImage::Format_RGB32);
    image.fill(Qt::green);
    const QString png = dir_.filePath(QStringLiteral("photo.png"));
    QVERIFY(image.save(png, "PNG"));
    QVERIFY(!window_->openAsPath(png, format));
    QCOMPARE(window_->statusBar()->currentMessage(),
             QStringLiteral("Could not open photo.png: format mismatch or damaged file."));
    QCOMPARE(window_->documentCount(), 1);
}

void SvgImportTest::longHeadersAreRecognized()
{
    const QByteArray licence = "<!-- " + QByteArray(5000, 'x') + " -->";
    const QString path = write(QStringLiteral("licensed"), licence + QByteArray(kShapes).replace("%1", ""));
    const int format = int(openAsFileFilters().indexOf(QStringLiteral("SVG (*.SVG)")));
    QVERIFY(window_->openAsPath(path, format));
    QCOMPARE(window_->activeView()->layer_count(), 2);
    QVERIFY(window_->openDocumentAtPath(path, true));
    QCOMPARE(window_->activeView()->layer_count(), 2);
    QCOMPARE(window_->documentCount(), 2);
}

PICTURA_QT_TEST_MAIN(SvgImportTest)
#include "tst_svg_import.moc"
