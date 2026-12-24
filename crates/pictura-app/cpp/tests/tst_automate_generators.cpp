#include <QtTest/QtTest>

#include "automate_generators_dialog.h"
#include "contact_sheet_run.h"
#include "frame.h"
#include "dialogs.h"
#include "commands.h"
#include "image_view.h"
#include "api/document_bridge.h"
#include "api/type_api.h"
#include "qt_test_support.h"

#include <QtCore/QBuffer>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QItemSelectionModel>
#include <QtCore/QScopeGuard>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtGui/QImage>
#include <QtGui/QFontDatabase>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QProgressDialog>
#include <limits>

class AutomateGeneratorsTest : public QObject {
    Q_OBJECT
private slots:
    void dialogModality();
    void contactSheetMenuWithoutDocument();
    void presentationLayoutAndSaveState();
    void presentationOrderAndDuplicates();
    void presentationIncludesLiveDocuments();
    void presentationBrowseUsesSupportedFormats();
    void folderOrderAndEmpty();
    void oversizedFolderRefused();
    void contactSheetDefaults();
    void invalidGeometry();
    void contactSheetPublishesOnlyAfterSuccess();
    void sheetsRespectModeResolutionAndPageContent();
    void cancelContactSheetBetweenPages();
    void contactSheetHonorsExifOrientation();
    void captionUsesSelectedFontAndIsVisible();
};

void AutomateGeneratorsTest::dialogModality()
{
    pictura::PdfPresentationDialog presentation({}, {});
    pictura::ContactSheetDialog sheet({});
    QCOMPARE(presentation.windowModality(), Qt::WindowModal);
    QCOMPARE(sheet.windowModality(), Qt::WindowModal);
}

void AutomateGeneratorsTest::contactSheetMenuWithoutDocument()
{
    pictura::test::ScopedStateHome state;
    auto frame = pictura::test::makeMainWindow();
    QTemporaryDir dir;
    QImage input(2, 2, QImage::Format_RGBA8888);
    input.fill(Qt::red);
    const QString png = dir.filePath(QStringLiteral("first.png"));
    QVERIFY(input.save(png));
    QFile unsupported(dir.filePath(QStringLiteral("ignored.PSD")));
    QVERIFY(unsupported.open(QIODevice::WriteOnly));
    unsupported.close();
    QString error;
    QCOMPARE(pictura::contactSheetFiles(dir.path(), &error), QStringList{png});
    QVERIFY(error.isEmpty());

    bool opened = false;
    pictura::test::driveNextDialog(pictura::ContactSheetDialog::staticMetaObject, [&](QDialog* dialog) {
        opened = true;
        auto* folder = dialog->findChild<QLineEdit*>(QStringLiteral("contactSheetFolder"));
        auto* width = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("sheetWidth"));
        auto* height = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("sheetHeight"));
        auto* resolution = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("sheetResolution"));
        auto* columns = dialog->findChild<QSpinBox*>(QStringLiteral("sheetColumns"));
        auto* rows = dialog->findChild<QSpinBox*>(QStringLiteral("sheetRows"));
        if (!folder || !width || !height || !resolution || !columns || !rows) { dialog->reject(); return; }
        folder->setText(dir.path()); width->setValue(1); height->setValue(1);
        resolution->setValue(8); columns->setValue(1); rows->setValue(1);
        auto* buttons = dialog->findChild<QDialogButtonBox*>();
        if (buttons) buttons->button(QDialogButtonBox::Ok)->click();
        else dialog->reject();
    });
    QVERIFY(frame->registry()->dispatch(QStringLiteral("file.automate.contact.sheet.ii")));
    QVERIFY(opened);
    QCOMPARE(frame->documentCount(), 1);
    QVERIFY(frame->isDocumentDirty(0));
    QVERIFY(frame->closeDocument(0, false));
}

void AutomateGeneratorsTest::presentationLayoutAndSaveState()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("source.png"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.close();

    pictura::PdfPresentationDialog dialog({}, dir.path());
    dialog.show();
    auto* sources = dialog.findChild<QGroupBox*>(QStringLiteral("presentationSourceGroup"));
    auto* output = dialog.findChild<QGroupBox*>(QStringLiteral("presentationOutputGroup"));
    auto* playback = dialog.findChild<QGroupBox*>(QStringLiteral("presentationPlaybackGroup"));
    auto* list = dialog.findChild<QListWidget*>(QStringLiteral("presentationSources"));
    auto* open = dialog.findChild<QCheckBox*>(QStringLiteral("presentationAddOpen"));
    auto* duplicate = dialog.findChild<QPushButton*>(QStringLiteral("presentationDuplicate"));
    auto* remove = dialog.findChild<QPushButton*>(QStringLiteral("presentationRemove"));
    auto* actions = dialog.findChild<QDialogButtonBox*>();
    QVERIFY(sources && output && playback && list && open && duplicate && remove && actions);
    QVERIFY(sources->isAncestorOf(list));
    if (dialog.isRightToLeft()) {
        QVERIFY(sources->geometry().left() > output->geometry().right());
    } else {
        QVERIFY(sources->geometry().right() < output->geometry().left());
    }
    QVERIFY(output->geometry().bottom() < playback->geometry().top());
    auto* save = actions->button(QDialogButtonBox::Save);
    QVERIFY(save && actions->button(QDialogButtonBox::Cancel));
    QVERIFY(!save->isEnabled());
    QVERIFY(!open->isEnabled());
    QVERIFY(!duplicate->isEnabled());
    QVERIFY(!remove->isEnabled());

    dialog.addFiles({path});
    QVERIFY(save->isEnabled());
    list->setCurrentRow(0);
    QVERIFY(duplicate->isEnabled());
    QVERIFY(remove->isEnabled());
    remove->click();
    QVERIFY(!save->isEnabled());
}

void AutomateGeneratorsTest::presentationOrderAndDuplicates()
{
    QTemporaryDir dir;
    const QString a = dir.filePath(QStringLiteral("a.png"));
    const QString b = dir.filePath(QStringLiteral("b.png"));
    QFile af(a), bf(b);
    QVERIFY(af.open(QIODevice::WriteOnly)); af.close();
    QVERIFY(bf.open(QIODevice::WriteOnly)); bf.close();
    pictura::PdfPresentationDialog dialog({}, dir.path());
    dialog.addFiles({b, a});
    auto* list = dialog.findChild<QListWidget*>(QStringLiteral("presentationSources"));
    auto* duplicate = dialog.findChild<QPushButton*>(QStringLiteral("presentationDuplicate"));
    auto* sort = dialog.findChild<QPushButton*>(QStringLiteral("presentationSort"));
    auto* remove = dialog.findChild<QPushButton*>(QStringLiteral("presentationRemove"));
    auto* up = dialog.findChild<QPushButton*>(QStringLiteral("presentationUp"));
    auto* down = dialog.findChild<QPushButton*>(QStringLiteral("presentationDown"));
    QVERIFY(list && duplicate && sort && remove && up && down);
    const auto paths = [&] {
        QStringList result;
        for (const auto& source : dialog.sources()) result.append(source.path);
        return result;
    };

    list->setCurrentRow(0, QItemSelectionModel::ClearAndSelect);
    duplicate->click();
    QCOMPARE(paths(), (QStringList{b, b, a}));
    sort->click();
    QCOMPARE(paths(), (QStringList{a, b, b}));
    QCOMPARE(list->dragDropMode(), QAbstractItemView::InternalMove);
    QVERIFY(list->model()->moveRow({}, 1, {}, 0));
    QCOMPARE(paths(), (QStringList{b, a, b}));

    list->setCurrentRow(0, QItemSelectionModel::ClearAndSelect);
    down->click();
    QCOMPARE(paths(), (QStringList{a, b, b}));
    list->setCurrentRow(1, QItemSelectionModel::ClearAndSelect);
    up->click();
    QCOMPARE(paths(), (QStringList{b, a, b}));
    list->setCurrentRow(2, QItemSelectionModel::ClearAndSelect);
    QCOMPARE(list->selectedItems().size(), 1);
    QCOMPARE(list->selectedItems().first(), list->item(2));
    remove->click();
    QCOMPARE(paths(), (QStringList{b, a}));
}

void AutomateGeneratorsTest::presentationIncludesLiveDocuments()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("disk.png"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.close();

    auto view = std::make_unique<pictura::PictureView>();
    pictura::PdfPresentationDialog dialog({{QStringLiteral("Untitled"), {}, view.get()}}, {});
    dialog.addFiles({path});
    auto* open = dialog.findChild<QCheckBox*>(QStringLiteral("presentationAddOpen"));
    auto* list = dialog.findChild<QListWidget*>(QStringLiteral("presentationSources"));
    auto* duplicate = dialog.findChild<QPushButton*>(QStringLiteral("presentationDuplicate"));
    QVERIFY(open && list && duplicate);
    QVERIFY(open->isEnabled() && !open->isChecked());
    open->click();
    list->setCurrentRow(1);
    duplicate->click();
    const auto sources = dialog.sources();
    QCOMPARE(sources.size(), 3);
    QCOMPARE(sources[0].path, path);
    QVERIFY(sources[1].path.isEmpty());
    QCOMPARE(sources[1].view.data(), view.get());
    QCOMPARE(sources[2].view.data(), view.get());
    view.reset();
    QVERIFY(dialog.sources()[1].view.isNull());

    open->click();
    QVERIFY(!open->isChecked());
    QCOMPARE(dialog.sources().size(), 1);
    QCOMPARE(dialog.sources()[0].path, path);
}

void AutomateGeneratorsTest::presentationBrowseUsesSupportedFormats()
{
    pictura::PdfPresentationDialog dialog({}, {});
    QStringList filters;
    pictura::setOpenFileNameProviderForTest(
        [&](QWidget*, const QString&, const QString&, const QStringList& offered, QString*) {
            filters = offered;
            return QString{};
        });
    const auto reset = qScopeGuard([] { pictura::setOpenFileNameProviderForTest({}); });
    auto* browse = dialog.findChild<QPushButton*>(QStringLiteral("presentationBrowse"));
    QVERIFY(browse);
    browse->click();
    QCOMPARE(filters.size(), 1);
    QCOMPARE(filters.first().section(QLatin1Char('('), -1).chopped(1).split(QLatin1Char(' ')),
             (QStringList{QStringLiteral("*.png"), QStringLiteral("*.jpg"),
                          QStringLiteral("*.jpeg"), QStringLiteral("*.jpe")}));
}

void AutomateGeneratorsTest::folderOrderAndEmpty()
{
    QTemporaryDir dir;
    QString error;
    QVERIFY(pictura::contactSheetFiles(dir.path(), &error).isEmpty());
    QVERIFY(!error.isEmpty());
    for (const auto& name : {"b.PNG", "a.jpg", "A.jpg", "ignored.txt"}) {
        QFile file(dir.filePath(QString::fromLatin1(name)));
        QVERIFY(file.open(QIODevice::WriteOnly));
    }
    const auto files = pictura::contactSheetFiles(dir.path(), &error);
    QVERIFY(error.isEmpty());
    QCOMPARE(files.size(), 3);
    QCOMPARE(QFileInfo(files[0]).fileName(), QStringLiteral("A.jpg"));
    QCOMPARE(QFileInfo(files[1]).fileName(), QStringLiteral("a.jpg"));
    QCOMPARE(QFileInfo(files[2]).fileName(), QStringLiteral("b.PNG"));
}

void AutomateGeneratorsTest::oversizedFolderRefused()
{
    QTemporaryDir dir;
    for (int i = 0; i < 101; ++i) {
        QFile file(dir.filePath(QStringLiteral("image-%1.png").arg(i)));
        QVERIFY(file.open(QIODevice::WriteOnly));
    }
    QString error;
    QVERIFY(pictura::contactSheetFiles(dir.path(), &error).isEmpty());
    QVERIFY(error.contains(QStringLiteral("100")));
}

void AutomateGeneratorsTest::contactSheetDefaults()
{
    QTemporaryDir dir;
    pictura::ContactSheetDialog dialog(dir.path());
    const auto o = dialog.options();
    QCOMPARE(o.width, 8.0); QCOMPARE(o.height, 10.0); QCOMPARE(o.resolution, 72.0);
    QCOMPARE(o.mode, 0); QCOMPARE(o.columns, 5); QCOMPARE(o.rows, 6);
    QVERIFY(o.autoSpacing); QVERIFY(!o.downFirst); QVERIFY(!o.rotate); QVERIFY(!o.captions); QVERIFY(o.flatten);
    QVERIFY(pictura::ContactSheetDialog::validate(o).isEmpty());
}

void AutomateGeneratorsTest::invalidGeometry()
{
    QTemporaryDir dir;
    pictura::ContactSheetOptions o; o.folder = dir.path();
    o.width = 0;
    QVERIFY(!pictura::ContactSheetDialog::validate(o).isEmpty());
    o.width = std::numeric_limits<double>::quiet_NaN();
    QVERIFY(!pictura::ContactSheetDialog::validate(o).isEmpty());
    o.width = 8; o.autoSpacing = false; o.horizontalGap = 1000;
    QVERIFY(!pictura::ContactSheetDialog::validate(o).isEmpty());
    o.autoSpacing = true; o.captions = true; o.fontSize = 1000;
    QVERIFY(!pictura::ContactSheetDialog::validate(o).isEmpty());
}

void AutomateGeneratorsTest::contactSheetPublishesOnlyAfterSuccess()
{
    pictura::test::ScopedStateHome state;
    auto frame = pictura::test::makeMainWindow();
    pictura::PictureView context;
    QTemporaryDir dir;
    const QString first = dir.filePath(QStringLiteral("first.png"));
    const QString second = dir.filePath(QStringLiteral("second.png"));
    QImage image(2, 2, QImage::Format_RGBA8888);
    image.fill(Qt::red); QVERIFY(image.save(first));
    image.fill(Qt::blue); QVERIFY(image.save(second));
    pictura::ContactSheetOptions options;
    options.folder = dir.path(); options.width = 1; options.height = 1;
    options.resolution = 8; options.columns = 1; options.rows = 1;
    QString error;
    QVERIFY(!pictura::runContactSheet(*frame, context, options, {first, second},
                                      [](int) { return false; }, &error));
    QVERIFY(!error.isEmpty());
    QCOMPARE(frame->documentCount(), 0);
    QVERIFY(!pictura::runContactSheet(*frame, context, options, {first, dir.filePath("missing.png")},
                                      [](int) { return true; }, &error));
    QCOMPARE(frame->documentCount(), 0);
    QVERIFY2(pictura::runContactSheet(*frame, context, options, {first, second},
                                      [](int) { return true; }, &error), qPrintable(error));
    QCOMPARE(frame->documentCount(), 2);
    QVERIFY(frame->isDocumentDirty(0));
    const auto cancel = pictura::UnsavedChoice::Cancel;
    pictura::setRequestUnsavedChoice(&cancel);
    const bool closed = frame->closeDocument(0, true);
    pictura::setRequestUnsavedChoice(nullptr);
    QVERIFY(!closed);
    QCOMPARE(frame->documentCount(), 2);
    QVERIFY(frame->closeDocument(1, false));
    QVERIFY(frame->closeDocument(0, false));
}

void AutomateGeneratorsTest::sheetsRespectModeResolutionAndPageContent()
{
    pictura::test::ScopedStateHome state;
    auto frame = pictura::test::makeMainWindow();
    pictura::PictureView context;
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString dark = dir.filePath(QStringLiteral("dark.png"));
    const QString light = dir.filePath(QStringLiteral("light.png"));
    QImage input(4, 4, QImage::Format_RGBA8888);
    input.fill(QColor(48, 48, 48));
    QVERIFY(input.save(dark));
    input.fill(QColor(184, 184, 184));
    QVERIFY(input.save(light));

    pictura::ContactSheetOptions options;
    options.folder = dir.path();
    options.width = 2;
    options.height = 1;
    options.resolution = 20;
    options.columns = 1;
    options.rows = 1;
    options.mode = 1;
    options.flatten = true;
    QString error;
    QVERIFY2(pictura::runContactSheet(*frame, context, options, {dark, light},
                                    [](int) { return true; }, &error), qPrintable(error));
    QCOMPARE(frame->documentCount(), 2);
    for (int page = 0; page < 2; ++page) {
        const auto* view = frame->viewAt(page);
        QVERIFY(view);
        QCOMPARE(view->document_width(), 40);
        QCOMPARE(view->document_height(), 20);
        QCOMPARE(view->document_mode(), QStringLiteral("grayscale"));
        QCOMPARE(pictura::document_ppi(*view), 20.0);
        QCOMPARE(view->layer_count(), 1);
    }
    const QImage first = frame->canvasAt(0)->image();
    const QImage second = frame->canvasAt(1)->image();
    QCOMPARE(first.size(), QSize(40, 20));
    QCOMPARE(second.size(), QSize(40, 20));
    const QColor darkCenter = first.pixelColor(20, 10);
    const QColor lightCenter = second.pixelColor(20, 10);
    QCOMPARE(darkCenter.red(), darkCenter.green());
    QCOMPARE(lightCenter.red(), lightCenter.blue());
    QVERIFY(darkCenter.red() + 40 < lightCenter.red());
    QVERIFY(frame->closeDocument(1, false));
    QVERIFY(frame->closeDocument(0, false));
}

void AutomateGeneratorsTest::cancelContactSheetBetweenPages()
{
    pictura::test::ScopedStateHome state;
    auto frame = pictura::test::makeMainWindow();
    pictura::PictureView context;
    QTemporaryDir dir;
    const QString first = dir.filePath(QStringLiteral("first.png"));
    const QString second = dir.filePath(QStringLiteral("second.png"));
    QImage input(2, 2, QImage::Format_RGBA8888);
    input.fill(Qt::red); QVERIFY(input.save(first)); QVERIFY(input.save(second));
    pictura::ContactSheetOptions options;
    options.folder = dir.path(); options.width = 1; options.height = 1;
    options.resolution = 8; options.columns = 1; options.rows = 1;
    bool requestedCancel = false;
    QString error;
    const bool success = pictura::runContactSheet(*frame, context, options, {first, second},
        [&](int page) {
            if (page == 1) {
                auto* progress = frame->findChild<QProgressDialog*>();
                if (progress) {
                    auto* button = progress->findChild<QPushButton*>();
                    if (button) { requestedCancel = true; button->click(); }
                }
            }
            return true;
        }, &error);
    QVERIFY(requestedCancel);
    QVERIFY(!success);
    QVERIFY(error.contains(QStringLiteral("cancel"), Qt::CaseInsensitive));
    QCOMPARE(frame->documentCount(), 0);
}

void AutomateGeneratorsTest::contactSheetHonorsExifOrientation()
{
    pictura::test::ScopedStateHome state;
    auto frame = pictura::test::makeMainWindow();
    pictura::PictureView context;
    QTemporaryDir dir;
    QImage input(16, 8, QImage::Format_RGB888);
    for (int y = 0; y < input.height(); ++y)
        for (int x = 0; x < input.width(); ++x)
            input.setPixelColor(x, y, x < 8 ? Qt::red : Qt::blue);
    QByteArray encoded;
    QBuffer buffer(&encoded); QVERIFY(buffer.open(QIODevice::WriteOnly));
    QVERIFY(input.save(&buffer, "JPG", 100));
    auto saveOriented = [&](const QString& name, const char* exif) {
        QFile file(dir.filePath(name));
        if (!file.open(QIODevice::WriteOnly)) return false;
        return file.write(encoded.left(2) + QByteArray::fromHex(exif) + encoded.mid(2)) > 0;
    };
    QVERIFY(saveOriented(QStringLiteral("rotate.jpg"), "ffe1002245786966000049492a0008000000010012010300010000000600000000000000"));
    QVERIFY(saveOriented(QStringLiteral("mirror.jpg"), "ffe1002245786966000049492a0008000000010012010300010000000200000000000000"));
    pictura::ContactSheetOptions options;
    options.folder = dir.path(); options.width = 1; options.height = 1; options.resolution = 32;
    options.columns = 1; options.rows = 1;
    QString error;
    QVERIFY2(pictura::runContactSheet(*frame, context, options,
        {dir.filePath(QStringLiteral("rotate.jpg")), dir.filePath(QStringLiteral("mirror.jpg"))},
        [](int) { return true; }, &error), qPrintable(error));
    QCOMPARE(frame->documentCount(), 2);
    const QImage rotated = frame->canvasAt(0)->image();
    const QImage mirrored = frame->canvasAt(1)->image();
    QVERIFY(!rotated.isNull()); QVERIFY(!mirrored.isNull());
    const QColor top = rotated.pixelColor(16, 4), bottom = rotated.pixelColor(16, 27);
    QVERIFY(top.red() > top.blue()); QVERIFY(bottom.blue() > bottom.red());
    const QColor left = mirrored.pixelColor(4, 16), right = mirrored.pixelColor(27, 16);
    QVERIFY(left.blue() > left.red()); QVERIFY(right.red() > right.blue());
    QVERIFY(frame->closeDocument(1, false)); QVERIFY(frame->closeDocument(0, false));
}

void AutomateGeneratorsTest::captionUsesSelectedFontAndIsVisible()
{
    pictura::test::ScopedStateHome state;
    auto frame = pictura::test::makeMainWindow();
    const int fontId = QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/NotoSans-Regular.ttf"));
    QVERIFY(fontId >= 0);
    const QStringList families = QFontDatabase::applicationFontFamilies(fontId);
    QVERIFY(!families.isEmpty());
    const QString family = families.first();
    pictura::PictureView context;
    QTemporaryDir dir;
    const QString source = dir.filePath(QStringLiteral("Tall glyphs.png"));
    QImage input(2, 2, QImage::Format_RGBA8888);
    input.fill(Qt::red); QVERIFY(input.save(source));
    pictura::ContactSheetOptions options;
    options.folder = dir.path(); options.width = 2; options.height = 1;
    options.resolution = 72; options.columns = 1; options.rows = 1;
    options.captions = true; options.font = family; options.fontSize = 12; options.flatten = false;
    QString error;
    QVERIFY2(pictura::runContactSheet(*frame, context, options, {source},
                                      [](int) { return true; }, &error), qPrintable(error));
    QCOMPARE(frame->documentCount(), 1);
    const auto caption = pictura::type_api::readLayer(*frame->viewAt(0), QStringLiteral("2"));
    QVERIFY(caption.isType);
    QCOMPARE(caption.spec.font, family);
    const QImage result = frame->canvasAt(0)->image();
    QVERIFY(!result.isNull());
    const int captionTop = result.height() - int(pictura::contactSheetCaptionHeight(options));
    int ink = 0;
    for (int y = qMax(0, captionTop); y < result.height(); ++y)
        for (int x = 0; x < result.width(); ++x)
            if (qGray(result.pixel(x, y)) < 128) ++ink;
    QVERIFY2(ink > 0, "caption contains visible dark glyph pixels");
    QVERIFY(frame->closeDocument(0, false));
}

PICTURA_QT_TEST_MAIN(AutomateGeneratorsTest)
#include "tst_automate_generators.moc"
