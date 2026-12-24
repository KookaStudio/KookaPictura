#include <QtTest/QtTest>

#include "pdf_presentation_run.h"
#include "commands.h"
#include "automate_generators_dialog.h"
#include "api/document_api.h"
#include "api/engine_bridge.h"
#include "frame.h"
#include "qt_test_support.h"

#include <QtCore/QFile>
#include <QtCore/QTemporaryDir>
#include <QtCore/QStandardPaths>
#include <QtGui/QImage>
#include <QtWidgets/QAbstractButton>
#include <QtWidgets/QProgressDialog>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QRadioButton>
#include <QtWidgets/QSpinBox>
#include <QtCore/QTimer>

class PdfPresentationTest : public QObject {
    Q_OBJECT
private slots:
    void opensWithoutDocument();
    void reorderAndDuplicate();
    void presentationControls();
    void presentationSavesSelectedFields();
    void invalidPresentationSettingsPreserveDestination();
    void suffixlessSaveConfirmsExistingPdf();
    void openDocument();
    void reopensPages();
    void resourceLimits();
    void sourceLimits();
    void cancelBeforePublication();
};

static QString imageFile(const QTemporaryDir& dir, const QString& name, const QSize& size, QColor color)
{
    const QString path = dir.filePath(name);
    QImage image(size, QImage::Format_RGBA8888);
    image.fill(color);
    if (!image.save(path)) return {};
    return path;
}

static QString openPdfPage(pictura::PictureView& view, const QString& path, int page, int width, int height)
{
    pictura::ImportTarget target;
    target.width = width;
    target.height = height;
    target.anti_alias = false;
    target.mode = QStringLiteral("rgb");
    target.depth = 8;
    target.ppi = 72;
    target.per_cm = false;
    target.name = QStringLiteral("PDF page");
    const QString area = QStringLiteral("0 0 %1 %2 %2").arg(width).arg(height);
    return pictura::pdf_import_open_page(view, path, {}, page, area, target);
}

void PdfPresentationTest::opensWithoutDocument()
{
    pictura::test::ScopedStateHome state;
    auto frame = pictura::test::makeMainWindow();
    bool opened = false;
    pictura::test::driveNextDialog(pictura::PdfPresentationDialog::staticMetaObject, [&](QDialog* dialog) {
        opened = true;
        dialog->reject();
    });
    QVERIFY(frame->registry()->dispatch(QStringLiteral("file.automate.pdf.presentation")));
    QVERIFY(opened);
    QCOMPARE(frame->documentCount(), 0);
}

void PdfPresentationTest::suffixlessSaveConfirmsExistingPdf()
{
    pictura::test::ScopedStateHome state;
    auto frame = pictura::test::makeMainWindow();
    QTemporaryDir dir;
    const auto source = imageFile(dir, QStringLiteral("slide.png"), QSize(2, 1), Qt::red);
    QVERIFY(!source.isEmpty());
    QFile destination(dir.filePath(QStringLiteral("slides.pdf")));
    QVERIFY(destination.open(QIODevice::WriteOnly));
    QCOMPARE(destination.write("existing"), qint64(8));
    destination.close();

    bool confirmed = false;
    pictura::test::driveNextDialog(pictura::PdfPresentationDialog::staticMetaObject, [&](QDialog* base) {
        auto* dialog = static_cast<pictura::PdfPresentationDialog*>(base);
        dialog->addFiles({source});
        pictura::test::driveNextDialog(QFileDialog::staticMetaObject, [&](QDialog* chooser) {
            auto* picker = static_cast<QFileDialog*>(chooser);
            picker->setDirectory(dir.path());
            picker->selectFile(QStringLiteral("slides"));
            QTimer::singleShot(0, chooser, [&, chooser] {
                auto* box = chooser->findChild<QMessageBox*>();
                if (!box) return;
                auto* decline = box->button(QMessageBox::No);
                confirmed = decline && box->text().contains(QStringLiteral("slides.pdf"));
                if (decline) {
                    decline->click();
                } else {
                    box->reject();
                }
            });
            chooser->accept();
            if (chooser->isVisible()) chooser->reject();
        });
        dialog->accept();
    });

    QVERIFY(frame->registry()->dispatch(QStringLiteral("file.automate.pdf.presentation")));
    QVERIFY(confirmed);
    QVERIFY(destination.open(QIODevice::ReadOnly));
    QCOMPARE(destination.readAll(), QByteArray("existing"));
}

void PdfPresentationTest::reorderAndDuplicate()
{
    pictura::test::ScopedStateHome state;
    auto frame = pictura::test::makeMainWindow();
    pictura::PictureView context;
    QTemporaryDir dir;
    const auto a = imageFile(dir, QStringLiteral("a.png"), QSize(1, 1), Qt::red);
    const auto b = imageFile(dir, QStringLiteral("b.png"), QSize(2, 1), Qt::blue);
    QVERIFY(!a.isEmpty() && !b.isEmpty());
    QString error;
    const auto target = dir.filePath(QStringLiteral("result.pdf"));
    QVERIFY2(pictura::runPdfPresentation(*frame, context,
        {{QStringLiteral("b"), b, nullptr}, {QStringLiteral("a"), a, nullptr},
         {QStringLiteral("b"), b, nullptr}}, target, &error), qPrintable(error));
    QFile file(target); QVERIFY(file.open(QIODevice::ReadOnly));
    const auto pdf = file.readAll();
    QVERIFY(pdf.contains("/Count 3"));
    QVERIFY(!pdf.contains("/PageMode"));
    QVERIFY(!pdf.contains("/Dur "));
    QVERIFY(!pdf.contains("/Trans "));

    const auto bFirst = pdf.indexOf("/MediaBox [0 0 2 1]");
    const auto aMiddle = pdf.indexOf("/MediaBox [0 0 1 1]");
    const auto bLast = pdf.indexOf("/MediaBox [0 0 2 1]", bFirst + 1);
    QVERIFY(bFirst >= 0 && bFirst < aMiddle && aMiddle < bLast);
}

void PdfPresentationTest::presentationControls()
{
    pictura::PdfPresentationDialog dialog({}, {});
    auto* document = dialog.findChild<QRadioButton*>(QStringLiteral("presentationDocumentMode"));
    auto* slideshow = dialog.findChild<QRadioButton*>(QStringLiteral("presentationSlideshowMode"));
    auto* advance = dialog.findChild<QCheckBox*>(QStringLiteral("presentationTimedAdvance"));
    auto* seconds = dialog.findChild<QSpinBox*>(QStringLiteral("presentationAdvanceSeconds"));
    auto* transition = dialog.findChild<QComboBox*>(QStringLiteral("presentationTransition"));
    QVERIFY(document && slideshow && advance && seconds && transition);
    QVERIFY(document->isChecked());
    QVERIFY(!slideshow->isChecked());
    QVERIFY(!advance->isEnabled());
    QVERIFY(!seconds->isEnabled());
    QVERIFY(!transition->isEnabled());
    QVERIFY(!dialog.presentationOptions().slideshow);

    slideshow->click();
    QVERIFY(!document->isChecked());
    QVERIFY(dialog.presentationOptions().slideshow);
    QVERIFY(advance->isEnabled());
    QVERIFY(!advance->isChecked());
    QVERIFY(!seconds->isEnabled());
    QVERIFY(transition->isEnabled());
    QCOMPARE(seconds->value(), 5);
    QCOMPARE(seconds->minimum(), 1);
    QCOMPARE(seconds->maximum(), 300);
    QCOMPARE(transition->currentIndex(), 0);
    QCOMPARE(transition->count(), 5);

    advance->setChecked(true);
    QVERIFY(seconds->isEnabled());
    QCOMPARE(dialog.presentationOptions().advance_seconds, 5);
    document->click();
    QVERIFY(!slideshow->isChecked());
    QVERIFY(!advance->isEnabled());
    QVERIFY(!seconds->isEnabled());
    QVERIFY(!transition->isEnabled());
    QVERIFY(!dialog.presentationOptions().slideshow);
}

void PdfPresentationTest::presentationSavesSelectedFields()
{
    pictura::test::ScopedStateHome state;
    auto frame = pictura::test::makeMainWindow();
    pictura::PictureView context;
    QTemporaryDir dir;
    const auto source = imageFile(dir, QStringLiteral("slide.png"), QSize(2, 1), Qt::red);
    QVERIFY(!source.isEmpty());
    pictura::PdfPresentationDialog dialog({}, {});
    dialog.addFiles({source, source});
    auto* slideshow = dialog.findChild<QRadioButton*>(QStringLiteral("presentationSlideshowMode"));
    auto* advance = dialog.findChild<QCheckBox*>(QStringLiteral("presentationTimedAdvance"));
    auto* seconds = dialog.findChild<QSpinBox*>(QStringLiteral("presentationAdvanceSeconds"));
    auto* transition = dialog.findChild<QComboBox*>(QStringLiteral("presentationTransition"));
    QVERIFY(slideshow && advance && seconds && transition);
    slideshow->click();
    advance->setChecked(true);
    seconds->setValue(7);
    transition->setCurrentIndex(2);
    auto config = dialog.presentationOptions();

    QString error;
    QFile timed(dir.filePath(QStringLiteral("timed.pdf")));
    QVERIFY2(pictura::runPdfPresentation(*frame, context, dialog.sources(), timed.fileName(),
        &error, &config), qPrintable(error));
    QVERIFY(timed.open(QIODevice::ReadOnly));
    const auto timedPdf = timed.readAll();
    QVERIFY(timedPdf.contains("/PageMode /FullScreen"));
    QCOMPARE(timedPdf.count("/Dur 7/Trans <</Type /Trans/S /Wipe/D 1/Di 0>>"), qsizetype(2));

    advance->setChecked(false);
    transition->setCurrentIndex(0);
    config = dialog.presentationOptions();
    QFile manual(dir.filePath(QStringLiteral("manual.pdf")));
    QVERIFY2(pictura::runPdfPresentation(*frame, context, dialog.sources(), manual.fileName(),
        &error, &config), qPrintable(error));
    QVERIFY(manual.open(QIODevice::ReadOnly));
    const auto manualPdf = manual.readAll();
    QVERIFY(manualPdf.contains("/PageMode /FullScreen"));
    QVERIFY(!manualPdf.contains("/Dur "));
    QCOMPARE(manualPdf.count("/Trans <</Type /Trans/S /R>>"), qsizetype(2));
}

void PdfPresentationTest::invalidPresentationSettingsPreserveDestination()
{
    pictura::test::ScopedStateHome state;
    auto frame = pictura::test::makeMainWindow();
    pictura::PictureView context;
    QTemporaryDir dir;
    const auto source = imageFile(dir, QStringLiteral("slide.png"), QSize(2, 1), Qt::red);
    QVERIFY(!source.isEmpty());
    QFile destination(dir.filePath(QStringLiteral("existing.pdf")));
    QVERIFY(destination.open(QIODevice::WriteOnly));
    QCOMPARE(destination.write("existing"), qint64(8));
    destination.close();

    const pictura::PdfPresentationConfig invalidOptions[] = {
        {true, -1, 0}, {true, 301, 0}, {true, 0, 99},
    };
    for (const auto& config : invalidOptions) {
        QString error;
        QVERIFY(!pictura::runPdfPresentation(*frame, context,
            {{QStringLiteral("slide"), source, nullptr}}, destination.fileName(), &error, &config));
        QVERIFY(!error.isEmpty());
        QVERIFY(destination.open(QIODevice::ReadOnly));
        QCOMPARE(destination.readAll(), QByteArray("existing"));
        destination.close();
    }
}

void PdfPresentationTest::openDocument()
{
    pictura::test::ScopedStateHome state;
    auto frame = pictura::test::makeMainWindow();
    pictura::PictureView view;
    QVERIFY(pictura::document_api::newDocument(view, 16, 16, QStringLiteral("rgb"), 8, QStringLiteral("white")));
    view.set_active_layer(QStringLiteral("0"));
    QVERIFY(view.begin_paint(0xffff0000u, 0xffffffffu, 8, 100, 100, 0, 100, 100, 25,
                             QStringLiteral("normal"), false, false));
    QVERIFY(view.paint_dab(8.0, 8.0, 1.0));
    QVERIFY(view.end_paint());
    const QColor edited = QColor::fromRgba(view.composite_argb(8, 8));
    QVERIFY(edited.red() > 200 && edited.green() < 40);
    const bool dirty = pictura::document_api::isDirty(view);
    QTemporaryDir dir; QString error;
    const auto output = dir.filePath(QStringLiteral("open.pdf"));
    QVERIFY2(pictura::runPdfPresentation(*frame, view, {{QStringLiteral("untitled"), {}, &view}}, output, &error), qPrintable(error));
    QCOMPARE(view.document_width(), 16);
    QCOMPARE(view.document_height(), 16);
    QCOMPARE(QColor::fromRgba(view.composite_argb(8, 8)), edited);
    QCOMPARE(pictura::document_api::isDirty(view), dirty);
    if (QStandardPaths::findExecutable(QStringLiteral("gs")).isEmpty()) QSKIP("Ghostscript unavailable");
    pictura::PictureView reopened;
    const QString result = openPdfPage(reopened, output, 1, 16, 16);
    QVERIFY2(result.startsWith(QStringLiteral("ok")), qPrintable(result));
    const QColor exported = QColor::fromRgba(reopened.composite_argb(8, 8));
    QVERIFY(qAbs(exported.red() - edited.red()) <= 3);
    QVERIFY(qAbs(exported.green() - edited.green()) <= 3);
    QVERIFY(qAbs(exported.blue() - edited.blue()) <= 3);
}

void PdfPresentationTest::reopensPages()
{
    pictura::test::ScopedStateHome state;
    auto frame = pictura::test::makeMainWindow();
    pictura::PictureView context;
    QTemporaryDir dir;
    const auto red = imageFile(dir, QStringLiteral("red.png"), QSize(2, 1), Qt::red);
    const auto blue = imageFile(dir, QStringLiteral("blue.png"), QSize(2, 1), Qt::blue);
    const auto output = dir.filePath(QStringLiteral("open.pdf"));
    QString error;
    QVERIFY2(pictura::runPdfPresentation(*frame, context,
        {{QStringLiteral("red"), red, nullptr}, {QStringLiteral("blue"), blue, nullptr}}, output, &error), qPrintable(error));
    if (QStandardPaths::findExecutable(QStringLiteral("gs")).isEmpty()) QSKIP("Ghostscript unavailable");
    const QString result = pictura::pdf_import_probe(output, {});
    QCOMPARE(result.count(QStringLiteral("\npage ")), 2);
    pictura::PictureView first, second;
    const QString firstResult = openPdfPage(first, output, 1, 2, 1);
    const QString secondResult = openPdfPage(second, output, 2, 2, 1);
    QVERIFY2(firstResult.startsWith(QStringLiteral("ok")), qPrintable(firstResult));
    QVERIFY2(secondResult.startsWith(QStringLiteral("ok")), qPrintable(secondResult));
    const QColor firstPixel = QColor::fromRgba(first.composite_argb(0, 0));
    const QColor secondPixel = QColor::fromRgba(second.composite_argb(0, 0));
    QVERIFY(firstPixel.red() > 240 && firstPixel.blue() < 15);
    QVERIFY(secondPixel.blue() > 240 && secondPixel.red() < 15);
}

void PdfPresentationTest::resourceLimits()
{
    pictura::test::ScopedStateHome state;
    auto frame = pictura::test::makeMainWindow();
    pictura::PictureView context;
    QTemporaryDir dir; QString error;
    const auto output = dir.filePath(QStringLiteral("existing.pdf"));
    QFile file(output); QVERIFY(file.open(QIODevice::WriteOnly)); file.write("existing"); file.close();
    QVERIFY(!pictura::runPdfPresentation(*frame, context, {}, output, &error));
    QVERIFY(!error.isEmpty());
    const auto input = imageFile(dir, QStringLiteral("source.png"), QSize(1, 1), Qt::red);
    QList<pictura::PresentationSource> pages;
    for (int i = 0; i < 501; ++i) pages.append({QStringLiteral("source"), input, nullptr});
    QVERIFY(!pictura::runPdfPresentation(*frame, context, pages, output, &error));
    QVERIFY(file.open(QIODevice::ReadOnly)); QCOMPARE(file.readAll(), QByteArray("existing"));
}

void PdfPresentationTest::sourceLimits()
{
    pictura::test::ScopedStateHome state;
    auto frame = pictura::test::makeMainWindow();
    pictura::PictureView context;
    QTemporaryDir dir; QString error;
    const auto input = imageFile(dir, QStringLiteral("source.bmp"), QSize(1, 1), Qt::red);
    const auto output = dir.filePath(QStringLiteral("existing.pdf"));
    QFile file(output); QVERIFY(file.open(QIODevice::WriteOnly)); file.write("existing"); file.close();
    QVERIFY(!pictura::runPdfPresentation(*frame, context, {{QStringLiteral("source"), input, nullptr}}, output, &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(file.open(QIODevice::ReadOnly)); QCOMPARE(file.readAll(), QByteArray("existing")); file.close();
    const auto big = dir.filePath(QStringLiteral("oversized.png"));
    QFile oversized(big); QVERIFY(oversized.open(QIODevice::WriteOnly));
    QVERIFY(oversized.resize(32 * 1024 * 1024 + 1)); oversized.close();
    QVERIFY(!pictura::runPdfPresentation(*frame, context, {{QStringLiteral("oversized"), big, nullptr}}, output, &error));
    QVERIFY(error.contains(QStringLiteral("32")));
    QVERIFY(file.open(QIODevice::ReadOnly)); QCOMPARE(file.readAll(), QByteArray("existing"));
}

void PdfPresentationTest::cancelBeforePublication()
{
    pictura::test::ScopedStateHome state;
    auto frame = pictura::test::makeMainWindow();
    pictura::PictureView context;
    QTemporaryDir dir; QString error;
    const auto input = imageFile(dir, QStringLiteral("source.png"), QSize(2, 1), Qt::red);
    const auto output = dir.filePath(QStringLiteral("existing.pdf"));
    QFile file(output); QVERIFY(file.open(QIODevice::WriteOnly)); file.write("existing"); file.close();
    QList<pictura::PresentationSource> pages;
    for (int i = 0; i < 100; ++i) pages.append({QStringLiteral("source"), input, nullptr});
    QTimer::singleShot(0, frame.get(), [window = frame.get()] {
        if (auto* progress = window->findChild<QProgressDialog*>(QStringLiteral("pdfPresentationProgress"))) progress->cancel();
    });
    QVERIFY(!pictura::runPdfPresentation(*frame, context, pages, output, &error));
    QVERIFY(file.open(QIODevice::ReadOnly)); QCOMPARE(file.readAll(), QByteArray("existing"));
}

PICTURA_QT_TEST_MAIN(PdfPresentationTest)
#include "tst_pdf_presentation.moc"
