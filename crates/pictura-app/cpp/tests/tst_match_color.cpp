// Image > Adjustments > Match Color (#352): the menu row goes live, the
// dialog's statistics transfer commits one "Match Color" state, Cancel
// restores the layer exactly, a second document feeds the Source combo, and
// Save/Load Statistics round-trips.

#include <QtTest/QtTest>

#include "canvas_ruler.h"
#include "color_range_dialog.h"
#include "commands.h"
#include "frame.h"
#include "icons.h"
#include "image_view.h"
#include "match_color_dialog.h"
#include "panels/info_panel.h"
#include "replace_color_dialog.h"
#include "tools.h"

#include "api/view_bridge.h"

#include <QtCore/QBuffer>
#include <QtCore/QByteArray>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtGui/QAction>
#include <QtGui/QMouseEvent>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QSlider>
#include <QtWidgets/QSpinBox>

#include "qt_test_support.h"

class MatchColorTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void rowIsEnabledWithEllipsis();
    void canvasFeedback();
    void tiledSourceClickKeepsTarget();
    void preservesOpenColorDialogs();
    void cancelRestoresExactly();
    void neutralizeCommitsOneStateAndUndoRestores();
    void secondDocumentFeedsTheSource();
    void dialogLayout();
    void sourceFeedback();
    void slidersAreLaidOutWithTheirFields();
    void ignoreSelectionSpansTheWholeLayer();
    void statisticsRoundTripThroughSaveLoad();

private:
    bool openImage(const QColor& color, const QString& name);
    QAction* leaf() const;
    QList<pictura::MatchColorDialog::Source> sources() const;

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
    QTemporaryDir dir_;
    pictura::PictureView* view_ = nullptr;
};

void MatchColorTest::initTestCase()
{
    QVERIFY(stateHome_.isValid() && dir_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void MatchColorTest::cleanup()
{
    while (window_->activeDocumentIndex() >= 0) {
        window_->closeDocument(window_->activeDocumentIndex(), false);
    }
    view_ = nullptr;
}

bool MatchColorTest::openImage(const QColor& color, const QString& name)
{
    QImage image(20, 20, QImage::Format_RGB32);
    image.fill(color);
    const QString path = dir_.filePath(name);
    if (!image.save(path) || !window_->openDocumentAtPath(path)) {
        return false;
    }
    QCoreApplication::processEvents();
    view_ = window_->activeView();
    return view_ != nullptr;
}

QAction* MatchColorTest::leaf() const
{
    return window_->registry()->action(pictura::commandIdForPath(
        {QStringLiteral("Image"), QStringLiteral("Adjustments"), QStringLiteral("Match Color")}));
}

QList<pictura::MatchColorDialog::Source> MatchColorTest::sources() const
{
    QList<pictura::MatchColorDialog::Source> out;
    for (int i = 0; i < window_->documentCount(); ++i) {
        if (window_->viewAt(i) && window_->viewAt(i) != view_) {
            out.append({window_->documentName(i), window_->viewAt(i)});
        }
    }
    return out;
}

void MatchColorTest::rowIsEnabledWithEllipsis()
{
    QAction* action = leaf();
    QVERIFY(action);
    window_->registry()->refresh();
    QVERIFY(!action->isEnabled());
    QVERIFY(openImage(QColor(100, 150, 200), QStringLiteral("target.png")));
    QVERIFY(action->isEnabled());
    QCOMPARE(action->text(), QStringLiteral("Match Color…"));
}

void MatchColorTest::canvasFeedback()
{
    window_->resize(900, 700);
    window_->show();
    QVERIFY(openImage(QColor(200, 60, 60), QStringLiteral("feedback.png")));
    auto* canvas = window_->imageView();
    auto* tools = window_->findChild<pictura::ToolController*>();
    auto* info = window_->findChild<pictura::InfoPanel*>();
    QVERIFY(canvas && tools && info && leaf() && leaf()->isEnabled());
    canvas->setMeasureUnit(pictura::RulerUnit::Pixels, false);
    const auto previous = tools->activeTool();
    tools->setActiveTool(pictura::ToolId::Hand);
    QVERIFY(canvas->panEnabled());
    const auto handCursor = canvas->cursor();
    const auto& eyedropper = pictura::toolInfo(pictura::ToolId::Eyedropper);
    const int history = view_->history_count();
    const QRgb original = view_->composite_argb(5, 5);
    const auto showsRed = [info](QRgb pixel) {
        return info->colorBlockTextForTest().contains(QStringLiteral("R : %1").arg(qRed(pixel)));
    };

    for (bool commit : {false, true}) {
        info->setCursorPosition({-1, -1});
        bool sampled = false;
        QTimer driver;
        connect(&driver, &QTimer::timeout, this, [&] {
            pictura::MatchColorDialog* dialog = nullptr;
            for (auto* widget : QApplication::topLevelWidgets()) {
                if (!widget->isVisible()) continue;
                dialog = qobject_cast<pictura::MatchColorDialog*>(widget);
                if (dialog) break;
            }
            if (!dialog) return;
            driver.stop();
            // Always finish the nested dialog loop, even if an assertion fails.
            const auto inspect = [&] {
                QVERIFY(tools->canvasSamplerActive());
                QCOMPARE(tools->activeTool(), pictura::ToolId::Hand);
                QVERIFY(!canvas->panEnabled());
                QVERIFY(canvas->cursor() == pictura::cursor(QStringLiteral("tool.eyedropper"),
                                                            eyedropper.hotspotX, eyedropper.hotspotY));
                const QPointF point = canvas->imageToWidget({5.5, 5.5});
                QMouseEvent move(QEvent::MouseMove, point, canvas->mapToGlobal(point),
                                 Qt::NoButton, Qt::NoButton, Qt::NoModifier);
                QCoreApplication::sendEvent(canvas, &move);
                QCOMPARE(info->positionTextForTest(), QStringLiteral("5, 5"));
                QVERIFY(showsRed(original));
                const QPointF sample = canvas->imageToWidget({8.5, 8.5});
                for (auto type : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease}) {
                    const auto held = type == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton;
                    QMouseEvent click(type, sample, canvas->mapToGlobal(sample), Qt::LeftButton,
                                      held, Qt::NoModifier);
                    QCoreApplication::sendEvent(canvas, &click);
                }
                QCOMPARE(info->positionTextForTest(), QStringLiteral("8, 8"));
                QCOMPARE(view_->history_count(), history);
                auto* neutral = dialog->findChild<QCheckBox*>(QStringLiteral("matchColorNeutralize"));
                auto* preview = dialog->findChild<QCheckBox*>(QStringLiteral("matchColorPreview"));
                QVERIFY(neutral && preview);
                neutral->setChecked(true);
                const QRgb adjusted = view_->composite_argb(5, 5);
                QVERIFY(qRed(adjusted) != qRed(original));
                QVERIFY(showsRed(adjusted));
                preview->setChecked(false);
                QVERIFY(showsRed(original));
                preview->setChecked(true);
                QVERIFY(showsRed(adjusted));
                sampled = true;
            };
            inspect();
            if (commit && sampled) dialog->accept();
            else dialog->reject();
        });
        driver.start(10);
        leaf()->trigger();
        QVERIFY(sampled);
        QVERIFY(!tools->canvasSamplerActive());
        QCOMPARE(tools->activeTool(), pictura::ToolId::Hand);
        QVERIFY(canvas->panEnabled());
        QVERIFY(canvas->cursor() == handCursor);
        QCOMPARE(view_->history_count(), history + int(commit));
        QVERIFY(showsRed(view_->composite_argb(5, 5)));
    }
    tools->setActiveTool(previous);
    window_->hide();
}

void MatchColorTest::tiledSourceClickKeepsTarget()
{
    window_->resize(1100, 700);
    window_->show();
    QVERIFY(openImage(QColor(200, 60, 60), QStringLiteral("source.png")));
    auto* source = view_;
    QVERIFY(openImage(QColor(60, 60, 220), QStringLiteral("target.png")));
    auto* target = view_;
    auto* registry = window_->registry();
    registry->refresh();
    auto* tile = registry->action(QStringLiteral("window.arrange.tile.all.vertically"));
    QVERIFY(tile && tile->isEnabled());
    tile->trigger();
    window_->setActiveDocumentIndex(1);
    QCoreApplication::processEvents();
    auto* otherCanvas = window_->canvasAt(0);
    QVERIFY(otherCanvas && otherCanvas->isVisible());
    QCOMPARE(window_->viewForCanvas(otherCanvas), source);
    QCOMPARE(window_->activeView(), target);
    QVERIFY(window_->imageView()->isVisible());
    const int targetHistory = target->history_count();
    const int sourceHistory = source->history_count();
    const QRgb targetPixel = target->composite_argb(5, 5);
    const QRgb sourcePixel = source->composite_argb(5, 5);

    bool clicked = false;
    QTimer driver;
    connect(&driver, &QTimer::timeout, this, [&] {
        auto* dialog = window_->findChild<pictura::MatchColorDialog*>();
        if (!dialog || !dialog->isVisible()) return;
        driver.stop();
        auto* combo = dialog->findChild<QComboBox*>(QStringLiteral("matchColorSource"));
        if (combo && combo->count() == 3) {
            combo->setCurrentIndex(2);
            QTest::mouseClick(otherCanvas, Qt::LeftButton, Qt::NoModifier,
                              otherCanvas->imageToWidget({5.5, 5.5}).toPoint());
            clicked = true;
        }
        dialog->accept();
    });
    registry->refresh();
    QVERIFY(leaf() && leaf()->isEnabled());
    driver.start(10);
    leaf()->trigger();
    QVERIFY(clicked);
    QCOMPARE(window_->activeView(), target);
    QCOMPARE(target->history_count(), targetHistory + 1);
    QVERIFY(qRed(target->composite_argb(5, 5)) > qRed(targetPixel));
    QCOMPARE(source->history_count(), sourceHistory);
    QCOMPARE(source->composite_argb(5, 5), sourcePixel);
    window_->hide();
}

void MatchColorTest::preservesOpenColorDialogs()
{
    QVERIFY(openImage(QColor(100, 150, 200), QStringLiteral("sampler.png")));
    auto* registry = window_->registry();
    const auto match = pictura::commandIdForPath(
        {QStringLiteral("Image"), QStringLiteral("Adjustments"), QStringLiteral("Match Color")});
    auto* tools = window_->findChild<pictura::ToolController*>();
    QVERIFY(tools && leaf() && leaf()->isEnabled());
    const int history = view_->history_count();
    for (bool range : {false, true}) {
        const auto id = range
            ? pictura::commandIdForPath({QStringLiteral("Select"), QStringLiteral("Color Range…")})
            : pictura::commandIdForPath({QStringLiteral("Image"), QStringLiteral("Adjustments"),
                                         QStringLiteral("Replace Color")});
        QVERIFY(registry->dispatch(id));
        QPointer<QDialog> dialog = window_->findChild<QDialog*>(
            range ? QStringLiteral("colorRangeDialog") : QStringLiteral("replaceColorDialog"));
        QVERIFY(dialog && dialog->isVisible() && tools->canvasSamplerActive());
        auto* fuzziness = dialog->findChild<QSpinBox*>(
            range ? QStringLiteral("colorRangeFuzziness") : QStringLiteral("replaceColorFuzziness"));
        QVERIFY(fuzziness);
        fuzziness->setValue(73);
        if (range) {
            auto* mode = dialog->findChild<QComboBox*>(QStringLiteral("colorRangeSelect"));
            QVERIFY(mode);
            mode->setCurrentIndex(mode->findData(8));
            QVERIFY(!tools->canvasSamplerActive());
        }
        registry->refresh();
        QVERIFY(!leaf()->isEnabled());

        // Dispatch bypasses action enablement. Close an unexpected nested dialog on failure.
        bool opened = false;
        QTimer driver;
        connect(&driver, &QTimer::timeout, this, [&] {
            if (auto* unexpected = window_->findChild<pictura::MatchColorDialog*>()) {
                opened = true;
                unexpected->reject();
            }
        });
        driver.start(10);
        QVERIFY(registry->dispatch(match));
        driver.stop();
        QVERIFY(!opened);
        QVERIFY(dialog && dialog->isVisible());
        QCOMPARE(fuzziness->value(), 73);
        if (range) {
            auto* mode = dialog->findChild<QComboBox*>(QStringLiteral("colorRangeSelect"));
            mode->setCurrentIndex(mode->findData(0));
        }
        QVERIFY(tools->canvasSamplerActive());
        emit window_->imageView()->mousePressed(QPointF(5, 5), Qt::LeftButton, 0);
        const auto samples = range
            ? qobject_cast<pictura::ColorRangeDialog*>(dialog.data())->samplesString()
            : qobject_cast<pictura::ReplaceColorDialog*>(dialog.data())->samplesString();
        QVERIFY(samples.startsWith(QStringLiteral("5,5,")));
        QCOMPARE(view_->history_count(), history);
        dialog->reject();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        registry->refresh();
        QVERIFY(leaf()->isEnabled());
    }
}

void MatchColorTest::cancelRestoresExactly()
{
    QVERIFY(openImage(QColor(200, 60, 60), QStringLiteral("cast.png")));
    const QRgb before = view_->composite_argb(5, 5);
    const int history = view_->history_count();
    {
        pictura::MatchColorDialog dialog(view_, window_->imageView(), sources());
        dialog.findChild<QCheckBox*>(QStringLiteral("matchColorNeutralize"))
            ->setChecked(true);
        QVERIFY(view_->composite_argb(5, 5) != before);
        dialog.reject();
    }
    QCOMPARE(view_->composite_argb(5, 5), before);
    QCOMPARE(view_->history_count(), history);
}

void MatchColorTest::neutralizeCommitsOneStateAndUndoRestores()
{
    QVERIFY(openImage(QColor(200, 60, 60), QStringLiteral("cast.png")));
    const QRgb before = view_->composite_argb(5, 5);
    const int history = view_->history_count();
    pictura::MatchColorDialog dialog(view_, window_->imageView(), sources());
    dialog.findChild<QCheckBox*>(QStringLiteral("matchColorNeutralize"))
        ->setChecked(true);
    dialog.accept();
    // A gray-world pull: the cast is gone, so the channels equalize.
    const QRgb after = view_->composite_argb(5, 5);
    QVERIFY(qRed(after) != qRed(before));
    QCOMPARE(qRed(after), qGreen(after));
    QCOMPARE(view_->history_count(), history + 1);
    QCOMPARE(view_->history_label(view_->history_index()), QStringLiteral("Match Color"));
    QVERIFY(view_->undo());
    QCOMPARE(view_->composite_argb(5, 5), before);
}

void MatchColorTest::secondDocumentFeedsTheSource()
{
    QVERIFY(openImage(QColor(200, 60, 60), QStringLiteral("red.png")));
    pictura::PictureView* red = view_;
    QVERIFY(openImage(QColor(60, 60, 220), QStringLiteral("blue.png")));
    const QRgb before = view_->composite_argb(5, 5);
    const int history = view_->history_count();

    pictura::MatchColorDialog dialog(view_, window_->imageView(), sources());
    auto* source = dialog.findChild<QComboBox*>(QStringLiteral("matchColorSource"));
    auto* layer = dialog.findChild<QComboBox*>(QStringLiteral("matchColorLayer"));
    QVERIFY(source && layer);
    // "None", "Loaded Statistics", then one entry per other open document.
    QCOMPARE(source->count(), 3);
    QCOMPARE(source->itemText(2), QStringLiteral("red.png"));
    source->setCurrentIndex(2);
    // A real source lists its layers, "Merged" first.
    QVERIFY(layer->isEnabled());
    QVERIFY(layer->count() >= 1);
    QCOMPARE(layer->itemText(0), QStringLiteral("Merged"));
    dialog.accept();

    // The blue target is pulled toward the red source's mean.
    const QRgb after = view_->composite_argb(5, 5);
    QVERIFY(qRed(after) > qRed(before));
    QVERIFY(qBlue(after) < qBlue(before));
    QCOMPARE(view_->history_count(), history + 1);
    QCOMPARE(view_->history_label(view_->history_index()), QStringLiteral("Match Color"));
    QVERIFY(view_->undo());
    QCOMPARE(view_->composite_argb(5, 5), before);
    QVERIFY(red);
}

void MatchColorTest::dialogLayout()
{
    QVERIFY(openImage(QColor(200, 60, 60), QStringLiteral("cast.png")));
    QVERIFY(view_->set_layer_name(0, QStringLiteral("Layer 0")));
    pictura::MatchColorDialog dialog(view_, window_->imageView(), sources());
    dialog.show();
    auto* target = dialog.findChild<QLabel*>(QStringLiteral("matchColorTarget"));
    auto* destination = dialog.findChild<QGroupBox*>(QStringLiteral("matchColorDestination"));
    auto* options = dialog.findChild<QGroupBox*>(QStringLiteral("matchColorOptions"));
    auto* statistics = dialog.findChild<QGroupBox*>(QStringLiteral("matchColorStatistics"));
    auto* buttons = dialog.findChild<QDialogButtonBox*>();
    auto* preview = dialog.findChild<QCheckBox*>(QStringLiteral("matchColorPreview"));
    auto* slider = dialog.findChild<QSlider*>(QStringLiteral("matchColorFadeSlider"));
    QVERIFY(target && destination && options && statistics && buttons && preview && slider);
    QCOMPARE(target->text(), QStringLiteral("cast.png (Layer 0, RGB/8)"));
    QVERIFY(destination->isAncestorOf(options));
    QCOMPARE(buttons->orientation(), Qt::Vertical);
    const int initialWidth = slider->width();
    for (int extra : {0, 120}) {
        dialog.resize(dialog.size() + QSize(extra, extra));
        QCoreApplication::processEvents();
        QVERIFY(destination->geometry().bottom() < statistics->y());
        QVERIFY(destination->geometry().right() < buttons->x());
        QVERIFY(buttons->geometry().bottom() < preview->y());
        QVERIFY(statistics->geometry().right() < preview->x());
    }
    QVERIFY(slider->width() > initialWidth);
    dialog.reject();
}

void MatchColorTest::sourceFeedback()
{
    QVERIFY(openImage(Qt::red, QStringLiteral("source.png")));
    QVERIFY(view_->select_rect(2, 2, 6, 6, QStringLiteral("new"), 0.0));
    const QString patch = view_->layer_via_copy(view_->active_layer_path());
    QVERIFY(!patch.isEmpty());
    QVERIFY(view_->set_layer_name_path(patch, QStringLiteral("Patch")));
    QVERIFY(openImage(Qt::blue, QStringLiteral("target.png")));
    pictura::MatchColorDialog dialog(view_, window_->imageView(), sources());
    auto* source = dialog.findChild<QComboBox*>(QStringLiteral("matchColorSource"));
    auto* layer = dialog.findChild<QComboBox*>(QStringLiteral("matchColorLayer"));
    auto* image = dialog.findChild<QLabel*>(QStringLiteral("matchColorThumbnail"));
    auto* useSource = dialog.findChild<QCheckBox*>(QStringLiteral("matchColorUseSourceSelection"));
    auto* useTarget = dialog.findChild<QCheckBox*>(QStringLiteral("matchColorUseTargetSelection"));
    auto* ignore = dialog.findChild<QCheckBox*>(QStringLiteral("matchColorIgnoreSelection"));
    QVERIFY(source && layer && image && useSource && useTarget && ignore);
    const auto center = [image]() {
        const auto thumb = image->pixmap().toImage();
        return thumb.pixelColor(thumb.rect().center());
    };
    QVERIFY(!layer->isEnabled());
    QCOMPARE(layer->currentText(), view_->layer_name(0));
    QVERIFY(!(source->model()->index(1, 0).flags() & Qt::ItemIsEnabled));
    QVERIFY(!useSource->isEnabled() && !useTarget->isEnabled() && !ignore->isEnabled());
    QVERIFY(center().blue() > center().red());
    source->setCurrentIndex(2);
    QVERIFY(layer->isEnabled() && useSource->isEnabled());
    QVERIFY(center().red() > center().blue());
    useSource->setChecked(true);
    const int patchIndex = layer->findText(QStringLiteral("Patch"));
    QVERIFY(patchIndex > 0);
    layer->setCurrentIndex(patchIndex);
    QVERIFY(!image->pixmap().isNull());
    QCOMPARE(center().alpha(), 0);
    const auto patchImage = image->pixmap().toImage();
    QCOMPARE(patchImage.pixelColor(patchImage.width() / 4, patchImage.height() / 4), QColor(Qt::red));
    source->setCurrentIndex(0);
    QVERIFY(!layer->isEnabled() && !useSource->isEnabled());
    QVERIFY(!useSource->isChecked());
    QVERIFY(center().blue() > center().red());
    dialog.reject();
}

void MatchColorTest::slidersAreLaidOutWithTheirFields()
{
    QVERIFY(openImage(QColor(200, 60, 60), QStringLiteral("cast.png")));
    pictura::MatchColorDialog dialog(view_, window_->imageView(), sources());
    dialog.show();
    // Each slider is parented into the dialog's layout and moves its field.
    struct {
        const char* slider;
        const char* spin;
    } rows[] = {
        {"matchColorLuminanceSlider", "matchColorLuminance"},
        {"matchColorColorIntensitySlider", "matchColorColorIntensity"},
        {"matchColorFadeSlider", "matchColorFade"},
    };
    for (const auto& row : rows) {
        auto* slider = dialog.findChild<QSlider*>(QString::fromUtf8(row.slider));
        auto* spin = dialog.findChild<QSpinBox*>(QString::fromUtf8(row.spin));
        QVERIFY(slider && spin);
        QVERIFY(slider->parentWidget() != nullptr);
        QVERIFY(slider->y() >= spin->geometry().bottom());
        QVERIFY(slider->width() > spin->width());
        QCOMPARE(slider->value(), spin->value());
        slider->setValue(spin->value() + 1);
        QCOMPARE(spin->value(), slider->value());
    }
}

void MatchColorTest::ignoreSelectionSpansTheWholeLayer()
{
    QVERIFY(openImage(QColor(200, 60, 60), QStringLiteral("cast.png")));
    QVERIFY(view_->select_rect(2, 2, 6, 6, QStringLiteral("new"), 0.0));
    const QRgb insideBefore = view_->composite_argb(5, 5);
    const QRgb outsideBefore = view_->composite_argb(15, 15);
    {
        // Unchecked, the adjustment is confined to the selection.
        pictura::MatchColorDialog dialog(view_, window_->imageView(), sources());
        dialog.findChild<QCheckBox*>(QStringLiteral("matchColorNeutralize"))
            ->setChecked(true);
        dialog.accept();
    }
    const QRgb insideConfined = view_->composite_argb(5, 5);
    const QRgb outsideConfined = view_->composite_argb(15, 15);
    QVERIFY(insideConfined != insideBefore);
    QCOMPARE(outsideConfined, outsideBefore);
    QVERIFY(view_->undo());
    QCOMPARE(view_->composite_argb(5, 5), insideBefore);

    {
        // Checked, "Ignore Selection When Applying Adjustment" spans the layer.
        pictura::MatchColorDialog dialog(view_, window_->imageView(), sources());
        auto* ignore = dialog.findChild<QCheckBox*>(QStringLiteral("matchColorIgnoreSelection"));
        auto* target = dialog.findChild<QCheckBox*>(QStringLiteral("matchColorUseTargetSelection"));
        QVERIFY(ignore && ignore->isEnabled() && target && target->isEnabled());
        ignore->setChecked(true);
        dialog.findChild<QCheckBox*>(QStringLiteral("matchColorNeutralize"))
            ->setChecked(true);
        dialog.accept();
    }
    QVERIFY(view_->composite_argb(5, 5) != insideBefore);
    QVERIFY(view_->composite_argb(15, 15) != outsideBefore);
    QVERIFY(view_->undo());
    QCOMPARE(view_->composite_argb(15, 15), outsideBefore);
}

void MatchColorTest::statisticsRoundTripThroughSaveLoad()
{
    const QList<double> stats = {1.5, -2.25, 3.125, 4.0, -5.75, 6.0625};
    QByteArray bytes;
    {
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::WriteOnly);
        QVERIFY(pictura::MatchColorDialog::writeStatistics(&buffer, stats));
    }
    QList<double> read;
    {
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::ReadOnly);
        read = pictura::MatchColorDialog::readStatistics(&buffer);
    }
    QCOMPARE(read.size(), 6);
    QCOMPARE(read, stats);
    // A wrong-size payload or foreign magic is refused.
    QByteArray foreign = QByteArrayLiteral("not stats");
    QBuffer foreignBuffer(&foreign);
    foreignBuffer.open(QIODevice::ReadOnly);
    QCOMPARE(pictura::MatchColorDialog::readStatistics(&foreignBuffer).size(), 0);
    QBuffer shortBuffer(&bytes);
    shortBuffer.open(QIODevice::ReadOnly);
    shortBuffer.read(10); // desynchronize past the header
    QCOMPARE(pictura::MatchColorDialog::readStatistics(&shortBuffer).size(), 0);
}

#include "tst_match_color.moc"

PICTURA_QT_TEST_MAIN(MatchColorTest)
