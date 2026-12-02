#include <QtTest/QtTest>

#include "api/type_api.h"
#include "commands.h"
#include "dialogs.h"
#include "frame.h"
#include "image_view.h"
#include "picture_package.h"
#include "pictura_app/src/cxxqt_object/open_jobs.cxxqt.h"
#include "qt_test_support.h"
#include "type_fonts.h"

#include <QtCore/QDir>
#include <QtCore/QElapsedTimer>
#include <QtCore/QFile>
#include <QtCore/QMimeData>
#include <QtCore/QUrl>
#include <QtGui/QDragEnterEvent>
#include <QtGui/QDropEvent>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QTableWidget>

namespace {

QString capture(const rust::String& value)
{
    return QString::fromUtf8(value.data(), static_cast<qsizetype>(value.size()));
}

pictura::PackageConfig config(const QString& path, bool folder = false)
{
    pictura::PackageConfig out{};
    out.layout = rust::String("pictura-picture-package 1\nname Test Package\npage-mm 25 25\n"
                              "slot-mm 0 0 12 25\nslot-mm 13 0 12 25\n");
    if (folder) out.folder = rust::String(path.toStdString());
    else out.source = rust::String(path.toStdString());
    out.ppi = 72;
    out.font_size = 6;
    return out;
}

bool fixture(const QString& path, QColor color)
{
    QImage photo(4, 4, QImage::Format_RGBA8888);
    photo.fill(color);
    return photo.save(path);
}

bool waitForWorker(const pictura::PackageJob& job)
{
    QElapsedTimer timer;
    timer.start();
    while (pictura::package_running(job) && timer.elapsed() < 5000) QTest::qWait(5);
    return !pictura::package_running(job);
}

bool publish(PicturaMainWindow& frame, pictura::PackageJob& job)
{
    return pictura::publishPicturePackage(frame, job,
        [&](quint32 index, pictura::PictureView& view) { return pictura::package_install(job, index, view); });
}

} // namespace

class PicturePackageTest : public QObject {
    Q_OBJECT
private slots:
    void opensWithoutDocument();
    void repeatsAndReplaces();
    void folderCreatesRepeatedPages();
    void customLayoutRoundTrips();
    void invalidLayoutKeepsSelection();
    void labelsAndFlattening();
    void promptsBeforeClosingUnsavedOutput();
    void cancelsWithoutPartialTabs();
};

void PicturePackageTest::opensWithoutDocument()
{
    pictura::test::ScopedStateHome state;
    auto frame = pictura::test::makeMainWindow();
    bool opened = false;
    QTimer::singleShot(0, frame.get(), [&] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!dialog) return;
        dialog->reject();
        QCOMPARE(dialog->objectName(), QStringLiteral("picturePackage"));
        auto* ppi = dialog->findChild<QSpinBox*>(QStringLiteral("packageResolution"));
        auto* layout = dialog->findChild<QComboBox*>(QStringLiteral("packagePreset"));
        auto* flatten = dialog->findChild<QCheckBox*>(QStringLiteral("packageFlatten"));
        auto* label = dialog->findChild<QComboBox*>(QStringLiteral("packageLabelMode"));
        QVERIFY(ppi && layout && flatten && label);
        QCOMPARE(ppi->value(), 300);
        QCOMPARE(ppi->minimum(), 36);
        QCOMPARE(ppi->maximum(), 600);
        QVERIFY(layout->itemText(0).contains(QStringLiteral("US Letter")));
        QVERIFY(layout->itemText(1).contains(QStringLiteral("A4")));
        QVERIFY(!flatten->isChecked());
        QCOMPARE(label->currentIndex(), 0);
        opened = true;
    });
    QVERIFY(frame->registry()->dispatch(QStringLiteral("file.automate.picture.package")));
    QVERIFY(opened);
    QCOMPARE(frame->documentCount(), 0);
}

void PicturePackageTest::repeatsAndReplaces()
{
    pictura::test::ScopedStateHome state;
    auto frame = pictura::test::makeMainWindow();
    QTemporaryDir dir;
    const auto base = dir.filePath(QStringLiteral("red.png"));
    const auto replacement = dir.filePath(QStringLiteral("blue.png"));
    QVERIFY(fixture(base, Qt::red));
    QVERIFY(fixture(replacement, Qt::blue));
    pictura::PictureView context;
    auto job = pictura::package_start(context, config(base), {QString{}, replacement});
    QVERIFY(waitForWorker(*job));
    const auto error = pictura::package_finish(*job);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(publish(*frame, *job));
    QCOMPARE(frame->documentCount(), 1);
    const auto image = frame->canvasAt(0)->image();
    QCOMPARE(image.size(), QSize(71, 71));
    QCOMPARE(image.pixelColor(15, 35), QColor(Qt::red));
    QCOMPARE(image.pixelColor(54, 35), QColor(Qt::blue));
    QVERIFY(frame->closeDocument(0, false));

    bool dropped = false;
    QTimer::singleShot(0, frame.get(), [&] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!dialog) return;
        auto* file = dialog->findChild<QLineEdit*>(QStringLiteral("packageSource"));
        auto* ppi = dialog->findChild<QSpinBox*>(QStringLiteral("packageResolution"));
        auto* preview = dialog->findChild<QWidget*>(QStringLiteral("packagePreview"));
        auto* buttons = dialog->findChild<QDialogButtonBox*>();
        if (!file || !ppi || !preview || !buttons) { dialog->reject(); return; }
        file->setText(base);
        ppi->setValue(36);
        const QSizeF paper = QSizeF(215.9, 279.4).scaled(
            preview->width() - 24, preview->height() - 24, Qt::KeepAspectRatio);
        const QPointF second((preview->width() - paper.width()) / 2 + paper.width() * 0.43,
                             (preview->height() - paper.height()) / 2 + paper.height() * 0.67);
        QMimeData files;
        files.setUrls({QUrl::fromLocalFile(replacement)});
        QDragEnterEvent drag(second.toPoint(), Qt::CopyAction, &files, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(preview, &drag);
        QDropEvent drop(second, Qt::CopyAction, &files, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(preview, &drop);
        dropped = drop.isAccepted();
        if (dropped) buttons->button(QDialogButtonBox::Ok)->click();
        else dialog->reject();
    });
    QVERIFY(frame->registry()->dispatch(QStringLiteral("file.automate.picture.package")));
    QVERIFY(dropped);
    QCOMPARE(frame->documentCount(), 1);
    const auto fromDrop = frame->canvasAt(0)->image();
    QCOMPARE(fromDrop.size(), QSize(306, 396));
    QCOMPARE(fromDrop.pixelColor(130, 100), QColor(Qt::red));
    QCOMPARE(fromDrop.pixelColor(130, 270), QColor(Qt::blue));
    QVERIFY(frame->closeDocument(0, false));
}

void PicturePackageTest::folderCreatesRepeatedPages()
{
    pictura::test::ScopedStateHome state;
    auto frame = pictura::test::makeMainWindow();
    QTemporaryDir dir;
    QVERIFY(fixture(dir.filePath(QStringLiteral("A.png")), Qt::red));
    QVERIFY(fixture(dir.filePath(QStringLiteral("b.png")), Qt::blue));
    QVERIFY(fixture(dir.filePath(QStringLiteral(".hidden.png")), Qt::green));
    QVERIFY(QDir(dir.path()).mkdir(QStringLiteral("nested")));
    QVERIFY(fixture(dir.filePath(QStringLiteral("nested/x.png")), Qt::black));
    pictura::PictureView context;
    auto job = pictura::package_start(context, config(dir.path(), true), {});
    QVERIFY(waitForWorker(*job));
    const auto error = pictura::package_finish(*job);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(publish(*frame, *job));
    QCOMPARE(frame->documentCount(), 2);
    for (const int x : {15, 54}) {
        QCOMPARE(frame->canvasAt(0)->image().pixelColor(x, 35), QColor(Qt::red));
        QCOMPARE(frame->canvasAt(1)->image().pixelColor(x, 35), QColor(Qt::blue));
    }
    QVERIFY(frame->closeDocument(1, false));
    QVERIFY(frame->closeDocument(0, false));
}

void PicturePackageTest::customLayoutRoundTrips()
{
    QTemporaryDir dir;
    const auto native = QStringLiteral("pictura-picture-package 1\nname Portraits\npage-mm 72 95\n"
                                       "slot-mm 10 5 48 30\nslot-mm 9 50 42 21\n");
    const auto layout = pictura::package_check_layout(native);
    QVERIFY(layout.error.empty());
    QCOMPARE(capture(layout.name), QStringLiteral("Portraits"));
    const auto path = dir.filePath(QStringLiteral("portrait.kpl"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    const auto bytes = capture(layout.text).toUtf8();
    QCOMPARE(file.write(bytes), bytes.size());
    file.close();
    const auto loaded = pictura::package_load_layout(path);
    QVERIFY(loaded.error.empty());
    QCOMPARE(capture(loaded.text), capture(layout.text));
    QCOMPARE(loaded.width, 72000u);
    QCOMPARE(loaded.height, 95000u);
    QCOMPARE(loaded.regions.size(), size_t{8});
    QCOMPARE(loaded.regions[4], 9000u);
}

void PicturePackageTest::invalidLayoutKeepsSelection()
{
    pictura::test::ScopedStateHome state;
    auto frame = pictura::test::makeMainWindow();
    bool checked = false;
    QTimer::singleShot(0, frame.get(), [&] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!dialog) return;
        auto* button = dialog->findChild<QPushButton*>(QStringLiteral("packageEditLayout"));
        if (!button) { dialog->reject(); return; }
        QTimer::singleShot(0, dialog, [&] {
            auto* editor = qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if (!editor || editor == dialog) return;
            auto* regions = editor->findChild<QTableWidget*>(QStringLiteral("packageLayoutRegions"));
            auto* controls = editor->findChild<QDialogButtonBox*>();
            if (regions && controls) {
                regions->item(0, 0)->setText(QStringLiteral("900"));
                checked = !controls->button(QDialogButtonBox::Ok)->isEnabled();
            }
            editor->reject();
        });
        button->click();
        const auto* preset = dialog->findChild<QComboBox*>(QStringLiteral("packagePreset"));
        checked = checked && preset && preset->currentIndex() == 0;
        dialog->reject();
    });
    QVERIFY(frame->registry()->dispatch(QStringLiteral("file.automate.picture.package")));
    QVERIFY(checked);
}

void PicturePackageTest::labelsAndFlattening()
{
    pictura::test::ScopedStateHome state;
    auto frame = pictura::test::makeMainWindow();
    QTemporaryDir dir;
    const auto path = dir.filePath(QStringLiteral("Red.png"));
    QVERIFY(fixture(path, Qt::red));
    pictura::PictureView context;
    pictura::registerTypeFont(QStringLiteral("Noto Sans"));
    for (const bool flatten : {false, true}) {
        auto options = config(path);
        options.label_mode = 1;
        options.font = rust::String("Noto Sans");
        options.flatten = flatten;
        auto job = pictura::package_start(context, options, {QString{}, QString{}});
        QVERIFY(waitForWorker(*job));
        const auto error = pictura::package_finish(*job);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QVERIFY(publish(*frame, *job));
    }
    QCOMPARE(frame->documentCount(), 2);
    QVERIFY(pictura::type_api::readLayer(*frame->viewAt(0), QStringLiteral("2")).isType);
    QVERIFY(!pictura::type_api::readLayer(*frame->viewAt(1), QStringLiteral("2")).isType);
    QCOMPARE(frame->canvasAt(0)->image(), frame->canvasAt(1)->image());
    QVERIFY(frame->closeDocument(1, false));
    QVERIFY(frame->closeDocument(0, false));
}

void PicturePackageTest::promptsBeforeClosingUnsavedOutput()
{
    pictura::test::ScopedStateHome state;
    auto frame = pictura::test::makeMainWindow();
    QTemporaryDir dir;
    const auto path = dir.filePath(QStringLiteral("Green.png"));
    QVERIFY(fixture(path, Qt::green));
    pictura::PictureView context;
    auto job = pictura::package_start(context, config(path), {QString{}, QString{}});
    QVERIFY(waitForWorker(*job));
    QVERIFY(pictura::package_finish(*job).isEmpty());
    QVERIFY(publish(*frame, *job));
    QVERIFY(frame->isDocumentDirty(0));
    const auto choice = pictura::UnsavedChoice::Cancel;
    pictura::setRequestUnsavedChoice(&choice);
    const bool closed = frame->closeDocument(0, true);
    pictura::setRequestUnsavedChoice(nullptr);
    QVERIFY(!closed);
    QCOMPARE(frame->documentCount(), 1);
    QVERIFY(frame->isDocumentDirty(0));
    QVERIFY(frame->closeDocument(0, false));
}

void PicturePackageTest::cancelsWithoutPartialTabs()
{
    pictura::test::ScopedStateHome state;
    auto frame = pictura::test::makeMainWindow();
    QTemporaryDir dir;
    const auto first = dir.filePath(QStringLiteral("a.png"));
    const auto second = dir.filePath(QStringLiteral("b.png"));
    QVERIFY(fixture(first, Qt::red));
    QFile corrupt(second);
    QVERIFY(corrupt.open(QIODevice::WriteOnly));
    QVERIFY(corrupt.write("bad png") > 0);
    corrupt.close();
    pictura::PictureView context;
    {
        auto job = pictura::package_start(context, config(dir.path(), true), {});
        QVERIFY(waitForWorker(*job));
        QCOMPARE(pictura::package_progress(*job), 500u);
        QVERIFY(pictura::package_finish(*job).contains(QStringLiteral("b.png")));
        QVERIFY(!publish(*frame, *job));
    }
    QVERIFY(fixture(second, Qt::blue));
    {
        auto job = pictura::package_start(context, config(dir.path(), true), {});
        QVERIFY(waitForWorker(*job));
        QVERIFY(pictura::package_finish(*job).isEmpty());
        QVERIFY(!pictura::publishPicturePackage(*frame, *job, [&](quint32 index, pictura::PictureView& view) {
            return index == 0 && pictura::package_install(*job, index, view);
        }));
        QCOMPARE(frame->documentCount(), 0);
    }
    auto job = pictura::package_start(context, config(dir.path(), true), {});
    QVERIFY(waitForWorker(*job));
    QVERIFY(pictura::package_finish(*job).isEmpty());
    pictura::package_cancel(*job);
    QVERIFY(!publish(*frame, *job));
    QCOMPARE(frame->documentCount(), 0);
}

PICTURA_QT_TEST_MAIN(PicturePackageTest)
#include "tst_picture_package.moc"
