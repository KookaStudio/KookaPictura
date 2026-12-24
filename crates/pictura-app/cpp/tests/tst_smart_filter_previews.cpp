#include <QtTest/QtTest>

#include <QtCore/QCoreApplication>
#include <QtCore/QJsonArray>
#include <QtCore/QScopeGuard>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtGui/QAction>
#include <QtGui/QPaintEvent>
#include <QtGui/QRegion>
#include <QtWidgets/QApplication>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QToolButton>

#include <algorithm>

#include "api/document_bridge.h"
#include "api/filters_bridge.h"
#include "api/layers_bridge.h"
#include "command_ids.h"
#include "commands.h"
#include "filter_commands.h"
#include "filter_gallery_dialog.h"
#include "filter_preview_dialog.h"
#include "frame.h"
#include "image_view.h"
#include "session.h"

#include "qt_test_support.h"

// Filter Gallery and Shear previews of a Smart Object whose source is not
// decoded, or whose chain is too large to stage (#1003).
class SmartFilterPreviewsTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void galleryRefreshesAfterColdSource();
    void galleryMenuShowsBakedCropAndThumbnails();
    void galleryMenuUpdatesLargeProxy();
    void galleryReadyProxyAppliesOrderedStack();
    void galleryThumbnailsRetryAfterDisplaySettles();
    void galleryReeditRefusesBakedCrop();
    void galleryThumbnailsClearWhenSourceChanges();
    void shearRefreshesAfterColdSource();

private:
    // A new document whose active layer is an embedded Smart Object over a
    // visible background; returns its layer path.
    QString patternedSmartObject(const QString& file, int width = 64, int height = 0);
    bool applyGaussianBlur(double radius);
    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void SmartFilterPreviewsTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    window_->show();
    QCoreApplication::processEvents();
}

void SmartFilterPreviewsTest::cleanup()
{
    if (window_) {
        while (window_->activeDocumentIndex() >= 0) {
            window_->closeDocument(window_->activeDocumentIndex(), false);
        }
    }
}

QString SmartFilterPreviewsTest::patternedSmartObject(const QString& file, int width, int height)
{
    QImage pattern(width, height > 0 ? height : width, QImage::Format_RGB32);
    for (int y = 0; y < pattern.height(); ++y) {
        for (int x = 0; x < pattern.width(); ++x) {
            pattern.setPixelColor(x, y, ((x / 8 + y / 12) % 2 == 0)
                                           ? QColor(242, 167, 49) : QColor(17, 58, 146));
        }
    }
    if (!pattern.save(file) || !window_->openDocumentAtPath(file)) {
        return {};
    }
    auto* view = window_->activeView();
    view->select_rect(0, 0, pattern.width(), pattern.height(), QStringLiteral("new"), 0.0);
    const QString path = view->layer_via_copy(view->active_layer_path());
    view->deselect();
    if (path.isEmpty() || !view->convert_to_smart_object(path)) {
        return {};
    }
    view->set_active_layer(path);
    return path;
}

bool SmartFilterPreviewsTest::applyGaussianBlur(double radius)
{
    pictura::CommandParams params;
    params.values.insert(QStringLiteral("kind"), QStringLiteral("gaussian-blur"));
    params.values.insert(QStringLiteral("params"), QJsonArray{radius});
    return window_->registry()->executeRecorded(
        pictura::commandIdForPath(
            {QStringLiteral("Filter"), QStringLiteral("Blur"), QStringLiteral("Gaussian Blur")}),
        params);
}

void SmartFilterPreviewsTest::galleryRefreshesAfterColdSource()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = patternedSmartObject(dir.filePath(QStringLiteral("cold-gallery.png")));
    QVERIFY(!path.isEmpty());
    auto* view = window_->activeView();
    QVERIFY(applyGaussianBlur(2.0));
    const QImage original = view->image();
    const int history = view->history_index();
    const QString kind = QStringLiteral("colored-pencil-rgb");
    const QStringList kinds{kind};
    const QList<double> values{4, 8, 25, 1, 12, 34, 56};
    const QImage warm = pictura::filter_gallery_preview(
        *view, kinds, values, 0, 0, original.width(), original.height(), 1.0);
    QVERIFY(!warm.isNull());

    pictura::filter_smart_source_force_cold_for_test(*view, true);
    pictura::FilterGalleryDialog dialog(view);
    const QList<double> firstValues{4, 8, 25, 1, 200, 80, 20};
    dialog.setEffects({{kind, firstValues, true}});
    QVERIFY(pictura::filter_gallery_preview(*view, kinds, firstValues, 0, 0, original.width(),
                                            original.height(), 1.0).isNull());
    dialog.show();
    // Supersede the first stack while its worker may still be decoding.
    QTRY_VERIFY(pictura::filter_gallery_preview_busy(*view) || !dialog.previewImage().isNull());
    dialog.setEffects({{kind, values, true}});
    auto* thumb = dialog.findChild<QToolButton*>(QStringLiteral("galleryThumb:colored-pencil"));
    QVERIFY(thumb);
    QTRY_VERIFY(!thumb->icon().isNull());
    QTRY_COMPARE(dialog.previewImage().convertToFormat(QImage::Format_ARGB32),
                 warm.convertToFormat(QImage::Format_ARGB32));
    QCOMPARE(dialog.previewRegion(), QRect(0, 0, original.width(), original.height()));
    QVERIFY(dialog.previewStatus().isEmpty());
    dialog.reject();
    QVERIFY(!pictura::filter_gallery_preview_busy(*view));
    QCOMPARE(view->image(), original);
    QCOMPARE(view->history_index(), history);
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 1);
}

void SmartFilterPreviewsTest::galleryMenuShowsBakedCropAndThumbnails()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = patternedSmartObject(dir.filePath(QStringLiteral("gallery-large.png")),
                                              1600, 1200);
    QVERIFY(!path.isEmpty());
    auto* view = window_->activeView();
    QVERIFY(applyGaussianBlur(2.0));
    const int history = view->history_index();
    const int historyCount = view->history_count();
    QVERIFY(!view->canvas_display_image(2, 0, 0, 400, 300).isNull());
    QVERIFY(!pictura::filter_gallery_ready_display_crop(*view, 0, 0, 1600, 1200).isNull());
    const QImage seed = pictura::FilterGalleryDialog::thumbnailSample(
        pictura::filter_gallery_ready_display_crop(*view, 0, 40, 1600, 1120));
    QVERIFY(!seed.isNull());

    auto* gallery = window_->registry()->action(QString::fromLatin1(
        pictura::command_ids::FilterFilterGallery));
    QVERIFY(gallery && gallery->isEnabled());
    QTimer inspect;
    QTimer timeout;
    timeout.setSingleShot(true);
    bool setZoom = false;
    bool candidateIsNull = false;
    bool thumbnailsRendered = false;
    QImage baked;
    QImage edgesThumbnail;
    QString status;
    const auto findGallery = [this] {
        return window_->findChild<pictura::FilterGalleryDialog*>(QStringLiteral("filterGallery"));
    };
    connect(&timeout, &QTimer::timeout, &timeout, [&] {
        if (auto* dialog = findGallery()) {
            dialog->reject();
        }
    });
    connect(&inspect, &QTimer::timeout, &inspect, [&] {
        auto* dialog = findGallery();
        if (!dialog) {
            return;
        }
        auto* zoom = dialog->findChild<QComboBox*>(QStringLiteral("galleryZoom"));
        if (!zoom) {
            dialog->reject();
            return;
        }
        if (!setZoom) {
            zoom->setEditText(QStringLiteral("21.9%"));
            setZoom = QMetaObject::invokeMethod(zoom->lineEdit(), "editingFinished");
            return;
        }
        baked = dialog->bakedPreviewImage();
        candidateIsNull = dialog->previewImage().isNull();
        status = dialog->previewStatus();
        auto* pencil = dialog->findChild<QToolButton*>(QStringLiteral("galleryThumb:colored-pencil"));
        auto* edges = dialog->findChild<QToolButton*>(QStringLiteral("galleryThumb:find-edges"));
        thumbnailsRendered = pencil && edges && !pencil->icon().isNull() && !edges->icon().isNull();
        if (!baked.isNull() && thumbnailsRendered) {
            edgesThumbnail = edges->icon().pixmap(seed.size()).toImage()
                                 .convertToFormat(QImage::Format_RGBA8888);
            dialog->reject();
        }
    });
    inspect.start(20);
    timeout.start(10000);
    gallery->trigger();

    QVERIFY(setZoom);
    QVERIFY(candidateIsNull);
    QVERIFY(!baked.isNull());
    QVERIFY(baked.width() <= 512 && baked.height() <= 512);
    QCOMPARE(status, QCoreApplication::translate(
                         "PicturaUi", "Preview unavailable — showing the current image"));
    QVERIFY(thumbnailsRendered);
    QCOMPARE(edgesThumbnail.size(), seed.size());
    QVERIFY(edgesThumbnail != seed);
    QCOMPARE(view->history_index(), history);
    QCOMPARE(view->history_count(), historyCount);
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 1);
}

// Collects what a widget repaints while installed as its event filter.
class PaintedRegion : public QObject {
public:
    QRegion region;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::Paint) {
            region += static_cast<QPaintEvent*>(event)->region();
        }
        return QObject::eventFilter(watched, event);
    }
};

static bool openGalleryProxyFixture(pictura::PicturaMainWindow& window,
                                    const QString& file, const QSize& size)
{
    QImage pattern(size, QImage::Format_RGB32);
    for (int y = 0; y < size.height(); ++y) {
        auto* row = reinterpret_cast<QRgb*>(pattern.scanLine(y));
        for (int x = 0; x < size.width(); ++x) {
            row[x] = qRgb(x * 255 / size.width(), y * 255 / size.height(),
                          ((x / 32 + y / 32) % 2) * 255);
        }
    }
    if (!pattern.save(file) || !window.openDocumentAtPath(file)) {
        return false;
    }
    auto* view = window.activeView();
    return view->convert_to_smart_object(view->active_layer_path());
}

void SmartFilterPreviewsTest::galleryMenuUpdatesLargeProxy()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(openGalleryProxyFixture(*window_, dir.filePath(QStringLiteral("proxy-menu.png")),
                                   QSize(1600, 1200)));
    auto* view = window_->activeView();
    QVERIFY(applyGaussianBlur(2.0));
    const auto path = view->active_layer_path();
    const int history = view->history_index();
    const int historyCount = view->history_count();
    QVERIFY(!view->canvas_display_image(2, 0, 0, 400, 300).isNull());
    QTRY_VERIFY(!pictura::filter_gallery_ready_display_crop(*view, 0, 0, 1600, 1200).isNull());

    auto* action = window_->registry()->action(QString::fromLatin1(
        pictura::command_ids::FilterFilterGallery));
    QVERIFY(action && action->isEnabled());
    bool exercised = false;
    QTimer::singleShot(0, window_.get(), [&] {
        auto* dialog = window_->findChild<pictura::FilterGalleryDialog*>(
            QStringLiteral("filterGallery"));
        QVERIFY(dialog);
        const auto close = qScopeGuard([dialog] { dialog->reject(); });
        auto* zoom = dialog->findChild<QComboBox*>(QStringLiteral("galleryZoom"));
        auto* pane = dialog->findChild<QScrollArea*>(QStringLiteral("galleryPreview"));
        auto* cutout = dialog->findChild<QToolButton*>(QStringLiteral("galleryThumb:cutout"));
        QVERIFY(zoom && pane && cutout);
        const auto setZoom = [zoom](const QString& value) {
            zoom->setEditText(value);
            return QMetaObject::invokeMethod(zoom->lineEdit(), "editingFinished");
        };
        dialog->setEffects({{QStringLiteral("colored-pencil-rgb"), {4, 8, 25, 1, 255, 255, 255}, true}});
        QVERIFY(setZoom(QStringLiteral("21.9%")));
        const QString approximate = QCoreApplication::translate("PicturaUi", "Approximate preview");
        QTRY_COMPARE(dialog->previewStatus(), approximate);
        QTRY_VERIFY(!cutout->icon().isNull());
        const QRect sample = QRect(QPoint(), pane->viewport()->size()).adjusted(35, 40, -35, -50);
        QVERIFY(!sample.isEmpty());
        const auto painted = [pane, sample] {
            return pane->viewport()->grab(sample).toImage();
        };

        const QImage before = painted();
        QTest::mouseClick(cutout, Qt::LeftButton);
        QTRY_VERIFY(painted() != before);
        const QImage afterCutout = painted();
        const auto controls = dialog->findChildren<QDoubleSpinBox*>();
        const auto levels = std::find_if(controls.cbegin(), controls.cend(), [](auto* control) {
            return control->minimum() == 2.0 && control->maximum() == 8.0;
        });
        QVERIFY(levels != controls.cend());
        (*levels)->setValue(8.0);
        QTRY_VERIFY(painted() != afterCutout);
        const QImage fixedMip = dialog->previewImage();
        QVERIFY(!fixedMip.isNull());
        QVERIFY(fixedMip.width() <= 512 && fixedMip.height() <= 512);

        QVERIFY(setZoom(QStringLiteral("100%")));
        // Let the debounced zoom refresh run. Reusing the proxy emits no new-image signal.
        QTest::qWait(250);
        QCOMPARE(dialog->previewStatus(), approximate);
        QCOMPARE(dialog->previewImage(), fixedMip);
        QCOMPARE(dialog->previewRegion(), QRect(0, 0, 1600, 1200));
        auto* bar = pane->horizontalScrollBar();
        QVERIFY(bar->maximum() >= 96);
        bar->setValue(0);
        const QRect patch(112, 40, 40, 40);
        QVERIFY(pane->viewport()->rect().contains(patch));
        const QImage beforePan = pane->viewport()->grab(patch).toImage();
        // The status label keeps its place in the pane, so a pan has to repaint
        // it: scrolled pixels alone would carry a second copy along. A grab
        // repaints everything, so look at what the pan itself painted.
        QCoreApplication::processEvents(); // paint the jump to the left edge first
        PaintedRegion panned;
        pane->widget()->installEventFilter(&panned);
        bar->setValue(96);
        QTRY_VERIFY(panned.region.contains(pane->widget()->visibleRegion().boundingRect().center()));
        pane->widget()->removeEventFilter(&panned);
        // Check the retained pixels after a debounce interval. A cache hit emits no refresh signal.
        QTest::qWait(250);
        QCOMPARE(pane->viewport()->grab(patch.translated(-96, 0)).toImage(), beforePan);
        QCOMPARE(dialog->previewImage(), fixedMip);
        QVERIFY(dialog->bakedPreviewImage().isNull());
        exercised = true;
    });
    action->trigger();

    QVERIFY(exercised);
    QCOMPARE(view->history_index(), history);
    QCOMPARE(view->history_count(), historyCount);
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 1);
}

void SmartFilterPreviewsTest::galleryReadyProxyAppliesOrderedStack()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(openGalleryProxyFixture(*window_, dir.filePath(QStringLiteral("proxy-order.png")),
                                   QSize(1600, 1200)));
    auto* view = window_->activeView();
    QVERIFY(!view->canvas_display_image(2, 0, 0, 400, 300).isNull());
    QTRY_VERIFY(!pictura::filter_gallery_ready_display_crop(*view, 0, 0, 1600, 1200).isNull());
    const auto render = [view](const QStringList& kinds, const QList<double>& values) {
        // Below a quarter scale the exact render is refused whatever the host's
        // memory allows, so the ready pixels always answer.
        if (!pictura::filter_gallery_preview_start(*view, kinds, values, 0, 0, 1600, 1200, 0.24)) {
            return QImage();
        }
        QImage image;
        const bool done = QTest::qWaitFor([&] {
            image = pictura::filter_gallery_preview_poll(*view);
            return !pictura::filter_gallery_preview_busy(*view);
        }, 10000);
        return done && pictura::filter_gallery_preview_approximate(*view) ? image : QImage();
    };
    const QString cutout = QStringLiteral("cutout");
    const QString edges = QStringLiteral("find-edges");
    const QList<double> values{4, 4, 2};
    const QImage ab = render({cutout, edges}, values);
    const QImage ba = render({edges, cutout}, values);
    const QImage onlyCutout = render({cutout}, values);
    QVERIFY(!ab.isNull() && !ba.isNull() && !onlyCutout.isNull());
    QCOMPARE(ab.size(), QSize(400, 300));
    QVERIFY(ab != ba);
    QVERIFY(ab != onlyCutout);
}

void SmartFilterPreviewsTest::galleryThumbnailsRetryAfterDisplaySettles()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString file = dir.filePath(QStringLiteral("gallery-delayed.png"));
    QImage image(1600, 1200, QImage::Format_RGB32);
    image.fill(Qt::darkCyan);
    QVERIFY(image.save(file));

    // No canvas client has requested the detached view's display tiles yet.
    pictura::PictureView view;
    QVERIFY(view.open_as_smart_object(file));
    pictura::filter_smart_source_force_cold_for_test(view, true);
    QVERIFY(pictura::filter_gallery_ready_display_crop(view, 0, 0, 1600, 1200).isNull());
    pictura::FilterGalleryDialog dialog(&view);
    dialog.show();
    auto* zoom = dialog.findChild<QComboBox*>(QStringLiteral("galleryZoom"));
    QVERIFY(zoom);
    zoom->setEditText(QStringLiteral("21.9%"));
    QVERIFY(QMetaObject::invokeMethod(zoom->lineEdit(), "editingFinished"));
    auto* thumb = dialog.findChild<QToolButton*>(QStringLiteral("galleryThumb:colored-pencil"));
    QVERIFY(thumb);
    QTRY_COMPARE(dialog.previewStatus(),
                 QCoreApplication::translate("PicturaUi", "Preview unavailable"));
    QVERIFY(thumb->icon().isNull());
    QVERIFY(dialog.previewImage().isNull());

    // Feed the ordinary display read and its settlement notification
    // separately so this test does not depend on worker timing.
    QVERIFY(!view.canvas_display_image(2, 0, 0, 400, 300).isNull());
    QVERIFY(!pictura::filter_gallery_ready_display_crop(view, 0, 0, 1600, 1200).isNull());
    QVERIFY(QMetaObject::invokeMethod(&view, "pyramid_settled"));
    QTRY_VERIFY(!thumb->icon().isNull());
    QTRY_COMPARE(dialog.previewStatus(),
                 QCoreApplication::translate("PicturaUi", "Approximate preview"));
    QVERIFY(!dialog.previewImage().isNull());
    QVERIFY(dialog.bakedPreviewImage().isNull());
}

void SmartFilterPreviewsTest::galleryReeditRefusesBakedCrop()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = patternedSmartObject(dir.filePath(QStringLiteral("gallery-large-edit.png")),
                                              1600, 1200);
    QVERIFY(!path.isEmpty());
    auto* view = window_->activeView();
    const QString kind = QStringLiteral("colored-pencil-rgb");
    const QList<double> values{4, 8, 25, 1, 12, 34, 56};
    QVERIFY(pictura::apply_filter_stack(*view, QStringList{kind}, values));
    QVERIFY(applyGaussianBlur(5.0));
    const int history = view->history_index();
    QVERIFY(!view->canvas_display_image(2, 0, 0, 400, 300).isNull());
    QVERIFY(!pictura::filter_gallery_ready_display_crop(*view, 0, 0, 1600, 1200).isNull());
    QVERIFY(pictura::smart_filter_edit_begin(*view, path, 0));
    {
        pictura::FilterGalleryDialog dialog(view);
        dialog.setEffects({{kind, values, true}});
        dialog.show();
        auto* zoom = dialog.findChild<QComboBox*>(QStringLiteral("galleryZoom"));
        QVERIFY(zoom);
        zoom->setEditText(QStringLiteral("21.9%"));
        QVERIFY(QMetaObject::invokeMethod(zoom->lineEdit(), "editingFinished"));
        auto* thumb = dialog.findChild<QToolButton*>(QStringLiteral("galleryThumb:colored-pencil"));
        QVERIFY(thumb);
        QTRY_COMPARE(dialog.previewStatus(),
                     QCoreApplication::translate("PicturaUi", "Preview unavailable"));
        QVERIFY(dialog.previewImage().isNull());
        QVERIFY(dialog.bakedPreviewImage().isNull());
        QVERIFY(thumb->icon().isNull());
        dialog.reject();
    }
    pictura::smart_filter_edit_end(*view);
    QCOMPARE(view->history_index(), history);
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 2);
}

void SmartFilterPreviewsTest::galleryThumbnailsClearWhenSourceChanges()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString first = dir.filePath(QStringLiteral("source-red.png"));
    const QString second = dir.filePath(QStringLiteral("source-blue.png"));
    QImage image(80, 56, QImage::Format_RGB32);
    image.fill(Qt::red);
    QVERIFY(image.save(first));
    image.fill(Qt::blue);
    QVERIFY(image.save(second));

    pictura::PictureView view;
    QVERIFY(view.new_document(80, 56, QStringLiteral("rgb"), 8, QStringLiteral("white")));
    pictura::FilterGalleryDialog dialog(&view);
    auto* thumb = dialog.findChild<QToolButton*>(QStringLiteral("galleryThumb:diffuse"));
    QVERIFY(thumb);
    QVERIFY(thumb->icon().isNull());
    QVERIFY(view.open_image(first));
    QTRY_VERIFY(!thumb->icon().isNull());
    QCOMPARE(thumb->icon().pixmap(80, 56).toImage().pixelColor(20, 20), QColor(Qt::red));

    QVERIFY(view.open_image(second));
    QVERIFY(thumb->icon().isNull());
    QTRY_VERIFY(!thumb->icon().isNull());
    QCOMPARE(thumb->icon().pixmap(80, 56).toImage().pixelColor(20, 20), QColor(Qt::blue));
}

void SmartFilterPreviewsTest::shearRefreshesAfterColdSource()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = patternedSmartObject(dir.filePath(QStringLiteral("cold-shear.png")));
    QVERIFY(!path.isEmpty());
    auto* view = window_->activeView();
    QVERIFY(applyGaussianBlur(2.0));
    const QImage original = view->image();
    const int history = view->history_index();
    const QString kind = QStringLiteral("shear");
    const auto* spec = pictura::filterCommandForKind(kind);
    QVERIFY(spec);
    auto* canvas = window_->imageView();
    QVERIFY(canvas);
    pictura::FilterPreviewView previewView;
    previewView.canvas = canvas;
    pictura::FilterPreviewDialog dialog(view, *spec, previewView);
    auto* pane = dialog.findChild<QLabel*>(QStringLiteral("filterThumbnail"));
    QVERIFY(pane);
    QList<double> values = dialog.values();
    values[2] = 0.5;
    values[4] = -0.5;
    const QImage warm = pictura::filter_proxy_composite(*view, kind, values, 320);
    QVERIFY(!warm.isNull());
    QList<double> initial = values;
    initial[2] = -0.5;
    initial[4] = 0.5;
    pictura::filter_smart_source_force_cold_for_test(*view, true);
    dialog.applyInitial(initial);
    QVERIFY(pane->pixmap().isNull());
    QVERIFY(!canvas->filterPreviewShownForTest());
    QVERIFY(pictura::filter_gallery_preview_busy(*view));
    dialog.applyInitial(values);
    dialog.show();
    QTRY_VERIFY(!pane->pixmap().isNull());
    QTRY_VERIFY(canvas->filterPreviewShownForTest());
    QTRY_VERIFY(!pictura::filter_gallery_preview_busy(*view));
    const auto shown = pane->pixmap().toImage();
    QCOMPARE(shown.convertToFormat(QImage::Format_ARGB32),
             warm.scaled(shown.size(), Qt::KeepAspectRatio, Qt::SmoothTransformation)
                 .convertToFormat(QImage::Format_ARGB32));
    dialog.reject();
    QVERIFY(!canvas->filterPreviewShownForTest());
    QCOMPARE(view->image(), original);
    QCOMPARE(view->history_index(), history);
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 1);
}

PICTURA_QT_TEST_MAIN(SmartFilterPreviewsTest)
#include "tst_smart_filter_previews.moc"
