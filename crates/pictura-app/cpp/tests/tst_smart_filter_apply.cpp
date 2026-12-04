#include <QtTest/QtTest>

#include <QtCore/QCoreApplication>
#include <QtCore/QJsonArray>
#include <QtCore/QScopeGuard>
#include <QtCore/QTimer>
#include <QtGui/QAction>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QTreeView>

#include <algorithm>
#include <functional>

#include "adjustment_dialog.h"
#include "command_ids.h"
#include "commands.h"
#include "filter_commands.h"
#include "filter_preview_dialog.h"
#include "filter_gallery_dialog.h"
#include "panels/color_panel.h"
#include <QtCore/QTemporaryDir>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QToolButton>
#include "frame.h"
#include "image_view.h"
#include "panels/layers_panel.h"
#include "variations_dialog.h"
#include "session.h"
#include "preferences.h"
#include "api/document_bridge.h"
#include "api/layers_bridge.h"
#include "api/filters_bridge.h"

#include "qt_test_support.h"

// Filters on a Smart Object become Smart Filters (#984): the Filter menu, the
// Filter Gallery, and the dialog preview append to the object's chain instead
// of filtering its proxy.
class SmartFilterApplyTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void filterMenuAppendsSmartFilter();
    void selectionBecomesFilterMask();
    void filterGalleryAddsOneEntry();
    void galleryPreviewMatchesCommitWithExistingChain();
    void galleryReeditPreviewOmitsLaterFilters();
    void shearPaneMatchesCommitWithExistingChain();
    void shearCanvasReplacesOriginalTransparency();
    void smartPreviewBudgetFallback();
    void galleryRefreshesAfterColdSource();
    void galleryMenuShowsBakedCropAndThumbnails();
    void galleryMenuUpdatesLargeProxy();
    void galleryReadyProxyAppliesOrderedStack();
    void galleryThumbnailsRetryAfterDisplaySettles();
    void galleryReeditRefusesBakedCrop();
    void galleryThumbnailsClearWhenSourceChanges();
    void shearRefreshesAfterColdSource();
    void excludedFiltersDisabledOnSmartObject();
    void previewCancelRestoresSmartObject();
    void undoRemovesSmartFilter();
    void adjustmentsDisabledOnSmartObject();
    void editSmartFilterEnabledForGenericEntry();
    void filterRowsShowNewestFirst();
    void doubleClickReopensTheFilterDialog();
    void dragReordersSmartFilters();
    void coloredPencilBackgroundRoundTrip();
    void coloredPencilMixedGalleryRoundTrip();
    void coloredPencilEditRetainsColor();
    void shadowHighlightAppendsSmartFilter();
    void shadowHighlightEnabledOnSmartObject();
    void doubleClickReopensShadowHighlightDialog();
    void variationAppendsSmartFilter();
    void variationEnabledOnSmartObject();
    void variationPreviewCancelRestoresSmartObject();
    void doubleClickReopensVariationDialog();

private:
    // A new document whose active layer is an embedded Smart Object; returns
    // its layer path.
    QString smartObject(const QString& name);
    QString patternedSmartObject(const QString& file, int width = 64, int height = 0);
    bool applyGaussianBlur(double radius);
    // Image > Adjustments > Shadows/Highlights with `shadows` %, as its
    // dialog's OK commits it.
    bool applyShadowHighlight(double shadows);
    // Run `trigger`, OK-ing the Shadows/Highlights dialog it opens after
    // `onDialog` sees it; true when the dialog appeared.
    bool runShadowHighlightDialog(const std::function<void()>& trigger,
                                  const std::function<void(pictura::AdjustmentDialog&)>& onDialog);
    // Run `trigger`, OK-ing the Variations dialog it opens after `onDialog`
    // sees it; true when the dialog appeared.
    bool runVariationDialog(const std::function<void()>& trigger,
                            const std::function<void(pictura::VariationsDialog&)>& onDialog);
    bool applyVariation();
    bool applyEmboss();
    pictura::LayersPanel* panelOn(pictura::PictureView* view, const QString& path);
    QAction* action(const QStringList& path);
    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void SmartFilterApplyTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    window_->show();
    QCoreApplication::processEvents();
}

void SmartFilterApplyTest::cleanup()
{
    if (window_) {
        while (window_->activeDocumentIndex() >= 0) {
            window_->closeDocument(window_->activeDocumentIndex(), false);
        }
    }
}

QString SmartFilterApplyTest::smartObject(const QString& name)
{
    if (!window_->newDocument(name, 16, 16, QStringLiteral("rgb"), 8, QStringLiteral("white"))) {
        return {};
    }
    pictura::PictureView* view = window_->activeView();
    const QString path = view->add_solid_fill(0xff808080u);
    if (!view->rasterize_fill_content(path) || !view->convert_to_smart_object(path)) {
        return {};
    }
    view->set_active_layer(path);
    return path;
}

QString SmartFilterApplyTest::patternedSmartObject(const QString& file, int width, int height)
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

bool SmartFilterApplyTest::applyGaussianBlur(double radius)
{
    pictura::CommandParams params;
    params.values.insert(QStringLiteral("kind"), QStringLiteral("gaussian-blur"));
    params.values.insert(QStringLiteral("params"), QJsonArray{radius});
    return window_->registry()->executeRecorded(
        pictura::commandIdForPath(
            {QStringLiteral("Filter"), QStringLiteral("Blur"), QStringLiteral("Gaussian Blur")}),
        params);
}

bool SmartFilterApplyTest::applyEmboss()
{
    pictura::CommandParams params;
    params.values.insert(QStringLiteral("kind"), QStringLiteral("emboss"));
    params.values.insert(QStringLiteral("params"), QJsonArray{});
    return window_->registry()->executeRecorded(
        pictura::commandIdForPath(
            {QStringLiteral("Filter"), QStringLiteral("Stylize"), QStringLiteral("Emboss")}),
        params);
}

pictura::LayersPanel* SmartFilterApplyTest::panelOn(pictura::PictureView* view, const QString& path)
{
    auto* panel = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    if (!panel) {
        return nullptr;
    }
    panel->setView(view);
    panel->refresh();
    QCoreApplication::processEvents();
    panel->expandForTest(path);
    panel->expandForTest(path + QStringLiteral("/@sf"));
    QCoreApplication::processEvents();
    return panel;
}

QAction* SmartFilterApplyTest::action(const QStringList& path)
{
    return window_->registry()->action(pictura::commandIdForPath(path));
}

void SmartFilterApplyTest::filterMenuAppendsSmartFilter()
{
    const QString path = smartObject(QStringLiteral("Append"));
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    QVERIFY(applyGaussianBlur(2.0));
    QVERIFY(applyGaussianBlur(3.0));
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 2);
    QCOMPARE(pictura::layer_smart_filter_name(*view, path, 0), QStringLiteral("Gaussian Blur"));
    QCOMPARE(pictura::layer_smart_filter_name(*view, path, 1), QStringLiteral("Gaussian Blur"));
    QVERIFY(!pictura::layer_has_smart_filter_mask(*view, path));
}

void SmartFilterApplyTest::selectionBecomesFilterMask()
{
    const QString path = smartObject(QStringLiteral("Mask"));
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    view->select_rect(0, 0, 8, 16, QStringLiteral("new"), 0.0);
    QVERIFY(applyGaussianBlur(2.0));
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 1);
    QVERIFY(pictura::layer_has_smart_filter_mask(*view, path));
}

void SmartFilterApplyTest::filterGalleryAddsOneEntry()
{
    const QString path = smartObject(QStringLiteral("Gallery"));
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    const QStringList kinds{QStringLiteral("gaussian-blur"), QStringLiteral("gaussian-blur")};
    QVERIFY(pictura::apply_filter_stack(*view, kinds, QList<double>{1.0, 2.0}));
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 1);
    QCOMPARE(pictura::layer_smart_filter_name(*view, path, 0), QStringLiteral("Filter Gallery"));
}

void SmartFilterApplyTest::galleryPreviewMatchesCommitWithExistingChain()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = patternedSmartObject(dir.filePath(QStringLiteral("gallery.png")));
    QVERIFY(!path.isEmpty());
    auto* view = window_->activeView();
    const QImage original = view->image();
    QVERIFY(applyGaussianBlur(2.0));
    const QImage before = view->image();
    QVERIFY(before != original);
    const int history = view->history_index();
    const QStringList kinds{QStringLiteral("colored-pencil-rgb")};
    const QList<double> values{4, 8, 25, 1, 12, 34, 56};
    const QImage preview = pictura::filter_gallery_preview(
        *view, kinds, values, 0, 0, before.width(), before.height(), 1.0);
    QVERIFY(!preview.isNull());
    QCOMPARE(view->image(), before);
    QCOMPARE(view->history_index(), history);
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 1);

    QVERIFY(pictura::apply_filter_stack(*view, kinds, values));
    const QImage committed = view->image();
    QVERIFY(committed != before);
    QCOMPARE(preview.convertToFormat(QImage::Format_ARGB32),
             committed.convertToFormat(QImage::Format_ARGB32));
}

void SmartFilterApplyTest::galleryReeditPreviewOmitsLaterFilters()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = patternedSmartObject(dir.filePath(QStringLiteral("gallery-edit.png")));
    QVERIFY(!path.isEmpty());
    auto* view = window_->activeView();
    const QStringList kinds{QStringLiteral("colored-pencil-rgb")};
    const QList<double> values{4, 8, 25, 1, 12, 34, 56};
    QVERIFY(applyGaussianBlur(2.0));
    QVERIFY(pictura::apply_filter_stack(*view, kinds, values));
    const QImage throughEdited = view->image();
    QVERIFY(applyGaussianBlur(5.0));
    const QImage complete = view->image();
    QVERIFY(complete != throughEdited);
    const int history = view->history_index();
    QVERIFY(pictura::smart_filter_edit_begin(*view, path, 1));
    const QImage preview = pictura::filter_gallery_preview(
        *view, kinds, values, 0, 0, complete.width(), complete.height(), 1.0);
    pictura::smart_filter_edit_end(*view);
    QVERIFY(!preview.isNull());
    QCOMPARE(preview.convertToFormat(QImage::Format_ARGB32),
             throughEdited.convertToFormat(QImage::Format_ARGB32));
    QCOMPARE(view->image(), complete);
    QCOMPARE(view->history_index(), history);
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 3);
}

void SmartFilterApplyTest::shearPaneMatchesCommitWithExistingChain()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = patternedSmartObject(dir.filePath(QStringLiteral("shear.png")));
    QVERIFY(!path.isEmpty());
    auto* view = window_->activeView();
    QVERIFY(applyGaussianBlur(2.0));
    const QImage before = view->image();
    const int history = view->history_index();
    const QString kind = QStringLiteral("shear");
    const auto* spec = pictura::filterCommandForKind(kind);
    QVERIFY(spec);
    pictura::FilterPreviewDialog dialog(view, *spec);
    QList<double> values = dialog.values();
    values[2] = -0.5;
    values[4] = 0.5;
    dialog.applyInitial(values);
    auto* pane = dialog.findChild<QLabel*>(QStringLiteral("filterThumbnail"));
    QVERIFY(pane);
    const QImage preview = pane->pixmap().toImage();
    QVERIFY(!preview.isNull());
    dialog.reject();
    QCOMPARE(view->image(), before);
    QCOMPARE(view->history_index(), history);
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 1);
    QVERIFY(pictura::apply_filter_params(*view, kind, values));
    const QImage committed = view->image();
    QVERIFY(committed != before);
    QCOMPARE(preview.convertToFormat(QImage::Format_ARGB32),
             committed.scaled(preview.size(), Qt::KeepAspectRatio, Qt::SmoothTransformation)
                 .convertToFormat(QImage::Format_ARGB32));
}

void SmartFilterApplyTest::shearCanvasReplacesOriginalTransparency()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString file = dir.filePath(QStringLiteral("transparent-shear.png"));
    QImage pattern(64, 64, QImage::Format_ARGB32);
    pattern.fill(Qt::transparent);
    for (int y = 0; y < 64; ++y) {
        for (int x = 0; x < 20; ++x) {
            pattern.setPixelColor(x, y, QColor(225, 85, 23));
        }
    }
    QVERIFY(pattern.save(file) && window_->openDocumentAtPath(file));
    auto* view = window_->activeView();
    const int original = view->active_layer_path().toInt();
    view->select_rect(0, 0, 64, 64, QStringLiteral("new"), 0.0);
    const QString path = view->layer_via_copy(view->active_layer_path());
    QVERIFY(!path.isEmpty());
    view->deselect();
    QVERIFY(view->convert_to_smart_object(path));
    view->set_layer_visible(original, false);
    view->set_active_layer(path);
    QVERIFY(applyGaussianBlur(2.0));

    auto* canvas = window_->imageView();
    QVERIFY(canvas);
    canvas->setZoom(1.0, QPointF(canvas->width() / 2.0, canvas->height() / 2.0));
    const QImage originalComposite = view->image();
    const QImage originalCanvas = canvas->grab().toImage();
    const QString kind = QStringLiteral("shear");
    const auto* spec = pictura::filterCommandForKind(kind);
    QVERIFY(spec);
    pictura::FilterPreviewView previewView;
    previewView.canvas = canvas;
    pictura::FilterPreviewDialog dialog(view, *spec, previewView);
    QList<double> values = dialog.values();
    values[2] = 0.5;
    values[4] = 0.5;
    dialog.applyInitial(values);
    dialog.show();
    QTRY_VERIFY(canvas->filterPreviewShownForTest());
    const QImage previewCanvas = canvas->grab().toImage();
    QCOMPARE(view->image(), originalComposite);
    dialog.reject();
    QVERIFY(!canvas->filterPreviewShownForTest());
    QVERIFY(pictura::apply_filter_params(*view, kind, values));
    const QImage committedComposite = view->image();
    const QImage committedCanvas = canvas->grab().toImage();
    const auto at = [](const QImage& image, const QPointF& point) {
        return image.pixelColor((point * image.devicePixelRatio()).toPoint());
    };
    const QPoint source(10, 32);
    QVERIFY(originalComposite.pixelColor(source).alpha() > 200);
    QVERIFY(committedComposite.pixelColor(source).alpha() < 8);
    const QPointF sample = canvas->imageToWidget(QPointF(source) + QPointF(0.5, 0.5));
    QVERIFY(canvas->rect().contains(sample.toPoint()));
    QVERIFY(at(originalCanvas, sample) != at(committedCanvas, sample));
    QCOMPARE(at(previewCanvas, sample), at(committedCanvas, sample));
}

void SmartFilterApplyTest::smartPreviewBudgetFallback()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    // A 320 px whole-picture proxy cannot sample this source within its
    // input-area cap, even with the original Smart Filter already rendered.
    const QString path = patternedSmartObject(dir.filePath(QStringLiteral("budget.png")), 1344);
    QVERIFY(!path.isEmpty());
    auto* view = window_->activeView();
    QVERIFY(applyGaussianBlur(2.0));
    const QImage before = view->image();
    const int history = view->history_index();
    const auto* spec = pictura::filterCommandForKind(QStringLiteral("shear"));
    QVERIFY(spec);
    pictura::FilterPreviewDialog dialog(view, *spec);
    auto* pane = dialog.findChild<QLabel*>(QStringLiteral("filterThumbnail"));
    QVERIFY(pane);
    QList<double> values = dialog.values();
    values[2] = -0.5;
    values[4] = 0.5;
    dialog.applyInitial(values);
    QVERIFY(pane->pixmap().isNull());
    QCOMPARE(pane->text(), QCoreApplication::translate("PicturaUi", "Preview unavailable"));
    dialog.reject();
    QCOMPARE(view->image(), before);
    QCOMPARE(view->history_index(), history);
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 1);
}

void SmartFilterApplyTest::galleryRefreshesAfterColdSource()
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

    pictura::filter_smart_preview_force_cold(*view, true);
    pictura::FilterGalleryDialog dialog(view);
    const QList<double> firstValues{4, 8, 25, 1, 200, 80, 20};
    dialog.setEffects({{kind, firstValues, true}});
    const QImage starting = pictura::filter_gallery_preview_with_source(
        *view, kinds, firstValues, 0, 0, original.width(), original.height(), 1.0);
    QVERIFY(starting.isNull());
    QVERIFY(pictura::filter_smart_preview_pending(*view));
    dialog.setEffects({{kind, values, true}});
    dialog.show();
    auto* thumb = dialog.findChild<QToolButton*>(QStringLiteral("galleryThumb:colored-pencil"));
    QVERIFY(thumb);
    QTRY_VERIFY(!thumb->icon().isNull());
    QTRY_VERIFY(!dialog.previewImage().isNull());
    QCOMPARE(dialog.previewRegion(), QRect(0, 0, original.width(), original.height()));
    QCOMPARE(dialog.previewImage().convertToFormat(QImage::Format_ARGB32),
             warm.convertToFormat(QImage::Format_ARGB32));
    dialog.reject();
    QVERIFY(!pictura::filter_smart_preview_pending(*view));
    QCOMPARE(view->image(), original);
    QCOMPARE(view->history_index(), history);
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 1);
}

void SmartFilterApplyTest::galleryMenuShowsBakedCropAndThumbnails()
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

void SmartFilterApplyTest::galleryMenuUpdatesLargeProxy()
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
        bar->setValue(96);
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

void SmartFilterApplyTest::galleryReadyProxyAppliesOrderedStack()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(openGalleryProxyFixture(*window_, dir.filePath(QStringLiteral("proxy-order.png")),
                                   QSize(320, 240)));
    auto* view = window_->activeView();
    QVERIFY(!view->canvas_display_image(0, 0, 0, 320, 240).isNull());
    QTRY_VERIFY(!pictura::filter_gallery_ready_display_crop(*view, 0, 0, 320, 240).isNull());
    const QString cutout = QStringLiteral("cutout");
    const QString edges = QStringLiteral("find-edges");
    const QList<double> values{4, 4, 2};
    const QImage ab = pictura::filter_gallery_preview_ready(*view, {cutout, edges}, values);
    const QImage ba = pictura::filter_gallery_preview_ready(*view, {edges, cutout}, values);
    const QImage onlyCutout = pictura::filter_gallery_preview_ready(*view, {cutout}, values);
    QVERIFY(!ab.isNull() && !ba.isNull() && !onlyCutout.isNull());
    QCOMPARE(ab.size(), QSize(320, 240));
    QVERIFY(ab != ba);
    QVERIFY(ab != onlyCutout);
}

void SmartFilterApplyTest::galleryThumbnailsRetryAfterDisplaySettles()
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
    pictura::filter_smart_preview_force_cold(view, true);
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
    QVERIFY(!pictura::filter_smart_preview_pending(view));
}

void SmartFilterApplyTest::galleryReeditRefusesBakedCrop()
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

void SmartFilterApplyTest::galleryThumbnailsClearWhenSourceChanges()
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

void SmartFilterApplyTest::shearRefreshesAfterColdSource()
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
    pictura::filter_smart_preview_force_cold(*view, true);
    dialog.applyInitial(initial);
    QVERIFY(pane->pixmap().isNull());
    QVERIFY(!canvas->filterPreviewShownForTest());
    QVERIFY(pictura::filter_smart_preview_pending(*view));
    dialog.applyInitial(values);
    dialog.show();
    QTRY_VERIFY(!pane->pixmap().isNull());
    QTRY_VERIFY(canvas->filterPreviewShownForTest());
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

void SmartFilterApplyTest::excludedFiltersDisabledOnSmartObject()
{
    QVERIFY(!smartObject(QStringLiteral("Excluded")).isEmpty());
    window_->registry()->refresh();
    for (const char* kind : {"liquify", "vanishing-point", "lens-blur", "displace"}) {
        const pictura::FilterCommandSpec* spec =
            pictura::filterCommandForKind(QString::fromLatin1(kind));
        QVERIFY2(spec, kind);
        QAction* entry = action(spec->path);
        QVERIFY2(entry && !entry->isEnabled(), kind);
    }
    QAction* blur =
        action({QStringLiteral("Filter"), QStringLiteral("Blur"), QStringLiteral("Gaussian Blur")});
    QVERIFY(blur && blur->isEnabled());
    // Adaptive Wide Angle keeps its constraints in the step (#891).
    const pictura::FilterCommandSpec* awa =
        pictura::filterCommandForKind(QStringLiteral("adaptive-wide-angle"));
    QVERIFY(awa);
    QAction* awaEntry = action(awa->path);
    QVERIFY(awaEntry && awaEntry->isEnabled());
}

void SmartFilterApplyTest::previewCancelRestoresSmartObject()
{
    const QString path = smartObject(QStringLiteral("Preview"));
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    QVERIFY(pictura::filter_preview(*view, QStringLiteral("gaussian-blur"), {4.0}));
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 1);
    QVERIFY(pictura::filter_preview_cancel(*view));
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 0);
}

void SmartFilterApplyTest::undoRemovesSmartFilter()
{
    const QString path = smartObject(QStringLiteral("Undo"));
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    QVERIFY(applyGaussianBlur(2.0));
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 1);
    QVERIFY(view->undo());
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 0);
}

void SmartFilterApplyTest::adjustmentsDisabledOnSmartObject()
{
    QVERIFY(!smartObject(QStringLiteral("Adjust")).isEmpty());
    pictura::PictureView* view = window_->activeView();
    const QStringList invert{QStringLiteral("Image"), QStringLiteral("Adjustments"),
                             QStringLiteral("Invert")};
    const QStringList variations{QStringLiteral("Image"), QStringLiteral("Adjustments"),
                                 QStringLiteral("Variations")};
    QVERIFY(pictura::filter_target_smart(*view));
    window_->registry()->refresh();
    QVERIFY(action(invert) && !action(invert)->isEnabled());
    QVERIFY(action(variations) && action(variations)->isEnabled());

    // The Background is a raster layer, where the adjustments apply again.
    view->set_active_layer(QStringLiteral("0"));
    QVERIFY(!pictura::filter_target_smart(*view));
    window_->registry()->refresh();
    QVERIFY(action(invert)->isEnabled());
    QVERIFY(action(variations) && action(variations)->isEnabled());
}

void SmartFilterApplyTest::editSmartFilterEnabledForGenericEntry()
{
    const QString path = smartObject(QStringLiteral("Edit"));
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    QVERIFY(applyGaussianBlur(2.0));
    QVERIFY(pictura::apply_filter_stack(*view, {QStringLiteral("gaussian-blur")}, {1.0}));
    QCOMPARE(pictura::layer_smart_filter_edit_kind(*view, path, 0), 3);
    QCOMPARE(pictura::layer_smart_filter_edit_kind(*view, path, 1), 4);
    QCOMPARE(pictura::layer_smart_filter_kinds(*view, path, 0),
             QStringList{QStringLiteral("gaussian-blur")});
    QCOMPARE(pictura::layer_smart_filter_params(*view, path, 0), QList<double>{2.0});
}

void SmartFilterApplyTest::filterRowsShowNewestFirst()
{
    const QString path = smartObject(QStringLiteral("Order"));
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    QVERIFY(applyGaussianBlur(2.0));
    QVERIFY(applyEmboss());
    pictura::LayersPanel* panel = panelOn(view, path);
    QVERIFY(panel);
    auto* tree = panel->findChild<QTreeView*>();
    QVERIFY(tree && tree->model());
    QAbstractItemModel* model = tree->model();
    std::function<QModelIndex(const QModelIndex&)> findGroup =
        [&](const QModelIndex& parent) -> QModelIndex {
        for (int r = 0; r < model->rowCount(parent); ++r) {
            const QModelIndex index = model->index(r, 0, parent);
            if (index.data(Qt::DisplayRole).toString() == QStringLiteral("Smart Filters")) {
                return index;
            }
            const QModelIndex found = findGroup(index);
            if (found.isValid()) {
                return found;
            }
        }
        return {};
    };
    const QModelIndex group = findGroup(QModelIndex());
    QVERIFY(group.isValid());
    QCOMPARE(model->rowCount(group), 2);
    QCOMPARE(model->index(0, 0, group).data(Qt::DisplayRole).toString(), QStringLiteral("Emboss"));
    QCOMPARE(model->index(1, 0, group).data(Qt::DisplayRole).toString(),
             QStringLiteral("Gaussian Blur"));
}

void SmartFilterApplyTest::doubleClickReopensTheFilterDialog()
{
    const QString path = smartObject(QStringLiteral("DoubleClick"));
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    QVERIFY(applyGaussianBlur(2.0));
    QVERIFY(applyEmboss());
    pictura::LayersPanel* panel = panelOn(view, path);
    QVERIFY(panel);

    // Gaussian Blur is under Emboss, so the stacked-filters notice comes
    // first; tick Don't show again, then OK the prefilled dialog.
    bool noticed = false;
    bool opened = false;
    QTimer poll;
    poll.setInterval(20);
    connect(&poll, &QTimer::timeout, [&] {
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            if (!widget->isVisible()) {
                continue;
            }
            if (auto* box = qobject_cast<QMessageBox*>(widget);
                box && box->objectName() == QStringLiteral("smartFilterEditNotice")) {
                noticed = true;
                box->checkBox()->setChecked(true);
                box->accept();
            } else if (auto* dialog = qobject_cast<pictura::FilterPreviewDialog*>(widget)) {
                opened = true;
                dialog->accept();
            }
        }
    });
    poll.start();
    QVERIFY(panel->doubleClickRowCenterForTest(path + QStringLiteral("/@sf/0")));
    poll.stop();
    QVERIFY2(noticed, "the stacked-filters notice was shown");
    QVERIFY2(opened, "the filter's dialog reopened");
    QVERIFY(!pictura::loadPreferences().showSmartFilterEditMessage);
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 2);
    QCOMPARE(pictura::layer_smart_filter_name(*view, path, 0), QStringLiteral("Gaussian Blur"));
    QCOMPARE(pictura::layer_smart_filter_name(*view, path, 1), QStringLiteral("Emboss"));
}

void SmartFilterApplyTest::dragReordersSmartFilters()
{
    const QString path = smartObject(QStringLiteral("Drag"));
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    QVERIFY(applyGaussianBlur(2.0));
    QVERIFY(applyEmboss());
    pictura::LayersPanel* panel = panelOn(view, path);
    QVERIFY(panel);
    const QString bottom = path + QStringLiteral("/@sf/0");
    const QString top = path + QStringLiteral("/@sf/1");

    // Gaussian Blur (the bottom row) dragged above Emboss applies last.
    QVERIFY(panel->dropAtForTest(bottom, top, true));
    QCoreApplication::processEvents();
    QCOMPARE(pictura::layer_smart_filter_name(*view, path, 0), QStringLiteral("Emboss"));
    QCOMPARE(pictura::layer_smart_filter_name(*view, path, 1), QStringLiteral("Gaussian Blur"));

    QVERIFY(view->undo());
    QCOMPARE(pictura::layer_smart_filter_name(*view, path, 0), QStringLiteral("Gaussian Blur"));
    QCOMPARE(pictura::layer_smart_filter_name(*view, path, 1), QStringLiteral("Emboss"));

    // A filter row only drops inside its own list.
    panel->refresh();
    QCoreApplication::processEvents();
    QVERIFY(!panel->dropAtForTest(bottom, QStringLiteral("0"), true));
    QCOMPARE(pictura::layer_smart_filter_name(*view, path, 0), QStringLiteral("Gaussian Blur"));
}

void SmartFilterApplyTest::coloredPencilBackgroundRoundTrip()
{
    const QString path = smartObject(QStringLiteral("Pencil"));
    QVERIFY(!path.isEmpty());
    auto* view = window_->activeView();
    const QList<double> params{4, 8, 25, 1, 12, 34, 56};
    QVERIFY(pictura::apply_filter_params(*view, QStringLiteral("colored-pencil"), params));
    const QImage rendered = view->image();
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString file = dir.filePath(QStringLiteral("pencil.psd"));
    QVERIFY(view->save(file));
    auto* colors = window_->findChild<pictura::ColorState*>();
    QVERIFY(colors);
    colors->setBackground(QColor(200, 190, 180));
    QVERIFY(window_->openDocumentAtPath(file));
    view = window_->activeView();
    QCOMPARE(pictura::layer_smart_filter_params(*view, path, 0), params);
    QCOMPARE(view->image(), rendered);
}

void SmartFilterApplyTest::coloredPencilMixedGalleryRoundTrip()
{
    const QString path = smartObject(QStringLiteral("Mixed"));
    QVERIFY(!path.isEmpty());
    auto* view = window_->activeView();
    const QStringList kinds{QStringLiteral("colored-pencil"), QStringLiteral("cutout"), QStringLiteral("colored-pencil-rgb")};
    const QList<double> params{4, 8, 25, 1, 4, 4, 2, 6, 3, 12, 7, 12, 34, 56};
    QVERIFY(pictura::apply_filter_stack(*view, kinds, params));
    const QImage rendered = view->image();
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString file = dir.filePath(QStringLiteral("mixed.psd"));
    QVERIFY(view->save(file));
    QVERIFY(window_->openDocumentAtPath(file));
    view = window_->activeView();
    QCOMPARE(pictura::layer_smart_filter_kinds(*view, path, 0), kinds);
    QCOMPARE(pictura::layer_smart_filter_params(*view, path, 0), params);
    QCOMPARE(view->image(), rendered);
    auto* panel = panelOn(view, path);
    QVERIFY(panel);
    bool opened = false;
    QTimer poll;
    poll.setInterval(20);
    connect(&poll, &QTimer::timeout, [&] {
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            auto* dialog = qobject_cast<pictura::FilterGalleryDialog*>(widget);
            if (!dialog || !dialog->isVisible()) continue;
            opened = true;
            dialog->accept();
        }
    });
    poll.start();
    QVERIFY(panel->doubleClickRowCenterForTest(path + QStringLiteral("/@sf/0")));
    poll.stop();
    QVERIFY(opened);
    QCOMPARE(pictura::layer_smart_filter_kinds(*view, path, 0), kinds);
    QCOMPARE(pictura::layer_smart_filter_params(*view, path, 0), params);
    pictura::CommandParams command;
    QJsonArray encodedKinds;
    QJsonArray encodedSlots;
    for (const QString& kind : kinds) encodedKinds.append(kind);
    for (double slot : params) encodedSlots.append(slot);
    command.values.insert(QStringLiteral("kinds"), encodedKinds);
    command.values.insert(QStringLiteral("params"), encodedSlots);
    QVERIFY(window_->registry()->executeRecorded(pictura::commandIdForPath(
        {QStringLiteral("Filter"), QStringLiteral("Filter Gallery…")}), command));
    QCOMPARE(pictura::layer_smart_filter_kinds(*view, path, 1), kinds);
    QCOMPARE(pictura::layer_smart_filter_params(*view, path, 1), params);
}

void SmartFilterApplyTest::coloredPencilEditRetainsColor()
{
    const QString path = smartObject(QStringLiteral("EditPencil"));
    QVERIFY(!path.isEmpty());
    auto* view = window_->activeView();
    const QList<double> params{4, 8, 25, 1, 12, 34, 56};
    QVERIFY(pictura::apply_filter_params(*view, QStringLiteral("colored-pencil"), params));
    auto* colors = window_->findChild<pictura::ColorState*>();
    QVERIFY(colors);
    colors->setBackground(QColor(200, 190, 180));
    auto* panel = panelOn(view, path);
    QVERIFY(panel);
    bool opened = false;
    QTimer poll;
    poll.setInterval(20);
    connect(&poll, &QTimer::timeout, [&] {
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            auto* dialog = qobject_cast<pictura::FilterPreviewDialog*>(widget);
            if (!dialog || !dialog->isVisible()) continue;
            opened = true;
            const auto boxes = dialog->findChildren<QDoubleSpinBox*>();
            if (!boxes.isEmpty()) boxes.first()->setValue(6);
            dialog->accept();
        }
    });
    poll.start();
    QVERIFY(panel->doubleClickRowCenterForTest(path + QStringLiteral("/@sf/0")));
    poll.stop();
    QVERIFY(opened);
    const auto directEdited = pictura::layer_smart_filter_params(*view, path, 0);
    QCOMPARE(directEdited.at(0), 6.0);
    QCOMPARE(directEdited.mid(4), params.mid(4));
    const QImage directImage = view->image();

    const QStringList kinds{QStringLiteral("colored-pencil"), QStringLiteral("colored-pencil-rgb")};
    const QList<double> mixed{4, 8, 25, 1, 4, 8, 25, 1, 12, 34, 56};
    QVERIFY(pictura::apply_filter_stack(*view, kinds, mixed));
    panel = panelOn(view, path);
    QVERIFY(panel);
    bool galleryOpened = false;
    QTimer galleryPoll;
    galleryPoll.setInterval(20);
    connect(&galleryPoll, &QTimer::timeout, [&] {
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            auto* dialog = qobject_cast<pictura::FilterGalleryDialog*>(widget);
            if (!dialog || !dialog->isVisible()) continue;
            galleryOpened = true;
            auto* list = dialog->findChild<QListWidget*>(QStringLiteral("galleryEffects"));
            if (list) {
                list->setCurrentRow(1);
                auto boxes = dialog->findChildren<QDoubleSpinBox*>();
                if (!boxes.isEmpty()) boxes.first()->setValue(5);
                list->setCurrentRow(0);
                boxes = dialog->findChildren<QDoubleSpinBox*>();
                if (!boxes.isEmpty()) boxes.first()->setValue(6);
            }
            dialog->accept();
        }
    });
    galleryPoll.start();
    QVERIFY(panel->doubleClickRowCenterForTest(path + QStringLiteral("/@sf/1")));
    galleryPoll.stop();
    QVERIFY(galleryOpened);
    const auto edited = pictura::layer_smart_filter_params(*view, path, 1);
    QCOMPARE(edited.mid(0, 4), (QList<double>{5, 8, 25, 1}));
    QCOMPARE(edited.at(4), 6.0);
    QCOMPARE(edited.mid(8), mixed.mid(8));
    QCOMPARE(pictura::layer_smart_filter_kinds(*view, path, 1), kinds);
    const QImage galleryImage = view->image();

    QVERIFY(!smartObject(QStringLiteral("EditReference")).isEmpty());
    auto* reference = window_->activeView();
    QVERIFY(pictura::apply_filter_params(*reference, QStringLiteral("colored-pencil"), directEdited));
    QCOMPARE(reference->image(), directImage);
    QVERIFY(pictura::apply_filter_stack(*reference, kinds, edited));
    QCOMPARE(reference->image(), galleryImage);

    QVERIFY(!smartObject(QStringLiteral("DirectOtherPaper")).isEmpty());
    auto* otherDirect = window_->activeView();
    QList<double> otherDirectParams = directEdited;
    otherDirectParams[4] = 200;
    otherDirectParams[5] = 190;
    otherDirectParams[6] = 180;
    QVERIFY(pictura::apply_filter_params(*otherDirect, QStringLiteral("colored-pencil"), otherDirectParams));
    QVERIFY(otherDirect->image() != directImage);

    QVERIFY(!smartObject(QStringLiteral("LegacyOtherPaper")).isEmpty());
    auto* otherGallery = window_->activeView();
    QVERIFY(pictura::apply_filter_params(*otherGallery, QStringLiteral("colored-pencil"), directEdited));
    const QStringList recoloredKinds{QStringLiteral("colored-pencil-rgb"),
                                     QStringLiteral("colored-pencil-rgb")};
    QList<double> recolored = edited.mid(0, 4);
    recolored.append(QList<double>{200, 190, 180});
    recolored.append(edited.mid(4));
    QVERIFY(pictura::apply_filter_stack(*otherGallery, recoloredKinds, recolored));
    QVERIFY(otherGallery->image() != galleryImage);
}

namespace {

::rust::Slice<const std::uint8_t> slice(const QByteArray& bytes)
{
    return {reinterpret_cast<const std::uint8_t*>(bytes.constData()), std::size_t(bytes.size())};
}

QByteArray toBytes(const ::rust::Vec<std::uint8_t>& v)
{
    return QByteArray(reinterpret_cast<const char*>(v.data()), qsizetype(v.size()));
}

QDoubleSpinBox* spinFor(const pictura::AdjustmentDialog& dialog, const QString& key)
{
    const QWidget* slider = dialog.controlForTest(key);
    return slider ? slider->parentWidget()->findChild<QDoubleSpinBox*>() : nullptr;
}

} // namespace

bool SmartFilterApplyTest::applyShadowHighlight(double shadows)
{
    pictura::PictureView* view = window_->activeView();
    const QString kind = QStringLiteral("shadows-highlights");
    QByteArray block = toBytes(pictura::image_adjustment_default(kind, 0, 0xffffffu, false));
    block = toBytes(pictura::image_adjustment_set(slice(block), QStringLiteral("shadowAmount"),
                                                  shadows, false));
    return !block.isEmpty()
        && pictura::image_adjust_apply_start(*view, slice(block), QStringLiteral("Shadows/Highlights"))
        && !pictura::filter_commit_running(*view) && pictura::filter_commit_finish(*view);
}

bool SmartFilterApplyTest::runShadowHighlightDialog(
    const std::function<void()>& trigger,
    const std::function<void(pictura::AdjustmentDialog&)>& onDialog)
{
    bool opened = false;
    QTimer poll;
    poll.setInterval(20);
    connect(&poll, &QTimer::timeout, [&] {
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            auto* dialog = qobject_cast<pictura::AdjustmentDialog*>(widget);
            if (dialog && dialog->isVisible() && !opened) {
                opened = true;
                onDialog(*dialog);
                dialog->accept();
            }
        }
    });
    poll.start();
    trigger();
    poll.stop();
    return opened;
}

bool SmartFilterApplyTest::runVariationDialog(
    const std::function<void()>& trigger,
    const std::function<void(pictura::VariationsDialog&)>& onDialog)
{
    bool opened = false;
    QTimer poll;
    poll.setInterval(20);
    connect(&poll, &QTimer::timeout, [&] {
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            auto* dialog = qobject_cast<pictura::VariationsDialog*>(widget);
            if (dialog && dialog->isVisible() && !opened) {
                opened = true;
                onDialog(*dialog);
                dialog->accept();
            }
        }
    });
    poll.start();
    trigger();
    poll.stop();
    return opened;
}

bool SmartFilterApplyTest::applyVariation()
{
    const QStringList command{QStringLiteral("Image"), QStringLiteral("Adjustments"),
                              QStringLiteral("Variations")};
    window_->registry()->refresh();
    QAction* entry = action(command);
    if (!entry || !entry->isEnabled()) {
        return false;
    }
    return runVariationDialog([&] { entry->trigger(); },
                              [](pictura::VariationsDialog& dialog) {
        if (auto* moreRed =
                dialog.findChild<QToolButton*>(QStringLiteral("variationMoreRed"))) {
            moreRed->click();
        }
    });
}

void SmartFilterApplyTest::shadowHighlightAppendsSmartFilter()
{
    const QString path = smartObject(QStringLiteral("ShadowHighlight"));
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    const QStringList command{QStringLiteral("Image"), QStringLiteral("Adjustments"),
                              QStringLiteral("Shadows/Highlights")};
    window_->registry()->refresh();
    QVERIFY(action(command) && action(command)->isEnabled());
    const bool opened = runShadowHighlightDialog([&] { action(command)->trigger(); },
                                                 [](pictura::AdjustmentDialog& dialog) {
        if (QDoubleSpinBox* amount = spinFor(dialog, QStringLiteral("shadowAmount"))) {
            amount->setValue(60.0);
        }
    });
    QVERIFY2(opened, "the Shadows/Highlights dialog opened");
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 1);
    QCOMPARE(pictura::layer_smart_filter_name(*view, path, 0),
             QStringLiteral("Shadows/Highlights"));
    QCOMPARE(pictura::layer_smart_filter_kinds(*view, path, 0),
             QStringList{QStringLiteral("shadows-highlights")});
    QCOMPARE(pictura::layer_smart_filter_params(*view, path, 0).value(0), 60.0);
    QVERIFY(view->undo());
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 0);
}

void SmartFilterApplyTest::shadowHighlightEnabledOnSmartObject()
{
    const QStringList shadowHighlight{QStringLiteral("Image"), QStringLiteral("Adjustments"),
                                      QStringLiteral("Shadows/Highlights")};
    const QStringList levels{QStringLiteral("Image"), QStringLiteral("Adjustments"),
                             QStringLiteral("Levels")};
    QVERIFY(!smartObject(QStringLiteral("Enabled8")).isEmpty());
    window_->registry()->refresh();
    QVERIFY(action(shadowHighlight) && action(shadowHighlight)->isEnabled());
    QVERIFY(action(levels) && !action(levels)->isEnabled());

    // Shadows/Highlights takes 8 and 16 bpc only, on a Smart Object too.
    // The window's New Document is 8 bpc here; recreate it at 32 bpc in place.
    pictura::PictureView* view = window_->activeView();
    QVERIFY(pictura::create_document(*view, 16, 16, QStringLiteral("rgb"), 32, 0xffffffu, false,
                                     72.0, false));
    QCOMPARE(view->document_depth_bits(), 32);
    const QString path = view->add_solid_fill(0xff808080u);
    QVERIFY(!path.isEmpty());
    QVERIFY(view->rasterize_fill_content(path));
    QVERIFY(view->convert_to_smart_object(path));
    view->set_active_layer(path);
    QVERIFY(pictura::filter_target_smart(*view));
    window_->registry()->refresh();
    QVERIFY(!action(shadowHighlight)->isEnabled());
}

void SmartFilterApplyTest::doubleClickReopensShadowHighlightDialog()
{
    const QString path = smartObject(QStringLiteral("ShadowHighlightEdit"));
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    QVERIFY(applyShadowHighlight(45.0));
    QCOMPARE(pictura::layer_smart_filter_edit_kind(*view, path, 0), 5);
    pictura::LayersPanel* panel = panelOn(view, path);
    QVERIFY(panel);
    double prefilled = -1.0;
    const bool opened = runShadowHighlightDialog(
        [&] { QVERIFY(panel->doubleClickRowCenterForTest(path + QStringLiteral("/@sf/0"))); },
        [&](pictura::AdjustmentDialog& dialog) {
            if (QDoubleSpinBox* amount = spinFor(dialog, QStringLiteral("shadowAmount"))) {
                prefilled = amount->value();
            }
        });
    QVERIFY2(opened, "the Shadows/Highlights dialog reopened");
    QCOMPARE(prefilled, 45.0);
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 1);
    QCOMPARE(pictura::layer_smart_filter_params(*view, path, 0).value(0), 45.0);
}

void SmartFilterApplyTest::variationAppendsSmartFilter()
{
    const QString path = smartObject(QStringLiteral("Variation"));
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    QVERIFY(applyVariation());
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 1);
    QCOMPARE(pictura::layer_smart_filter_name(*view, path, 0), QStringLiteral("Variations"));
    QCOMPARE(pictura::layer_smart_filter_kinds(*view, path, 0),
             QStringList{QStringLiteral("variations")});
    const QList<double> params = pictura::layer_smart_filter_params(*view, path, 0);
    QCOMPARE(params.size(), 13);
    QCOMPARE(params.value(4), 5.0);
    QVERIFY(view->undo());
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 0);
}

void SmartFilterApplyTest::variationEnabledOnSmartObject()
{
    QVERIFY(!smartObject(QStringLiteral("VariationEnabled")).isEmpty());
    const QStringList variations{QStringLiteral("Image"), QStringLiteral("Adjustments"),
                                 QStringLiteral("Variations")};
    const QStringList levels{QStringLiteral("Image"), QStringLiteral("Adjustments"),
                             QStringLiteral("Levels")};
    window_->registry()->refresh();
    QVERIFY(action(variations) && action(variations)->isEnabled());
    QVERIFY(action(levels) && !action(levels)->isEnabled());

    pictura::PictureView* view = window_->activeView();
    QVERIFY(pictura::create_document(*view, 16, 16, QStringLiteral("rgb"), 16, 0xffffffu, false,
                                     72.0, false));
    QCOMPARE(view->document_depth_bits(), 16);
    const QString path = view->add_solid_fill(0xff808080u);
    QVERIFY(!path.isEmpty());
    QVERIFY(view->rasterize_fill_content(path));
    QVERIFY(view->convert_to_smart_object(path));
    view->set_active_layer(path);
    QVERIFY(pictura::filter_target_smart(*view));
    window_->registry()->refresh();
    QVERIFY(!action(variations)->isEnabled());
}

void SmartFilterApplyTest::variationPreviewCancelRestoresSmartObject()
{
    const QString path = smartObject(QStringLiteral("VariationPreview"));
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    const QImage before = view->image();
    {
        pictura::VariationsDialog dialog(view, window_->imageView());
        auto* moreRed = dialog.findChild<QToolButton*>(QStringLiteral("variationMoreRed"));
        QVERIFY(moreRed);
        moreRed->click();
        QCOMPARE(pictura::layer_smart_filter_count(*view, path), 1);
        QVERIFY(view->image() != before);
        dialog.reject();
    }
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 0);
    QCOMPARE(view->image(), before);
}

void SmartFilterApplyTest::doubleClickReopensVariationDialog()
{
    const QString path = smartObject(QStringLiteral("VariationEdit"));
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    QVERIFY(applyVariation());
    const QList<double> stored = pictura::layer_smart_filter_params(*view, path, 0);
    QCOMPARE(pictura::layer_smart_filter_edit_kind(*view, path, 0), 5);
    pictura::LayersPanel* panel = panelOn(view, path);
    QVERIFY(panel);
    QList<double> prefilled;
    const bool opened = runVariationDialog(
        [&] { QVERIFY(panel->doubleClickRowCenterForTest(path + QStringLiteral("/@sf/0"))); },
        [&](pictura::VariationsDialog& dialog) {
            prefilled = dialog.valuesForTest();
            if (auto* moreRed =
                    dialog.findChild<QToolButton*>(QStringLiteral("variationMoreRed"))) {
                moreRed->click();
            }
        });
    QVERIFY2(opened, "the Variations dialog reopened");
    QCOMPARE(prefilled, stored);
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 1);
    QCOMPARE(pictura::layer_smart_filter_params(*view, path, 0).value(4), 10.0);
}

PICTURA_QT_TEST_MAIN(SmartFilterApplyTest)
#include "tst_smart_filter_apply.moc"
