#include <QtTest/QtTest>
#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtCore/QTemporaryDir>

#include "api/transform_bridge.h"
#include "api/paint_bridge.h"
#include "commands.h"
#include "frame.h"
#include "qt_test_support.h"

class CropStraightenPhotosTest : public QObject {
    Q_OBJECT
private slots:
    void init();
    void splitPhotos();
    void selectedPhoto();
    void ambiguousSelection();
    void noCandidates();
    void noSelection();
    void stagingFailure();
    void memoryRefusal();
    void complexStackRefusedBeforeComposite();
    void detectorMemoryRefusal();
    void outputMemoryRefusal();
private:
    pictura::PictureView* makeScan(bool photos = true);
    pictura::test::ScopedStateHome home_;
    QTemporaryDir directory_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void CropStraightenPhotosTest::init()
{
    QVERIFY(home_.isValid());
    QVERIFY(directory_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_);
}

pictura::PictureView* CropStraightenPhotosTest::makeScan(bool photos)
{
    QImage image(220, 130, QImage::Format_RGB32);
    image.fill(QColor(240, 240, 240));
    if (photos) {
        QPainter painter(&image);
        for (const auto& item : {QPointF(58, 62), QPointF(161, 68)}) {
            const bool first = item.x() < 100;
            painter.save();
            painter.translate(item);
            painter.rotate(first ? 12 : -9);
            painter.fillRect(QRect(-32, -18, 64, 36), QColor(25, 25, 25));
            painter.fillRect(QRect(-29, -15, 58, 30),
                             first ? QColor(110, 150, 100) : QColor(100, 110, 150));
            painter.fillRect(QRect(-23, -10, 9, 8), QColor(210, 45, 50));
            painter.fillRect(QRect(12, 4, 9, 7), QColor(35, 60, 200));
            painter.restore();
        }
    }
    const QString path = directory_.filePath(QStringLiteral("scan.png"));
    if (!image.save(path)) return nullptr;
    auto* view = new pictura::PictureView(window_.get());
    if (!view->open_image(path)) { delete view; return nullptr; }
    window_->addDocument(view, QString());
    return view;
}

void CropStraightenPhotosTest::splitPhotos()
{
    auto* source = makeScan();
    QVERIFY(source);
    const int history = source->history_count();
    window_->registry()->refresh();
    QVERIFY(window_->registry()->dispatch(QStringLiteral("file.automate.crop.and.straighten.photos")));
    QCOMPARE(window_->documentCount(), 3);
    QCOMPARE(source->history_count(), history);
    for (int i = 1; i < 3; ++i) {
        auto* photo = window_->viewAt(i);
        QVERIFY(qAbs(photo->document_width() - 64) <= 3);
        QVERIFY(qAbs(photo->document_height() - 36) <= 3);
        const QColor red = QColor::fromRgba(photo->composite_argb(13, 11));
        const QColor blue = QColor::fromRgba(photo->composite_argb(47, 25));
        QVERIFY(red.red() > red.blue() + 40);
        QVERIFY(blue.blue() > blue.red() + 40);
    }
}

void CropStraightenPhotosTest::selectedPhoto()
{
    auto* source = makeScan();
    QVERIFY(source);
    QVERIFY(source->select_rect(151, 58, 20, 20, QStringLiteral("new"), 0));
    const int history = source->history_count();
    window_->show();
    QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
    auto* nativeWindow = window_->windowHandle();
    QVERIFY(nativeWindow);
    window_->registry()->refresh();
    QTest::keyPress(nativeWindow, Qt::Key_Alt, Qt::AltModifier);
    const bool altHeld = QGuiApplication::keyboardModifiers().testFlag(Qt::AltModifier);
    const bool dispatched = altHeld
        && window_->registry()->dispatch(QStringLiteral("file.automate.crop.and.straighten.photos"));
    QTest::keyRelease(nativeWindow, Qt::Key_Alt);
    QVERIFY(altHeld);
    QVERIFY(dispatched);
    QCOMPARE(window_->documentCount(), 2);
    QCOMPARE(source->history_count(), history);
    auto* photo = window_->viewAt(1);
    QVERIFY(qAbs(photo->document_width() - 64) <= 3);
    QVERIFY(qAbs(photo->document_height() - 36) <= 3);
    const QColor center = QColor::fromRgba(photo->composite_argb(
        photo->document_width() / 2, photo->document_height() / 2));
    QVERIFY(center.blue() > center.green() + 25);
}

void CropStraightenPhotosTest::ambiguousSelection()
{
    auto* source = makeScan();
    QVERIFY(source);
    QVERIFY(source->select_rect(20, 30, 180, 80, QStringLiteral("new"), 0));
    const auto result = pictura::scan_photos_prepare(*source, true, -1);
    QVERIFY(!pictura::scan_photos_error(*result).isEmpty());
    QCOMPARE(pictura::scan_photos_count(*result), 0u);
    QCOMPARE(window_->documentCount(), 1);
}

void CropStraightenPhotosTest::noCandidates()
{
    auto* source = makeScan(false);
    QVERIFY(source);
    const int history = source->history_count();
    const auto result = pictura::scan_photos_prepare(*source, false, -1);
    QVERIFY(!pictura::scan_photos_error(*result).isEmpty());
    QCOMPARE(pictura::scan_photos_count(*result), 0u);
    QCOMPARE(source->history_count(), history);
    QCOMPARE(window_->documentCount(), 1);
}

void CropStraightenPhotosTest::noSelection()
{
    auto* source = makeScan();
    QVERIFY(source);
    auto absent = pictura::scan_photos_prepare(*source, true, -1);
    QVERIFY(!pictura::scan_photos_error(*absent).isEmpty());
    QVERIFY(source->select_rect(1, 1, 3, 3, QStringLiteral("new"), 0));
    auto outside = pictura::scan_photos_prepare(*source, true, -1);
    QVERIFY(!pictura::scan_photos_error(*outside).isEmpty());
    QCOMPARE(window_->documentCount(), 1);
}

void CropStraightenPhotosTest::stagingFailure()
{
    auto* source = makeScan();
    QVERIFY(source);
    const int history = source->history_count();
    auto result = pictura::scan_photos_prepare(*source, false, 1);
    QVERIFY(!pictura::scan_photos_error(*result).isEmpty());
    QCOMPARE(pictura::scan_photos_count(*result), 0u);
    QCOMPARE(source->history_count(), history);
    QCOMPARE(window_->documentCount(), 1);
}

void CropStraightenPhotosTest::memoryRefusal()
{
    auto* source = makeScan();
    QVERIFY(source);
    const int history = source->history_count();
    pictura::set_available_memory_for_test(0);
    const auto result = pictura::scan_photos_prepare(*source, false, -1);
    pictura::set_available_memory_for_test(-1);
    QVERIFY(!pictura::scan_photos_error(*result).isEmpty());
    QCOMPARE(pictura::scan_photos_count(*result), 0u);
    QCOMPARE(window_->documentCount(), 1);
    QCOMPARE(source->history_count(), history);
}

void CropStraightenPhotosTest::complexStackRefusedBeforeComposite()
{
    auto* source = makeScan();
    QVERIFY(source);
    const QString group = source->add_group_in(QString());
    QVERIFY(!group.isEmpty());
    QVERIFY(!source->add_group_in(group).isEmpty());
    const int history = source->history_count();
    pictura::set_available_memory_for_test(260LL * 1024 * 1024);
    const auto result = pictura::scan_photos_prepare(*source, false, -1);
    pictura::set_available_memory_for_test(-1);
    QVERIFY(pictura::scan_photos_error(*result).contains(QStringLiteral("flatten"), Qt::CaseInsensitive));
    QCOMPARE(pictura::scan_photos_count(*result), 0u);
    QCOMPARE(window_->documentCount(), 1);
    QCOMPARE(source->history_count(), history);
}

void CropStraightenPhotosTest::detectorMemoryRefusal()
{
    auto* source = makeScan();
    QVERIFY(source);
    const int history = source->history_count();
    pictura::set_available_memory_for_test(512LL * 1024 * 1024);
    const auto result = pictura::scan_photos_prepare(*source, false, -2);
    const auto retry = pictura::scan_photos_prepare(*source, false, -1);
    pictura::set_available_memory_for_test(-1);
    QVERIFY(!pictura::scan_photos_error(*result).isEmpty());
    QCOMPARE(pictura::scan_photos_count(*result), 0u);
    QVERIFY(pictura::scan_photos_error(*retry).isEmpty());
    QCOMPARE(pictura::scan_photos_count(*retry), 2u);
    QCOMPARE(source->history_count(), history);
    QCOMPARE(window_->documentCount(), 1);
}

void CropStraightenPhotosTest::outputMemoryRefusal()
{
    auto* source = makeScan();
    QVERIFY(source);
    const int history = source->history_count();
    pictura::set_available_memory_for_test(512LL * 1024 * 1024);
    const auto result = pictura::scan_photos_prepare(*source, false, -3);
    const auto retry = pictura::scan_photos_prepare(*source, false, -1);
    pictura::set_available_memory_for_test(-1);
    QVERIFY(!pictura::scan_photos_error(*result).isEmpty());
    QCOMPARE(pictura::scan_photos_count(*result), 0u);
    QVERIFY(pictura::scan_photos_error(*retry).isEmpty());
    QCOMPARE(pictura::scan_photos_count(*retry), 2u);
    QCOMPARE(source->history_count(), history);
    QCOMPARE(window_->documentCount(), 1);
}

PICTURA_QT_TEST_MAIN(CropStraightenPhotosTest)
#include "tst_crop_straighten_photos.moc"
