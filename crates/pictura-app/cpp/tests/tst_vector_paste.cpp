#include <QtTest/QtTest>

#include <QtCore/QMimeData>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtGui/QAction>
#include <QtGui/QClipboard>
#include <QtGui/QPainter>
#include <QtGui/QPdfWriter>
#include <QtWidgets/QApplication>
#include <QtWidgets/QDialog>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QRadioButton>

#include "api/engine_bridge.h"
#include "api/layers_api.h"
#include "api/layers_bridge.h"
#include "command_ids.h"
#include "commands.h"
#include "frame.h"
#include "tools.h"
#include "qt_test_support.h"
#include "vector_pdf_fixture.h"

using namespace pictura;

namespace {

void setPdfClipboard(const QByteArray& bytes)
{
    auto* data = new QMimeData;
    data->setData(QStringLiteral("application/pdf"), bytes);
    QGuiApplication::clipboard()->setMimeData(data);
}

QAction* action(PicturaMainWindow& window, const char* id)
{
    window.registry()->refresh();
    return window.registry()->action(QString::fromLatin1(id));
}

// A PDF that only draws an image: no painted path.
QByteArray imageOnlyPdf()
{
    QByteArray bytes;
    QBuffer buffer(&bytes);
    if (!buffer.open(QIODevice::WriteOnly)) {
        return {};
    }
    QPdfWriter writer(&buffer);
    writer.setResolution(72);
    writer.setPageSize(QPageSize(QSizeF(100, 50), QPageSize::Point, QStringLiteral("Image"),
                                 QPageSize::ExactMatch));
    writer.setPageMargins(QMarginsF());
    QPainter painter(&writer);
    QImage image(4, 4, QImage::Format_RGB32);
    image.fill(Qt::red);
    painter.drawImage(QRectF(5, 5, 25, 20), image);
    painter.end();
    return bytes;
}

// Each Work Path subpath's flattened bounds as (left, top, right, bottom).
QList<QRectF> workPathBounds(PictureView& view)
{
    const ::rust::Vec<double> outline = paths_outline(view, -1);
    QList<QRectF> bounds;
    for (std::size_t at = 0; at < outline.size();) {
        const auto count = std::size_t(outline[at++]);
        double left = 0, top = 0, right = 0, bottom = 0;
        for (std::size_t i = 0; i < count && at + 1 < outline.size(); ++i, at += 2) {
            const double x = outline[at];
            const double y = outline[at + 1];
            left = i == 0 ? x : qMin(left, x);
            right = i == 0 ? x : qMax(right, x);
            top = i == 0 ? y : qMin(top, y);
            bottom = i == 0 ? y : qMax(bottom, y);
        }
        bounds.append(QRectF(QPointF(left, top), QPointF(right, bottom)));
    }
    return bounds;
}

bool near(const QRectF& a, const QRectF& b)
{
    return qAbs(a.left() - b.left()) < 0.01 && qAbs(a.top() - b.top()) < 0.01
        && qAbs(a.right() - b.right()) < 0.01 && qAbs(a.bottom() - b.bottom()) < 0.01;
}

struct PasteDriver {
    bool shown = false;
    bool choicesCorrect = false;
    bool reportedError = false;

    // `pick` names the radio button to choose; `editable` is whether Paths and
    // Shape Layer should be enabled.
    void trigger(PicturaMainWindow& window, QAction& paste, const char* pick = nullptr,
                 bool cancel = false, bool editable = true)
    {
        QTimer timer;
        QObject::connect(&timer, &QTimer::timeout, &timer, [&]() {
            if (auto* error = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
                reportedError = true;
                error->accept();
                return;
            }
            auto* dialog = window.findChild<QDialog*>(QStringLiteral("vectorPasteAs"));
            if (!dialog || !dialog->isVisible()) {
                return;
            }
            shown = true;
            auto* smart = dialog->findChild<QRadioButton*>(QStringLiteral("vectorPasteSmart"));
            auto* pixel = dialog->findChild<QRadioButton*>(QStringLiteral("vectorPastePixels"));
            auto* paths = dialog->findChild<QRadioButton*>(QStringLiteral("vectorPastePaths"));
            auto* shape = dialog->findChild<QRadioButton*>(QStringLiteral("vectorPasteShape"));
            choicesCorrect = smart && smart->isEnabled() && pixel && pixel->isEnabled()
                && paths && paths->isEnabled() == editable && shape
                && shape->isEnabled() == editable;
            if (pick) {
                if (auto* chosen = dialog->findChild<QRadioButton*>(QLatin1String(pick))) {
                    chosen->setChecked(true);
                }
            }
            if (cancel) {
                dialog->reject();
            } else {
                dialog->accept();
            }
        });
        timer.start(10);
        paste.trigger();
    }
};

} // namespace

class VectorPasteTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void offersSupportedDestinations();
    void regularPasteIsUnchanged();
    void createsLayerDestinations();
    void cancelledOrInvalidPaste();
    void editableChoicesNeedPaintedPaths();
    void pastesWorkPath();
    void pastesShapeLayer();

private:
    test::ScopedStateHome stateHome_;
    std::unique_ptr<PicturaMainWindow> window_;
};

void VectorPasteTest::initTestCase()
{
    if (!test::haveVectorRasterizer()) {
        QSKIP("Ghostscript (gs) is not installed");
    }
}

void VectorPasteTest::init()
{
    window_ = test::makeMainWindow();
    QVERIFY(window_);
    QVERIFY(window_->newDocument(QStringLiteral("Paste target"), 100, 50,
                                 QStringLiteral("rgb"), 8, QStringLiteral("white")));
    window_->show();
    QGuiApplication::clipboard()->clear();
    clipboard_purge();
}

void VectorPasteTest::cleanup()
{
    QGuiApplication::clipboard()->clear();
    clipboard_purge();
    window_.reset();
}

void VectorPasteTest::offersSupportedDestinations()
{
    setPdfClipboard(test::vectorPdf());
    QVERIFY(QGuiApplication::clipboard()->image().isNull());
    QVERIFY(!clipboard_has_contents());
    QAction* paste = action(*window_, command_ids::EditPaste);
    QVERIFY(paste && paste->isEnabled());
    QVERIFY(!action(*window_, command_ids::EditPasteInPlace)->isEnabled());
    QVERIFY(!action(*window_, command_ids::EditPasteInto)->isEnabled());
    QVERIFY(!action(*window_, command_ids::EditPasteOutside)->isEnabled());
    PasteDriver driver;
    driver.trigger(*window_, *paste, nullptr, true);
    QVERIFY(driver.shown && driver.choicesCorrect && !driver.reportedError);
}

void VectorPasteTest::regularPasteIsUnchanged()
{
    auto& view = *window_->activeView();
    QImage source(3, 2, QImage::Format_RGBA8888);
    source.fill(Qt::green);
    QGuiApplication::clipboard()->setImage(source);
    const int start = view.history_count();
    PasteDriver raster;
    raster.trigger(*window_, *action(*window_, command_ids::EditPaste));
    QVERIFY(!raster.shown && !raster.reportedError);
    QCOMPARE(view.history_count(), start + 1);
    QCOMPARE(QColor::fromRgba(view.sample_argb(0, 0)), QColor(Qt::green));

    view.select_rect(1, 0, 1, 1, QStringLiteral("new"), 0.0);
    const int beforeNativePaste = view.history_count();
    action(*window_, command_ids::EditCopy)->trigger();
    QVERIFY(clipboard_has_contents());
    PasteDriver native;
    native.trigger(*window_, *action(*window_, command_ids::EditPaste));
    QCOMPARE(view.history_count(), beforeNativePaste + 1);
    QVERIFY(!native.shown && !native.reportedError);
}

void VectorPasteTest::createsLayerDestinations()
{
    auto& view = *window_->activeView();
    const int start = view.history_count();
    const QByteArray bytes = test::vectorPdf();
    QTemporaryDir dir;
    for (const bool pixels : {false, true}) {
        setPdfClipboard(bytes);
        PasteDriver driver;
        driver.trigger(*window_, *action(*window_, command_ids::EditPaste),
                       pixels ? "vectorPastePixels" : nullptr);
        QVERIFY(driver.shown && driver.choicesCorrect && !driver.reportedError);
        QCOMPARE(view.history_count(), start + (pixels ? 2 : 1));
        const auto row = layers_api::rowAt(view, 0);
        QCOMPARE(row.smartObject, !pixels);
        QCOMPARE(QColor::fromRgba(view.sample_argb(10, 10)), QColor(Qt::red));
        QCOMPARE(QColor::fromRgba(view.sample_argb(60, 10)), QColor(Qt::white));
        if (!pixels) {
            const QString exported = dir.filePath(QStringLiteral("exported.pdf"));
            QVERIFY(view.export_smart_object_contents(row.path, exported));
            QCOMPARE(test::fixtureBytes(exported), bytes);
        }
    }
}

void VectorPasteTest::cancelledOrInvalidPaste()
{
    auto& view = *window_->activeView();
    action(*window_, command_ids::EditCopy)->trigger();
    QVERIFY(clipboard_has_contents());
    const int start = view.history_count();
    const int layers = view.layer_count();
    setPdfClipboard(test::vectorPdf());
    PasteDriver cancelled;
    cancelled.trigger(*window_, *action(*window_, command_ids::EditPaste), nullptr, true);
    QVERIFY(cancelled.shown && !cancelled.reportedError);
    setPdfClipboard(QByteArray("%PDF-1.7\n"));
    PasteDriver invalid;
    invalid.trigger(*window_, *action(*window_, command_ids::EditPaste));
    QVERIFY(invalid.reportedError);
    QCOMPARE(view.history_count(), start);
    QCOMPARE(view.layer_count(), layers);
}

PICTURA_QT_TEST_MAIN(VectorPasteTest)
void VectorPasteTest::editableChoicesNeedPaintedPaths()
{
    const QByteArray bytes = imageOnlyPdf();
    QVERIFY(!bytes.isEmpty());
    setPdfClipboard(bytes);
    const int start = window_->activeView()->history_count();
    PasteDriver driver;
    driver.trigger(*window_, *action(*window_, command_ids::EditPaste), nullptr, true, false);
    QVERIFY(driver.shown && driver.choicesCorrect && !driver.reportedError);
    QCOMPARE(window_->activeView()->history_count(), start);
}

void VectorPasteTest::pastesWorkPath()
{
    auto& view = *window_->activeView();
    const int start = view.history_count();
    const int layers = view.layer_count();
    setPdfClipboard(test::vectorPdf());
    PasteDriver driver;
    driver.trigger(*window_, *action(*window_, command_ids::EditPaste), "vectorPastePaths");
    QVERIFY(driver.shown && driver.choicesCorrect && !driver.reportedError);
    QCOMPARE(view.history_count(), start + 1);
    QCOMPARE(view.layer_count(), layers);
    QVERIFY(paths_has_work_path(view));
    QCOMPARE(paths_active(view), -1);
    const QList<QRectF> bounds = workPathBounds(view);
    QCOMPARE(bounds.size(), 1);
    QVERIFY2(near(bounds[0], QRectF(QPointF(37.5, 15), QPointF(62.5, 35))),
             qPrintable(QStringLiteral("bounds %1,%2 %3x%4")
                            .arg(bounds[0].left())
                            .arg(bounds[0].top())
                            .arg(bounds[0].width())
                            .arg(bounds[0].height())));
    QVERIFY(view.undo());
    QVERIFY(!paths_has_work_path(view));
}

void VectorPasteTest::pastesShapeLayer()
{
    auto& view = *window_->activeView();
    setPdfClipboard(test::vectorPdf());
    PasteDriver paths;
    paths.trigger(*window_, *action(*window_, command_ids::EditPaste), "vectorPastePaths");
    const QList<QRectF> workBefore = workPathBounds(view);
    QCOMPARE(workBefore.size(), 1);

    auto* tools = window_->findChild<ToolController*>();
    QVERIFY(tools);
    const QColor blue(0x20, 0x40, 0xc0);
    tools->setForeground(blue);
    const int start = view.history_count();
    const int layers = view.layer_count();
    setPdfClipboard(test::vectorPdf());
    PasteDriver shape;
    shape.trigger(*window_, *action(*window_, command_ids::EditPaste), "vectorPasteShape");
    QVERIFY(shape.shown && shape.choicesCorrect && !shape.reportedError);
    QCOMPARE(view.history_count(), start + 1);
    QCOMPARE(view.layer_count(), layers + 1);
    QVERIFY(shape_is_shape(view, layers_api::rowAt(view, 0).path));
    QCOMPARE(QColor::fromRgba(view.sample_argb(50, 25)), blue);
    QCOMPARE(QColor::fromRgba(view.sample_argb(5, 5)), QColor(Qt::white));
    QCOMPARE(QColor::fromRgba(view.sample_argb(70, 25)), QColor(Qt::white));
    const QList<QRectF> workAfter = workPathBounds(view);
    QCOMPARE(workAfter.size(), 1);
    QVERIFY(near(workAfter[0], workBefore[0]));
}

#include "tst_vector_paste.moc"
