#include "api/view_bridge.h"
#include "commands.h"
#include "frame.h"
#include "qt_test_support.h"

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtGui/QImage>
#include <QtTest/QtTest>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpinBox>

#include <functional>

namespace {

using pictura::PicturaMainWindow;

bool dispatchGallery(PicturaMainWindow& window, const std::function<void(QDialog&)>& interact)
{
    bool opened = false;
    QString unexpectedWarning;
    QTimer warningWatcher;
    warningWatcher.setInterval(50);
    QObject::connect(&warningWatcher, &QTimer::timeout, &window, [&] {
        if (auto* message = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
            unexpectedWarning = message->text();
            message->accept();
        }
    });
    warningWatcher.start();
    QTimer::singleShot(0, &warningWatcher, [&] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!dialog) return;
        opened = dialog->objectName() == QLatin1String("webPhotoGallery");
        if (opened) interact(*dialog);
        if (dialog->isVisible()) dialog->reject();
    });
    const bool dispatched = window.registry()->dispatch(QStringLiteral("file.automate.web.photo.gallery"));
    if (!unexpectedWarning.isEmpty()) qWarning().noquote() << unexpectedWarning;
    return dispatched && opened && unexpectedWarning.isEmpty();
}

void exportGallery(QDialog& dialog)
{
    if (auto* buttons = dialog.findChild<QDialogButtonBox*>()) {
        buttons->button(QDialogButtonBox::Ok)->click();
    }
}

QByteArray contents(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
}

bool savePhoto(const QString& path)
{
    QImage image(4, 3, QImage::Format_RGB32);
    image.fill(Qt::red);
    return image.save(path);
}

} // namespace

class WebPhotoGalleryTest : public QObject {
    Q_OBJECT
private slots:
    void opensWithoutDocument();
    void sourceOrderAndFiltering();
    void rejectsSettings();
    void leavesOpenDocumentsUntouched();
};

void WebPhotoGalleryTest::opensWithoutDocument()
{
    pictura::test::ScopedStateHome state;
    auto window = pictura::test::makeMainWindow();
    QCOMPARE(window->documentCount(), 0);
    QVERIFY(dispatchGallery(*window, [](QDialog& dialog) {
        auto* source = dialog.findChild<QComboBox*>(QStringLiteral("webGallerySourceMode"));
        auto* style = dialog.findChild<QComboBox*>(QStringLiteral("webGalleryStyle"));
        auto* extension = dialog.findChild<QComboBox*>(QStringLiteral("webGalleryExtension"));
        auto* dimensions = dialog.findChild<QCheckBox*>(QStringLiteral("webGalleryDimensions"));
        auto* large = dialog.findChild<QSpinBox*>(QStringLiteral("webGalleryLarge"));
        auto* thumb = dialog.findChild<QSpinBox*>(QStringLiteral("webGalleryThumbnail"));
        auto* quality = dialog.findChild<QSpinBox*>(QStringLiteral("webGalleryQuality"));
        QVERIFY(source && style && extension && dimensions && large && thumb && quality);
        QCOMPARE(source->count(), 2);
        QCOMPARE(source->currentIndex(), 0);
        QVERIFY(dialog.findChild<QLineEdit*>(QStringLiteral("webGalleryDestination")));
        QCOMPARE(style->currentIndex(), 0);
        QCOMPARE(extension->currentText(), QStringLiteral(".html"));
        QVERIFY(dimensions->isChecked());
        QCOMPARE(large->value(), 1600);
        QCOMPARE(thumb->value(), 240);
        QCOMPARE(quality->value(), 85);
    }));
}

void WebPhotoGalleryTest::sourceOrderAndFiltering()
{
    pictura::test::ScopedStateHome state;
    auto window = pictura::test::makeMainWindow();
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QDir root(directory.path());
    QVERIFY(root.mkpath(QStringLiteral("sources/nested")));
    const QString first = root.filePath(QStringLiteral("sources/a-photo.png"));
    const QString second = root.filePath(QStringLiteral("sources/B-photo.png"));
    QVERIFY(savePhoto(first));
    QVERIFY(savePhoto(second));
    QVERIFY(savePhoto(root.filePath(QStringLiteral("sources/.hidden.png"))));
    QVERIFY(savePhoto(root.filePath(QStringLiteral("sources/nested/nested.png"))));
    QVERIFY(QFile::link(first, root.filePath(QStringLiteral("sources/symlink.png"))));
    const auto explicitOutput = root.filePath(QStringLiteral("explicit"));
    QVERIFY(dispatchGallery(*window, [&](QDialog& dialog) {
        auto* photos = dialog.findChild<QListWidget*>(QStringLiteral("webGalleryFiles"));
        auto* up = dialog.findChild<QPushButton*>(QStringLiteral("webGalleryMoveUp"));
        auto* destination = dialog.findChild<QLineEdit*>(QStringLiteral("webGalleryDestination"));
        QVERIFY(photos && up && destination);
        photos->addItems({first, second});
        photos->setCurrentRow(1);
        up->click();
        destination->setText(explicitOutput);
        exportGallery(dialog);
    }));
    const auto explicitIndex = contents(explicitOutput + QStringLiteral("/index.html"));
    QVERIFY(explicitIndex.contains("B-photo.png"));
    QVERIFY(explicitIndex.indexOf("B-photo.png") < explicitIndex.indexOf("a-photo.png"));
    const auto folderOutput = root.filePath(QStringLiteral("folder"));
    QVERIFY(dispatchGallery(*window, [&](QDialog& dialog) {
        auto* mode = dialog.findChild<QComboBox*>(QStringLiteral("webGallerySourceMode"));
        auto* folder = dialog.findChild<QLineEdit*>(QStringLiteral("webGalleryFolder"));
        auto* destination = dialog.findChild<QLineEdit*>(QStringLiteral("webGalleryDestination"));
        QVERIFY(mode && folder && destination);
        mode->setCurrentIndex(1);
        folder->setText(root.filePath(QStringLiteral("sources")));
        destination->setText(folderOutput);
        exportGallery(dialog);
    }));
    const auto folderIndex = contents(folderOutput + QStringLiteral("/index.html"));
    QVERIFY(folderIndex.contains("a-photo.png"));
    QVERIFY(folderIndex.indexOf("a-photo.png") < folderIndex.indexOf("B-photo.png"));
    QVERIFY(!folderIndex.contains(".hidden.png"));
    QVERIFY(!folderIndex.contains("nested.png"));
    QVERIFY(!folderIndex.contains("symlink.png"));
}

void WebPhotoGalleryTest::rejectsSettings()
{
    pictura::test::ScopedStateHome state;
    auto window = pictura::test::makeMainWindow();
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString source = directory.filePath(QStringLiteral("photo.png"));
    QVERIFY(savePhoto(source));
    const QString unsupported = directory.filePath(QStringLiteral("unsupported.tiff"));
    QVERIFY(QFile::copy(source, unsupported));
    const QString output = directory.filePath(QStringLiteral("gallery"));
    for (const int fixture : {0, 257, -1, -2, -3}) {
        QString warning;
        QVERIFY(dispatchGallery(*window, [&](QDialog& dialog) {
            auto* photos = dialog.findChild<QListWidget*>(QStringLiteral("webGalleryFiles"));
            auto* destination = dialog.findChild<QLineEdit*>(QStringLiteral("webGalleryDestination"));
            auto* title = dialog.findChild<QLineEdit*>(QStringLiteral("webGalleryTitle"));
            auto* large = dialog.findChild<QSpinBox*>(QStringLiteral("webGalleryLarge"));
            QVERIFY(photos && destination && title && large);
            destination->setText(output);
            if (fixture >= 0) {
                for (int i = 0; i < fixture; ++i) photos->addItem(source);
            } else {
                photos->addItem(fixture == -3 ? unsupported : source);
                if (fixture == -1) title->setText(QString(257, QLatin1Char('a')));
                if (fixture == -2) large->setValue(100);
            }
            QTimer::singleShot(0, &dialog, [&] {
                if (auto* message = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
                    warning = message->text();
                    message->accept();
                }
            });
            exportGallery(dialog);
        }));
        QVERIFY2(!warning.isEmpty(), "expected validation to identify the invalid input");
        QVERIFY(!QFile::exists(output));
    }
}

void WebPhotoGalleryTest::leavesOpenDocumentsUntouched()
{
    pictura::test::ScopedStateHome state;
    auto window = pictura::test::makeMainWindow();
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString source = directory.filePath(QStringLiteral("photo.png"));
    QVERIFY(savePhoto(source));
    const auto before = contents(source);
    auto* view = new pictura::PictureView(window.get());
    QVERIFY(view->open_image(source));
    window->addDocument(view, QString());
    const QString name = window->documentName(0);
    const int history = view->history_count();
    const auto pixel = view->composite_argb(0, 0);
    const bool dirty = window->isDocumentDirty(0);
    const auto destinationPath = directory.filePath(QStringLiteral("gallery"));

    QVERIFY(dispatchGallery(*window, [&](QDialog& dialog) {
        auto* photos = dialog.findChild<QListWidget*>(QStringLiteral("webGalleryFiles"));
        auto* destination = dialog.findChild<QLineEdit*>(QStringLiteral("webGalleryDestination"));
        QVERIFY(photos && destination);
        photos->addItem(source);
        destination->setText(destinationPath);
        exportGallery(dialog);
    }));
    QVERIFY(QFile::exists(destinationPath + QStringLiteral("/index.html")));
    QCOMPARE(window->documentCount(), 1);
    QCOMPARE(window->viewAt(0), view);
    QCOMPARE(window->documentName(0), name);
    QCOMPARE(window->isDocumentDirty(0), dirty);
    QCOMPARE(view->history_count(), history);
    QCOMPARE(view->composite_argb(0, 0), pixel);
    QCOMPARE(contents(source), before);
}

PICTURA_QT_TEST_MAIN(WebPhotoGalleryTest)
#include "tst_web_photo_gallery.moc"
