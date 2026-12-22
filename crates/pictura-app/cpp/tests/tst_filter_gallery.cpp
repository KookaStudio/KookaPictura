#include <QtTest/QtTest>

#include "icons.h"

#include <QtCore/QByteArray>
#include <QtCore/QScopeGuard>
#include <QtCore/QTimer>
#include <QtGui/QImage>
#include <QtGui/QWheelEvent>
#include <QtWidgets/QApplication>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QSlider>
#include <QtWidgets/QToolButton>

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "commands.h"
#include "filter_gallery_dialog.h"
#include "frame.h"
#include "panels/color_panel.h"
#include "theme.h"
#include "api/filters_bridge.h"

#include "qt_test_support.h"

namespace {

QString galleryId()
{
    return pictura::commandIdForPath({QStringLiteral("Filter"), QStringLiteral("Filter Gallery…")});
}

QStringList kinds(const QList<pictura::FilterGalleryDialog::Effect>& effects)
{
    QStringList out;
    for (const auto& effect : effects) {
        out.append(effect.kind);
    }
    return out;
}

// The zoom factor the drop-down currently shows.
double zoomFactor(QComboBox* zoom)
{
    return zoom->currentText().chopped(1).toDouble() / 100.0;
}

// The document point under a viewport position, from the pane's canvas.
QPointF documentPointUnder(QScrollArea* area, double zoom, const QPointF& at)
{
    return (at - QPointF(area->widget()->pos())) / zoom;
}

// A left drag on the preview pans it, as on the canvas.
void panPreview(QScrollArea* area, const QPoint& delta)
{
    QWidget* viewport = area->viewport();
    const QPoint start = viewport->rect().center();
    QTest::mousePress(viewport, Qt::LeftButton, {}, start);
    QTest::mouseMove(viewport, start - delta);
    QTest::mouseRelease(viewport, Qt::LeftButton, {}, start - delta);
}

void sendWheel(QWidget* viewport, const QPointF& at, int delta)
{
    QWheelEvent wheel(at, viewport->mapToGlobal(at.toPoint()), QPoint(), QPoint(0, delta),
                      Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QCoreApplication::sendEvent(viewport, &wheel);
}

bool withinAPixel(const QPointF& a, const QPointF& b)
{
    return std::abs(a.x() - b.x()) <= 1.0 && std::abs(a.y() - b.y()) <= 1.0;
}

// The document rect under the pane's viewport, from the scrollbars, as the
// dialog computes it.
QRect visibleDocumentRect(QScrollArea* area, double zoom, const QSize& doc)
{
    if (zoom <= 0.0 || doc.isEmpty()) {
        return {};
    }
    const QSize viewport = area->viewport()->size();
    const double left = area->horizontalScrollBar()->value() / zoom;
    const double top = area->verticalScrollBar()->value() / zoom;
    const int x0 = qBound(0, static_cast<int>(std::floor(left)), doc.width());
    const int y0 = qBound(0, static_cast<int>(std::floor(top)), doc.height());
    const int x1 = qBound(0, static_cast<int>(std::ceil(left + viewport.width() / zoom)),
                          doc.width());
    const int y1 = qBound(0, static_cast<int>(std::ceil(top + viewport.height() / zoom)),
                          doc.height());
    if (x1 <= x0 || y1 <= y0) {
        return {};
    }
    return QRect(x0, y0, x1 - x0, y1 - y0);
}

} // namespace

class FilterGalleryTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void categoriesFollowCs6();
    void stylizeFiltersFollowCs6();
    void menuEntryIsEnabled();
    void stackPreviewsInThePaneOnly();
    void previewCanvasUsesDarkGrayBackground();
    void largePicturePreviewsReduced();
    void previewScalesPixelParams();
    void thumbnailScalesPixelParams();
    void okCommitsOneHistoryState();
    void effectLayersAddDeleteAndHide();
    void thumbnailsRender();
    void thumbnailToggleUsesPaneIcons();
    void clickingTheEyeHidesTheEffect();
    void spaceTogglesTheEye();
    void keyboardZoomAndDragPan();
    void zoomDropdownAndWheel();
    void wheelZoomAnchorsAtTheCursor();
    void buttonsAndDropdownAnchorAtTheCentre();
    void sliderClickFocusesValueBox();
    void panReusesTheCachedPreview();
    void panPastTheMarginRefilters();
    void zoomChangeRefiltersTheCache();
    void coloredPencilBackground();
    void coloredPencilFreshSession();
    void coloredPencilThumbnailUsesBackground();

private:
    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void FilterGalleryTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void FilterGalleryTest::init()
{
    QVERIFY(window_->newDocument(QStringLiteral("Gallery"), 64, 64, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
}

void FilterGalleryTest::categoriesFollowCs6()
{
    const auto categories = pictura::FilterGalleryDialog::categories();
    QStringList names;
    for (const auto& category : categories) {
        names.append(category.first);
    }
    QCOMPARE(names, (QStringList{QStringLiteral("Artistic"), QStringLiteral("Brush Strokes"),
                                 QStringLiteral("Distort"), QStringLiteral("Sketch"),
                                 QStringLiteral("Stylize"), QStringLiteral("Texture")}));
    QCOMPARE(categories.at(0).second.size(), 15);
    QCOMPARE(categories.at(1).second.size(), 8);
    QCOMPARE(categories.at(2).second.size(), 3);
    QCOMPARE(categories.at(2).second.first()->kind, QStringLiteral("diffuse-glow"));
    QCOMPARE(categories.at(2).second.at(1)->kind, QStringLiteral("glass"));
    QCOMPARE(categories.at(3).second.size(), 14);
    QCOMPARE(categories.at(4).second.size(), 9);
    QCOMPARE(categories.at(4).second.first()->kind, QStringLiteral("diffuse"));
    QCOMPARE(categories.at(5).second.size(), 6);
}

void FilterGalleryTest::stylizeFiltersFollowCs6()
{
    const auto categories = pictura::FilterGalleryDialog::categories();
    const auto stylize =
        std::find_if(categories.begin(), categories.end(),
                     [](const pictura::FilterGalleryDialog::Category& category) {
                         return category.first == QStringLiteral("Stylize");
                     });
    QVERIFY(stylize != categories.end());
    QStringList kinds;
    for (const pictura::FilterCommandSpec* spec : stylize->second) {
        kinds.append(spec->kind);
    }
    QCOMPARE(kinds, (QStringList{QStringLiteral("diffuse"), QStringLiteral("emboss"),
                                 QStringLiteral("extrude"), QStringLiteral("find-edges"),
                                 QStringLiteral("glowing-edges"), QStringLiteral("solarize"),
                                 QStringLiteral("tiles"), QStringLiteral("trace-contour"),
                                 QStringLiteral("wind")}));
}

void FilterGalleryTest::menuEntryIsEnabled()
{
    bool found = false;
    for (const pictura::CommandInfo& info : window_->registry()->describe()) {
        if (info.id == galleryId()) {
            found = true;
            QVERIFY(info.implemented);
            QVERIFY(info.enabled);
        }
    }
    QVERIFY(found);
}

// The stack previews in the dialog's pane; the canvas and document stay as
// they were until OK.
void FilterGalleryTest::stackPreviewsInThePaneOnly()
{
    pictura::PictureView* view = window_->activeView();
    const QImage before = view->image();
    const int states = view->history_count();
    pictura::FilterGalleryDialog dialog(view);
    while (dialog.effects().size() > 1) {
        dialog.deleteEffect();
    }
    dialog.selectFilter(QStringLiteral("grain"));
    dialog.setEffectVisible(0, false);
    dialog.show();
    QTRY_VERIFY_WITH_TIMEOUT(!dialog.previewImage().isNull(), 3000);
    const QImage plain = dialog.previewImage();
    dialog.setEffectVisible(0, true);
    QTRY_VERIFY_WITH_TIMEOUT(dialog.previewImage() != plain, 3000);
    QCOMPARE(view->image(), before);
    dialog.reject();
    QCOMPARE(view->image(), before);
    QCOMPARE(view->history_count(), states);
}

void FilterGalleryTest::previewCanvasUsesDarkGrayBackground()
{
    using pictura::Theme;
    const Theme::ThemeFamily originalFamily = Theme::currentFamily();
    const int originalLevel = Theme::currentLevel();
    const auto restore = qScopeGuard([&] {
        Theme::apply(originalFamily, originalLevel);
    });
    Theme::apply(Theme::ThemeFamily::BusinessClass, Theme::kDefaultLevel);

    pictura::PictureView* view = window_->activeView();
    QVERIFY(view != nullptr);
    pictura::FilterGalleryDialog dialog(view);
    dialog.resize(900, 600);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    auto* area = dialog.findChild<QScrollArea*>(QStringLiteral("galleryPreview"));
    QVERIFY(area != nullptr);
    const QColor expected = Theme::tokenColor(QStringLiteral("surface-canvas"));
    QCOMPARE(expected, QColor(0x1f, 0x21, 0x25));
    QCOMPARE(area->viewport()->palette().color(area->viewport()->backgroundRole()), expected);
    const QImage shot = area->viewport()->grab().toImage();
    QCOMPARE(shot.pixelColor(0, 0), expected);
    dialog.reject();
}

// A picture far larger than the pane is previewed on a reduced copy, about
// one pixel per pane pixel, never at document resolution.
void FilterGalleryTest::largePicturePreviewsReduced()
{
    QVERIFY(window_->newDocument(QStringLiteral("Large"), 4000, 3000, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    pictura::PictureView* view = window_->activeView();
    pictura::FilterGalleryDialog dialog(view);
    dialog.selectFilter(QStringLiteral("grain"));
    dialog.resize(900, 600);
    dialog.show();
    QTRY_VERIFY_WITH_TIMEOUT(!dialog.previewImage().isNull(), 3000);
    const QImage preview = dialog.previewImage();
    QVERIFY2(preview.width() < 1000 * dialog.devicePixelRatioF(), qPrintable(QString::number(preview.width())));
    QCOMPARE(preview.width() * 3 / 4, preview.height());
    dialog.reject();
}

void FilterGalleryTest::previewScalesPixelParams()
{
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view != nullptr);
    QVERIFY(apply_filter_params(*view, QStringLiteral("clouds"), {}));
    const QSize doc(view->document_width(), view->document_height());
    QStringList kinds;
    kinds.append(QStringLiteral("gaussian-blur"));
    const QList<double> params({8.0});
    const QImage proxy = pictura::filter_gallery_preview(
        *view, kinds, params, 0, 0, doc.width(), doc.height(), 0.25);
    const QImage full = pictura::filter_gallery_preview(
        *view, kinds, params, 0, 0, doc.width(), doc.height(), 1.0);
    QVERIFY(!proxy.isNull());
    QVERIFY(!full.isNull());
    // Scaled to 2 on the quarter-size proxy, the blur matches the full-size
    // render downsampled; before the fix the proxy used the raw 8.
    const QImage expected = full.scaled(proxy.size(), Qt::IgnoreAspectRatio,
                                         Qt::SmoothTransformation);
    QCOMPARE(proxy.size(), expected.size());
    const QImage a = proxy.convertToFormat(QImage::Format_RGBA8888);
    const QImage b = expected.convertToFormat(QImage::Format_RGBA8888);
    int worst = 0;
    for (int y = 0; y < a.height(); ++y) {
        for (int x = 0; x < a.width(); ++x) {
            const QColor ca = a.pixelColor(x, y);
            const QColor cb = b.pixelColor(x, y);
            worst = std::max({worst, std::abs(ca.red() - cb.red()),
                              std::abs(ca.green() - cb.green()),
                              std::abs(ca.blue() - cb.blue())});
        }
    }
    QVERIFY2(worst <= 8, qPrintable(QStringLiteral("max channel delta %1").arg(worst)));
}

void FilterGalleryTest::thumbnailScalesPixelParams()
{
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view != nullptr);
    QVERIFY(apply_filter_params(*view, QStringLiteral("clouds"), {}));
    const QImage sample =
        pictura::FilterGalleryDialog::thumbnailSample(view->image())
            .convertToFormat(QImage::Format_RGBA8888);
    QByteArray rgba;
    for (int y = 0; y < sample.height(); ++y) {
        rgba.append(reinterpret_cast<const char*>(sample.constScanLine(y)), sample.width() * 4);
    }
    const QImage scaled = pictura::filter_thumbnail(
        rgba, sample.width(), sample.height(), QStringLiteral("mosaic-tiles"), QList<double>(),
        0.0267);
    const QImage expected = pictura::filter_thumbnail(
        rgba, sample.width(), sample.height(), QStringLiteral("mosaic-tiles"),
        QList<double>({2.0, 1.0, 1.0, 1.0}), 1.0);
    QVERIFY(!scaled.isNull());
    QCOMPARE(scaled, expected);
}

void FilterGalleryTest::okCommitsOneHistoryState()
{
    pictura::PictureView* view = window_->activeView();
    const QImage before = view->image();
    const int states = view->history_count();
    pictura::FilterGalleryDialog dialog(view);
    dialog.selectFilter(QStringLiteral("grain"));
    dialog.addEffect();
    dialog.selectFilter(QStringLiteral("texturizer"));
    QCOMPARE(kinds(dialog.effects()), (QStringList{QStringLiteral("grain"),
                                                   QStringLiteral("texturizer")}));
    dialog.show();
    QVERIFY(dialog.commit() == pictura::FilterGalleryDialog::CommitResult::Applied);
    QVERIFY(view->image() != before);
    QCOMPARE(view->history_count(), states + 1);
    QCOMPARE(view->history_label(view->history_index()),
             QStringLiteral("Filter Gallery: Grain, Texturizer"));
    // CS6 reopens the gallery on the stack it last applied.
    pictura::FilterGalleryDialog again(view);
    QCOMPARE(kinds(again.effects()), kinds(dialog.effects()));
}

void FilterGalleryTest::effectLayersAddDeleteAndHide()
{
    pictura::PictureView* view = window_->activeView();
    const QImage before = view->image();
    pictura::FilterGalleryDialog dialog(view);
    // The gallery reopens on the session's last stack; start from one effect.
    while (dialog.effects().size() > 1) {
        dialog.deleteEffect();
    }
    dialog.selectFilter(QStringLiteral("cutout"));
    dialog.addEffect();
    QCOMPARE(dialog.effects().size(), 2);
    QCOMPARE(dialog.selectedEffect(), 1);
    // The new layer copies the selected one, settings included.
    QCOMPARE(dialog.effects().at(1).values, dialog.effects().at(0).values);
    dialog.deleteEffect();
    QCOMPARE(dialog.effects().size(), 1);
    // The last effect cannot be deleted.
    dialog.deleteEffect();
    QCOMPARE(dialog.effects().size(), 1);
    // With every effect hidden, OK changes nothing and is not a refusal.
    const int states = view->history_count();
    dialog.setEffectVisible(0, false);
    QVERIFY(!dialog.effects().at(0).visible);
    QVERIFY(dialog.commit() == pictura::FilterGalleryDialog::CommitResult::NothingVisible);
    QCOMPARE(view->image(), before);
    QCOMPARE(view->history_count(), states);
}

void FilterGalleryTest::thumbnailsRender()
{
    pictura::PictureView* view = window_->activeView();
    // A textured picture, so a filter has something to change.
    QVERIFY(apply_filter_params(*view, QStringLiteral("clouds"), {}));
    const QImage sample = pictura::FilterGalleryDialog::thumbnailSample(view->image());
    pictura::FilterGalleryDialog dialog(view);
    for (const QString& kind :
         {QStringLiteral("cutout"), QStringLiteral("diffuse"), QStringLiteral("emboss"),
          QStringLiteral("extrude"), QStringLiteral("find-edges"),
          QStringLiteral("glowing-edges"), QStringLiteral("solarize"), QStringLiteral("tiles"),
          QStringLiteral("trace-contour"), QStringLiteral("wind")}) {
        auto* thumb = dialog.findChild<QToolButton*>(QStringLiteral("galleryThumb:") + kind);
        QVERIFY(thumb != nullptr);
        QTRY_VERIFY_WITH_TIMEOUT(!thumb->icon().isNull(), 3000);
        const QImage shown =
            thumb->icon().pixmap(sample.size()).toImage().convertToFormat(QImage::Format_RGBA8888);
        QCOMPARE(shown.size(), sample.size());
        // The unfiltered crop is the fallback; the thumbnail must be filtered.
        QVERIFY2(shown != sample, qPrintable(kind));
    }
}

void FilterGalleryTest::thumbnailToggleUsesPaneIcons()
{
    pictura::FilterGalleryDialog dialog(window_->activeView());
    auto* toggle = dialog.findChild<QToolButton*>(QStringLiteral("galleryToggleThumbnails"));
    auto* pane = dialog.findChild<QWidget*>(QStringLiteral("galleryThumbnails"));
    QVERIFY(toggle && pane);
    const QImage shown = pictura::icon(QStringLiteral("panel.rightClose")).pixmap(16, 16).toImage();
    const QImage hidden = pictura::icon(QStringLiteral("panel.rightOpen")).pixmap(16, 16).toImage();
    QVERIFY(!shown.isNull() && !hidden.isNull() && shown != hidden);
    QVERIFY(!pane->isHidden());
    QCOMPARE(toggle->icon().pixmap(16, 16).toImage(), shown);
    toggle->click();
    QVERIFY(pane->isHidden());
    QCOMPARE(toggle->icon().pixmap(16, 16).toImage(), hidden);
    toggle->click();
    QVERIFY(!pane->isHidden());
    QCOMPARE(toggle->icon().pixmap(16, 16).toImage(), shown);
}

void FilterGalleryTest::clickingTheEyeHidesTheEffect()
{
    pictura::PictureView* view = window_->activeView();
    const QImage before = view->image();
    pictura::FilterGalleryDialog dialog(view);
    while (dialog.effects().size() > 1) {
        dialog.deleteEffect();
    }
    dialog.selectFilter(QStringLiteral("grain"));
    dialog.setEffectVisible(0, true);
    dialog.show();
    QTRY_VERIFY_WITH_TIMEOUT(!dialog.previewImage().isNull(), 3000);
    const QImage filtered = dialog.previewImage();
    auto* list = dialog.findChild<QListWidget*>(QStringLiteral("galleryEffects"));
    QVERIFY(list != nullptr);
    const QRect row = list->visualItemRect(list->item(0));
    // The eye sits at the row's left edge.
    QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, QPoint(row.left() + 10, row.center().y()));
    QVERIFY(!dialog.effects().at(0).visible);
    // Hidden, the effect leaves the preview.
    QTRY_VERIFY_WITH_TIMEOUT(dialog.previewImage() != filtered, 3000);
    QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, QPoint(row.left() + 10, row.center().y()));
    QVERIFY(dialog.effects().at(0).visible);
    QTRY_COMPARE_WITH_TIMEOUT(dialog.previewImage(), filtered, 3000);
    dialog.reject();
    QCOMPARE(view->image(), before);
}

void FilterGalleryTest::spaceTogglesTheEye()
{
    pictura::FilterGalleryDialog dialog(window_->activeView());
    while (dialog.effects().size() > 1) {
        dialog.deleteEffect();
    }
    dialog.setEffectVisible(0, true);
    dialog.show();
    auto* list = dialog.findChild<QListWidget*>(QStringLiteral("galleryEffects"));
    QVERIFY(list != nullptr);
    // Visibility is the row's check state, readable by assistive technology.
    QVERIFY(list->item(0)->flags() & Qt::ItemIsUserCheckable);
    QCOMPARE(list->item(0)->checkState(), Qt::Checked);
    list->setFocus();
    list->setCurrentRow(0);
    QTest::keyClick(list, Qt::Key_Space);
    QVERIFY(!dialog.effects().at(0).visible);
    QCOMPARE(list->item(0)->checkState(), Qt::Unchecked);
    QTest::keyClick(list, Qt::Key_Space);
    QVERIFY(dialog.effects().at(0).visible);
    dialog.reject();
}

// The preview zooms on Ctrl++ / Ctrl+- and pans on a left drag (#243), with
// the dialog run from the menu so the frame's input blocker is live.
void FilterGalleryTest::keyboardZoomAndDragPan()
{
    QVERIFY(window_->newDocument(QStringLiteral("Pan"), 400, 400, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    double fit = 0.0;
    double in = 0.0;
    double out = 0.0;
    QString max;
    QPoint panned(-1, -1);
    QTimer::singleShot(0, [&] {
        pictura::FilterGalleryDialog* dialog = nullptr;
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            if (auto* found = qobject_cast<pictura::FilterGalleryDialog*>(widget)) {
                dialog = found;
            }
        }
        if (!dialog) {
            return;
        }
        dialog->activateWindow();
        auto* zoom = dialog->findChild<QComboBox*>(QStringLiteral("galleryZoom"));
        auto* area = dialog->findChild<QScrollArea*>(QStringLiteral("galleryPreview"));
        if (!QTest::qWaitForWindowActive(dialog) || !zoom || !area) {
            dialog->reject();
            return;
        }
        const auto percent = [zoom] { return zoom->currentText().chopped(1).toDouble(); };
        fit = percent();
        QTest::keyClick(dialog, Qt::Key_Equal, Qt::ControlModifier);
        in = percent();
        QTest::keyClick(dialog, Qt::Key_Minus, Qt::ControlModifier);
        out = percent();
        // Enough steps to walk the whole ladder; the top preset must be
        // reachable from the +/- buttons and the wheel.
        for (int i = 0; i < 20; ++i) {
            QTest::keyClick(dialog, Qt::Key_Plus, Qt::ControlModifier | Qt::ShiftModifier);
        }
        max = zoom->currentText();
        QCoreApplication::processEvents();

        // 400 px at high zoom overflows the pane: dragging left/up scrolls
        // right/down.
        QScrollBar* h = area->horizontalScrollBar();
        QScrollBar* v = area->verticalScrollBar();
        h->setValue(0);
        v->setValue(0);
        QWidget* viewport = area->viewport();
        const QPoint start(viewport->width() / 2, viewport->height() / 2);
        QTest::mousePress(viewport, Qt::LeftButton, {}, start);
        QTest::mouseMove(viewport, start - QPoint(30, 20));
        QTest::mouseRelease(viewport, Qt::LeftButton, {}, start - QPoint(30, 20));
        panned = QPoint(h->value(), v->value());
        dialog->reject();
    });
    QVERIFY(window_->registry()->dispatch(galleryId()));
    QVERIFY(in > fit);
    QVERIFY(out < in);
    QCOMPARE(max, QStringLiteral("1600%"));
    QCOMPARE(panned, QPoint(30, 20));
}

// The zoom level is a drop down of CS6's preset levels and named views, and the
// mouse wheel zooms the preview.
void FilterGalleryTest::zoomDropdownAndWheel()
{
    pictura::PictureView* view = window_->activeView();
    pictura::FilterGalleryDialog dialog(view);
    dialog.resize(900, 600);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));

    auto* zoom = dialog.findChild<QComboBox*>(QStringLiteral("galleryZoom"));
    QVERIFY(zoom != nullptr);
    QStringList options;
    for (int i = 0; i < zoom->count(); ++i) {
        options.append(zoom->itemText(i));
    }
    QVERIFY2(options.contains(QStringLiteral("1600%")), qPrintable(options.join(QLatin1Char(','))));
    QVERIFY(options.contains(QStringLiteral("Actual Pixels")));
    QVERIFY(options.contains(QStringLiteral("Fit in View")));
    QVERIFY(options.contains(QStringLiteral("Fit on Screen")));

    const double before = zoom->currentText().chopped(1).toDouble();
    auto* area = dialog.findChild<QScrollArea*>(QStringLiteral("galleryPreview"));
    QVERIFY(area != nullptr);
    QWidget* viewport = area->viewport();
    const QPointF centre(viewport->rect().center());
    QWheelEvent wheel(centre, viewport->mapToGlobal(centre.toPoint()), QPoint(), QPoint(0, 120),
                      Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QCoreApplication::sendEvent(viewport, &wheel);
    const double after = zoom->currentText().chopped(1).toDouble();
    QVERIFY2(after > before, qPrintable(QStringLiteral("%1 -> %2").arg(before).arg(after)));

    // Choosing a preset applies it.
    const int index = zoom->findText(QStringLiteral("200%"));
    QVERIFY(index >= 0);
    QMetaObject::invokeMethod(zoom, "activated", Qt::DirectConnection, Q_ARG(int, index));
    QCOMPARE(zoom->currentText(), QStringLiteral("200%"));

    dialog.reject();
}

// The wheel keeps the document point under the pointer; zooming out keeps the
// viewport centre (#840).
void FilterGalleryTest::wheelZoomAnchorsAtTheCursor()
{
    QVERIFY(window_->newDocument(QStringLiteral("Zoom anchor"), 400, 400, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    pictura::FilterGalleryDialog dialog(window_->activeView());
    dialog.resize(900, 600);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));

    auto* zoom = dialog.findChild<QComboBox*>(QStringLiteral("galleryZoom"));
    auto* area = dialog.findChild<QScrollArea*>(QStringLiteral("galleryPreview"));
    QVERIFY(zoom != nullptr);
    QVERIFY(area != nullptr);
    const int preset = zoom->findText(QStringLiteral("200%"));
    QVERIFY(preset >= 0);
    QMetaObject::invokeMethod(zoom, "activated", Qt::DirectConnection, Q_ARG(int, preset));
    QCOMPARE(zoom->currentText(), QStringLiteral("200%"));

    QScrollBar* h = area->horizontalScrollBar();
    QScrollBar* v = area->verticalScrollBar();
    QVERIFY(h->maximum() > 0);
    QVERIFY(v->maximum() > 0);
    // Pan to a reachable spot, then wheel at a point away from the centre.
    const QPoint panned(h->value(), v->value());
    const QPoint drag(h->maximum() / 3, v->maximum() / 3);
    panPreview(area, drag);
    QCOMPARE(h->value(), qMin(h->maximum(), panned.x() + drag.x()));
    QCOMPARE(v->value(), qMin(v->maximum(), panned.y() + drag.y()));

    QWidget* viewport = area->viewport();
    const QPointF anchor = QPointF(viewport->rect().center())
                           + QPointF(viewport->width() / 8.0, -viewport->height() / 8.0);
    const double beforeZoom = zoomFactor(zoom);
    const QPointF before = documentPointUnder(area, beforeZoom, anchor);
    sendWheel(viewport, anchor, 120);
    const double afterZoom = zoomFactor(zoom);
    QVERIFY2(afterZoom > beforeZoom,
             qPrintable(QStringLiteral("%1 -> %2").arg(beforeZoom).arg(afterZoom)));
    QVERIFY2(withinAPixel(before, documentPointUnder(area, afterZoom, anchor)),
             "the wheel keeps the document point under the pointer");

    // Zooming out anchors at the pane centre.
    const QPointF centre = QPointF(viewport->rect().center());
    const QPointF centreBefore = documentPointUnder(area, afterZoom, centre);
    sendWheel(viewport, centre, -120);
    const double outZoom = zoomFactor(zoom);
    QVERIFY(outZoom < afterZoom);
    QVERIFY2(withinAPixel(centreBefore, documentPointUnder(area, outZoom, centre)),
             "zooming out keeps the document point at the viewport centre");

    dialog.reject();
}

// The -/+ buttons and the drop-down have no pointer, so they anchor at the
// viewport centre (#840).
void FilterGalleryTest::buttonsAndDropdownAnchorAtTheCentre()
{
    QVERIFY(window_->newDocument(QStringLiteral("Zoom centre"), 400, 400, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    pictura::FilterGalleryDialog dialog(window_->activeView());
    dialog.resize(900, 600);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));

    auto* zoom = dialog.findChild<QComboBox*>(QStringLiteral("galleryZoom"));
    auto* area = dialog.findChild<QScrollArea*>(QStringLiteral("galleryPreview"));
    auto* zoomIn = dialog.findChild<QToolButton*>(QStringLiteral("galleryZoomIn"));
    auto* zoomOut = dialog.findChild<QToolButton*>(QStringLiteral("galleryZoomOut"));
    QVERIFY(zoom != nullptr);
    QVERIFY(area != nullptr);
    QVERIFY(zoomIn != nullptr);
    QVERIFY(zoomOut != nullptr);
    const int preset = zoom->findText(QStringLiteral("200%"));
    QVERIFY(preset >= 0);
    QMetaObject::invokeMethod(zoom, "activated", Qt::DirectConnection, Q_ARG(int, preset));
    QCOMPARE(zoom->currentText(), QStringLiteral("200%"));

    QScrollBar* h = area->horizontalScrollBar();
    QScrollBar* v = area->verticalScrollBar();
    QVERIFY(h->maximum() > 0);
    QVERIFY(v->maximum() > 0);
    panPreview(area, QPoint(h->maximum() / 3, v->maximum() / 3));

    const QPointF centre = QPointF(area->viewport()->rect().center());
    const QPointF before = documentPointUnder(area, zoomFactor(zoom), centre);

    QTest::mouseClick(zoomIn, Qt::LeftButton);
    QVERIFY(zoomFactor(zoom) > 2.0);
    QVERIFY2(withinAPixel(before, documentPointUnder(area, zoomFactor(zoom), centre)),
             "the + button keeps the centre");

    QTest::mouseClick(zoomOut, Qt::LeftButton);
    QCOMPARE(zoom->currentText(), QStringLiteral("200%"));
    QVERIFY2(withinAPixel(before, documentPointUnder(area, zoomFactor(zoom), centre)),
             "the - button keeps the centre");

    const int wide = zoom->findText(QStringLiteral("400%"));
    QVERIFY(wide >= 0);
    QMetaObject::invokeMethod(zoom, "activated", Qt::DirectConnection, Q_ARG(int, wide));
    QCOMPARE(zoom->currentText(), QStringLiteral("400%"));
    QVERIFY2(withinAPixel(before, documentPointUnder(area, zoomFactor(zoom), centre)),
             "the drop-down keeps the centre");

    dialog.reject();
}

// Clicking a parameter's slider activates its value box, so Up/Down adjust it.
void FilterGalleryTest::sliderClickFocusesValueBox()
{
    pictura::PictureView* view = window_->activeView();
    pictura::FilterGalleryDialog dialog(view);
    dialog.selectFilter(QStringLiteral("grain"));
    dialog.show();
    dialog.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&dialog));

    auto* slider = dialog.findChild<QSlider*>();
    auto* spin = dialog.findChild<QDoubleSpinBox*>();
    QVERIFY(slider != nullptr);
    QVERIFY(spin != nullptr);
    slider->setSliderDown(true);
    QVERIFY2(spin->hasFocus(), "clicking the slider focuses the value box");
    slider->setSliderDown(false);

    dialog.reject();
}

// A small scroll stays inside the cached pan margin: the pane keeps the
// already-filtered pixels and the debounce re-filters nothing (#452).
void FilterGalleryTest::panReusesTheCachedPreview()
{
    QVERIFY(window_->newDocument(QStringLiteral("Pan cache"), 600, 600, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    pictura::PictureView* view = window_->activeView();
    pictura::FilterGalleryDialog dialog(view);
    while (dialog.effects().size() > 1) {
        dialog.deleteEffect();
    }
    dialog.selectFilter(QStringLiteral("mosaic-tiles"));
    dialog.resize(900, 600);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    auto* zoom = dialog.findChild<QComboBox*>(QStringLiteral("galleryZoom"));
    auto* area = dialog.findChild<QScrollArea*>(QStringLiteral("galleryPreview"));
    QVERIFY(zoom != nullptr);
    QVERIFY(area != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(!dialog.previewImage().isNull(), 3000);
    const QRect fitRegion = dialog.previewRegion();

    const int preset = zoom->findText(QStringLiteral("200%"));
    QVERIFY(preset >= 0);
    QMetaObject::invokeMethod(zoom, "activated", Qt::DirectConnection, Q_ARG(int, preset));
    QCOMPARE(zoom->currentText(), QStringLiteral("200%"));
    QTRY_VERIFY_WITH_TIMEOUT(dialog.previewRegion() != fitRegion, 3000);
    const QRect cached = dialog.previewRegion();
    const qint64 cachedKey = dialog.previewImage().cacheKey();

    QScrollBar* h = area->horizontalScrollBar();
    QScrollBar* v = area->verticalScrollBar();
    QVERIFY(h->maximum() > 0);
    QVERIFY(v->maximum() > 0);
    // Less than the quarter-viewport pan margin on each side.
    h->setValue(h->value() + 24);
    v->setValue(v->value() + 24);
    const QSize doc(view->document_width(), view->document_height());
    const QRect visible = visibleDocumentRect(area, zoomFactor(zoom), doc);
    QVERIFY(!visible.isEmpty());
    QVERIFY2(cached.contains(visible), "the cached copy covers the panned pane");
    // The debounce fires nothing: the same bitmap is still cached.
    QTest::qWait(300);
    QCOMPARE(dialog.previewRegion(), cached);
    QCOMPARE(dialog.previewImage().cacheKey(), cachedKey);
    dialog.reject();
}

// A scroll past the pan margin renders a new copy after the debounce.
void FilterGalleryTest::panPastTheMarginRefilters()
{
    QVERIFY(window_->newDocument(QStringLiteral("Pan past"), 600, 600, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    pictura::PictureView* view = window_->activeView();
    pictura::FilterGalleryDialog dialog(view);
    while (dialog.effects().size() > 1) {
        dialog.deleteEffect();
    }
    dialog.selectFilter(QStringLiteral("mosaic-tiles"));
    dialog.resize(900, 600);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    auto* zoom = dialog.findChild<QComboBox*>(QStringLiteral("galleryZoom"));
    auto* area = dialog.findChild<QScrollArea*>(QStringLiteral("galleryPreview"));
    QVERIFY(zoom != nullptr);
    QVERIFY(area != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(!dialog.previewImage().isNull(), 3000);
    const QRect fitRegion = dialog.previewRegion();
    const int preset = zoom->findText(QStringLiteral("200%"));
    QVERIFY(preset >= 0);
    QMetaObject::invokeMethod(zoom, "activated", Qt::DirectConnection, Q_ARG(int, preset));
    QCOMPARE(zoom->currentText(), QStringLiteral("200%"));
    QTRY_VERIFY_WITH_TIMEOUT(dialog.previewRegion() != fitRegion, 3000);
    const QRect cached = dialog.previewRegion();
    const qint64 cachedKey = dialog.previewImage().cacheKey();

    QScrollBar* h = area->horizontalScrollBar();
    QVERIFY(h->maximum() > 0);
    h->setValue(h->maximum());
    QTRY_VERIFY_WITH_TIMEOUT(dialog.previewRegion() != cached, 3000);
    QVERIFY(dialog.previewImage().cacheKey() != cachedKey);
    const QSize doc(view->document_width(), view->document_height());
    const QRect visible = visibleDocumentRect(area, zoomFactor(zoom), doc);
    QVERIFY(!visible.isEmpty());
    QVERIFY2(dialog.previewRegion().contains(visible),
             "the re-filtered copy covers the panned pane");
    dialog.reject();
}

// A zoom change discards the cached copy, even where the new region would fit
// inside the old one.
void FilterGalleryTest::zoomChangeRefiltersTheCache()
{
    QVERIFY(window_->newDocument(QStringLiteral("Zoom cache"), 600, 600, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    pictura::PictureView* view = window_->activeView();
    pictura::FilterGalleryDialog dialog(view);
    while (dialog.effects().size() > 1) {
        dialog.deleteEffect();
    }
    dialog.selectFilter(QStringLiteral("mosaic-tiles"));
    dialog.resize(900, 600);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    auto* zoom = dialog.findChild<QComboBox*>(QStringLiteral("galleryZoom"));
    auto* area = dialog.findChild<QScrollArea*>(QStringLiteral("galleryPreview"));
    QVERIFY(zoom != nullptr);
    QVERIFY(area != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(!dialog.previewImage().isNull(), 3000);
    const QRect fitRegion = dialog.previewRegion();
    const int preset = zoom->findText(QStringLiteral("200%"));
    QVERIFY(preset >= 0);
    QMetaObject::invokeMethod(zoom, "activated", Qt::DirectConnection, Q_ARG(int, preset));
    QCOMPARE(zoom->currentText(), QStringLiteral("200%"));
    QTRY_VERIFY_WITH_TIMEOUT(dialog.previewRegion() != fitRegion, 3000);
    const QRect cached = dialog.previewRegion();

    const int wider = zoom->findText(QStringLiteral("400%"));
    QVERIFY(wider >= 0);
    QMetaObject::invokeMethod(zoom, "activated", Qt::DirectConnection, Q_ARG(int, wider));
    QCOMPARE(zoom->currentText(), QStringLiteral("400%"));
    QTRY_VERIFY_WITH_TIMEOUT(dialog.previewRegion() != cached, 3000);
    const QSize doc(view->document_width(), view->document_height());
    const QRect visible = visibleDocumentRect(area, zoomFactor(zoom), doc);
    QVERIFY(!visible.isEmpty());
    QVERIFY2(dialog.previewRegion().contains(visible),
             "the re-filtered copy covers the pane at the new scale");
    dialog.reject();
}

void FilterGalleryTest::coloredPencilBackground()
{
    auto* colors = window_->findChild<pictura::ColorState*>();
    QVERIFY(colors);
    colors->setBackground(QColor(12, 34, 56));
    pictura::FilterGalleryDialog dialog(window_->activeView(), window_.get(), colors->background());
    dialog.setEffects({{QStringLiteral("cutout"), {4, 4, 2}, true}});
    dialog.selectFilter(QStringLiteral("colored-pencil"));
    QCOMPARE(dialog.effects().last().values, (QList<double>{4, 8, 25, 1, 12, 34, 56}));
    dialog.show();
    QTRY_VERIFY(!dialog.previewImage().isNull());
    const QImage preview = dialog.previewImage();
    const QRect region = dialog.previewRegion();
    const QImage directPreview = pictura::filter_gallery_preview(
        *window_->activeView(), {QStringLiteral("colored-pencil-rgb")}, {4, 8, 25, 1, 12, 34, 56},
        region.x(), region.y(), region.width(), region.height(),
        std::min(1.0, dialog.devicePixelRatioF()));
    QCOMPARE(preview, directPreview);
    QVERIFY(dialog.commit() == pictura::FilterGalleryDialog::CommitResult::Applied);
    const QImage gallery = window_->activeView()->image();
    QVERIFY(!preview.isNull());
    QVERIFY(window_->activeView()->undo());
    QVERIFY(pictura::apply_filter_params(*window_->activeView(), QStringLiteral("colored-pencil"),
                                         {4, 8, 25, 1, 12, 34, 56}));
    QCOMPARE(window_->activeView()->image(), gallery);
}

void FilterGalleryTest::coloredPencilFreshSession()
{
    auto* colors = window_->findChild<pictura::ColorState*>();
    QVERIFY(colors);
    colors->setBackground(QColor(12, 34, 56));
    {
        pictura::FilterGalleryDialog first(window_->activeView(), window_.get(), colors->background());
        first.setEffects({{QStringLiteral("cutout"), {4, 4, 2}, true}});
        first.selectFilter(QStringLiteral("colored-pencil"));
        QVERIFY(first.commit() == pictura::FilterGalleryDialog::CommitResult::Applied);
    }
    colors->setBackground(QColor(65, 43, 21));
    pictura::FilterGalleryDialog next(window_->activeView(), window_.get(), colors->background());
    QCOMPARE(next.effects().last().values.mid(4), (QList<double>{65, 43, 21}));
    next.addEffect();
    QCOMPARE(next.effects().last().values.mid(4), (QList<double>{65, 43, 21}));
    next.show();
    QTRY_VERIFY(!next.previewImage().isNull());
    QVERIFY(next.commit() == pictura::FilterGalleryDialog::CommitResult::Applied);
}

void FilterGalleryTest::coloredPencilThumbnailUsesBackground()
{
    auto* view = window_->activeView();
    QVERIFY(view);
    QVERIFY(pictura::apply_filter_params(*view, QStringLiteral("clouds"), {}));
    const int width = view->document_width();
    const int height = view->document_height();
    const QImage unfiltered = pictura::filter_gallery_preview(*view, {}, {}, 0, 0, width, height, 1.0);
    const QImage sample = pictura::FilterGalleryDialog::thumbnailSample(unfiltered);
    QVERIFY(!sample.isNull());
    QByteArray rgba;
    for (int y = 0; y < sample.height(); ++y) {
        rgba.append(reinterpret_cast<const char*>(sample.constScanLine(y)), sample.width() * 4);
    }
    const double scale = std::max(double(sample.width()) / width, double(sample.height()) / height);
    const QList<double> colored{4, 8, 25, 1, 12, 34, 56};
    const QImage expected = pictura::filter_thumbnail(
        rgba, sample.width(), sample.height(), QStringLiteral("colored-pencil"), colored, scale);
    const QImage white = pictura::filter_thumbnail(
        rgba, sample.width(), sample.height(), QStringLiteral("colored-pencil"), {}, scale);
    QVERIFY(!expected.isNull());
    QVERIFY(expected != white);
    pictura::FilterGalleryDialog dialog(view, window_.get(), QColor(12, 34, 56));
    auto* thumb = dialog.findChild<QToolButton*>(QStringLiteral("galleryThumb:colored-pencil"));
    QVERIFY(thumb);
    QTRY_VERIFY_WITH_TIMEOUT(!thumb->icon().isNull(), 3000);
    const QImage shown = thumb->icon().pixmap(sample.size()).toImage()
                             .convertToFormat(QImage::Format_RGBA8888);
    const QImage expectedIcon = QPixmap::fromImage(expected).toImage()
                                    .convertToFormat(QImage::Format_RGBA8888);
    QCOMPARE(shown, expectedIcon);
}

PICTURA_QT_TEST_MAIN(FilterGalleryTest)
#include "tst_filter_gallery.moc"
