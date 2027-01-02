#include <QtTest/QtTest>

#include "api/engine_bridge.h"
#include "api/paint_bridge.h"
#include "api/view_bridge.h"
#include "commands.h"
#include "dialogs.h"
#include "frame.h"
#include "hdr_conversion_dialog.h"
#include "load_layers_dialog.h"
#include "localization.h"
#include "panels/curve_widget.h"
#include "qt_test_support.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QFile>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QPointer>
#include <QtCore/QScopeGuard>
#include <QtCore/QSemaphore>
#include <QtCore/QTemporaryDir>
#include <QtCore/QThreadPool>
#include <QtCore/QTimer>
#include <QtGui/QColor>
#include <QtGui/QGlyphRun>
#include <QtGui/QImage>
#include <QtGui/QPixmap>
#include <QtGui/QTextLayout>
#include <QtGui/QWheelEvent>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QDoubleSpinBox>

#include <functional>
#include <memory>
#include <utility>

namespace {

template <typename T>
T* control(QWidget& parent, const char* name)
{
    return parent.findChild<T*>(QString::fromLatin1(name));
}

QDialog* visibleDialog()
{
    if (auto* modal = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
        return modal;
    }
    for (auto* widget : QApplication::topLevelWidgets()) {
        auto* conversion = qobject_cast<pictura::HdrConversionDialog*>(widget);
        if (conversion && conversion->isVisible()) {
            return conversion;
        }
    }
    return nullptr;
}

bool writeUniformBracket(QTemporaryDir& dir, QStringList& paths, const QSize& size)
{
    paths.clear();
    for (int value : {0, 149, 255}) {
        QImage image(size, QImage::Format_RGB32);
        image.fill(QColor(value, value, value));
        const QString path = dir.filePath(QStringLiteral("bracket-%1x%2-%3.png")
                                              .arg(size.width())
                                              .arg(size.height())
                                              .arg(value));
        if (!image.save(path)) {
            return false;
        }
        paths.append(path);
    }
    return true;
}

class PausedPreviewPool {
public:
    PausedPreviewPool()
    {
        pool_->setMaxThreadCount(1);
        pool_->start([gate = gate_] { gate->acquire(); });
    }

    ~PausedPreviewPool()
    {
        resume();
        pool_->setMaxThreadCount(previousThreads_);
    }

    void resume()
    {
        if (gate_) {
            std::exchange(gate_, {})->release();
        }
    }

private:
    QThreadPool* const pool_ = QThreadPool::globalInstance();
    const int previousThreads_ = pool_->maxThreadCount();
    std::shared_ptr<QSemaphore> gate_ = std::make_shared<QSemaphore>();
};

void sendPreviewWheel(QWidget* target, const QPointF& pos, int delta)
{
    QWheelEvent event(pos, target->mapToGlobal(pos.toPoint()), QPoint(), QPoint(0, delta),
                      Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QCoreApplication::sendEvent(target, &event);
}

} // namespace

class MergeToHdrTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void rejectsTwoSources();
    void rejectsUnsupportedDepth();
    void mergesDeepSources();
    void reopensWhitePoint();
    void estimatesMissingExposure();
    void rtlExposureLabels();
    void wheelZoomStepsAndSyncsCombo();
    void wheelZoomAnchorsAtCursor_data();
    void wheelZoomAnchorsAtCursor();
    void coalescesPendingPreview();
    void closesWithPendingPreview();
    void zoomLevelsFitAndResize();
    void sharpPreviewAtDisplayResolution();
    void addsCleanSavedDocuments();
    void rejectsInvalidCurve();
    void alignmentFailureIsAtomic();
    void selectsGhostBase();
    void previewBrightness();
    void publishesOrCancels();
    void temporaryStackAndBackground();
    void adjustsFloatTone();
    void togglesSourcesAtTwo();
    void editsToneCurve();
    void loadsLegacyTonePreset();
    void loadsPerPointCornerPresets();
    void budgetFailureIsAtomic();

private:
    enum class Stage { Picker, Exposure, Preview, Conversion, Warning };
    using Hook = std::function<void(Stage, QDialog&)>;
    bool run(const Hook& hook = {});
    pictura::test::ScopedStateHome stateHome_;
    QTemporaryDir fixtures_;
    std::unique_ptr<pictura::PicturaMainWindow> frame_;
    QStringList paths_;
    int depth_ = 32;
    bool align_ = false;
};

void MergeToHdrTest::init()
{
    QVERIFY(stateHome_.isValid());
    QVERIFY(fixtures_.isValid());
    frame_ = pictura::test::makeMainWindow();
    QVERIFY(frame_);
    paths_.clear();
    depth_ = 32;
    align_ = false;
    // Only the base carries a usable sample. Its sRGB code maps to
    // approximately 0.303 linear radiance at the median bracket exposure.
    for (int value : {0, 149, 255}) {
        QImage image(8, 8, QImage::Format_RGB32);
        image.fill(QColor(value, value, value));
        const QString path = fixtures_.filePath(QStringLiteral("bracket-%1.png").arg(value));
        QVERIFY(image.save(path));
        paths_.append(path);
    }
}

bool MergeToHdrTest::run(const Hook& hook)
{
    QTimer driver;
    QTimer deadline;
    bool timedOut = false;
    deadline.setSingleShot(true);
    QObject::connect(&deadline, &QTimer::timeout, &driver, [&] {
        timedOut = true;
        QPointer<QDialog> dialog = visibleDialog();
        QPointer<pictura::HdrConversionDialog> conversion;
        for (auto* widget : QApplication::topLevelWidgets()) {
            auto* candidate = qobject_cast<pictura::HdrConversionDialog*>(widget);
            if (candidate && candidate->isVisible()) {
                conversion = candidate;
                break;
            }
        }
        if (dialog) {
            dialog->reject();
        }
        if (conversion && conversion->isVisible()) {
            conversion->reject();
        }
    });
    deadline.start(15000);
    driver.setInterval(1);
    QPointer<QDialog> previous;
    QObject::connect(&driver, &QTimer::timeout, &driver, [&] {
        auto* dialog = visibleDialog();
        if (timedOut) {
            if (dialog) {
                dialog->reject();
            }
            return;
        }
        if (!dialog || dialog == previous || dialog->objectName() == QStringLiteral("jobProgress")) {
            return;
        }
        previous = dialog;
        const auto closeIfStillOpen = qScopeGuard([&] {
            if (dialog->isVisible()) {
                dialog->reject();
            }
        });
        if (auto* picker = qobject_cast<pictura::LoadLayersDialog*>(dialog)) {
            if (hook) {
                hook(Stage::Picker, *dialog);
            }
            if (timedOut || !dialog->isVisible()) {
                return;
            }
            picker->addFiles(paths_);
            if (auto* alignment = control<QCheckBox>(*dialog, "loadLayersAlign")) {
                alignment->setChecked(align_);
            }
            if (auto* ok = control<QPushButton>(*dialog, "loadLayersOk"); ok && ok->isEnabled()) {
                ok->click();
            }
        } else if (dialog->objectName() == QStringLiteral("hdrMergeManualExposure")) {
            if (hook) {
                hook(Stage::Exposure, *dialog);
            }
            if (timedOut || !dialog->isVisible()) {
                return;
            }
            for (int i = 0; i < 3; ++i) {
                auto* entry = control<QLineEdit>(*dialog, qPrintable(QStringLiteral("hdrMergeEv%1").arg(i)));
                if (entry) {
                    entry->setText(QString::number(1 - i));
                }
            }
            if (auto* ok = control<QPushButton>(*dialog, "hdrMergeAcceptExposure"); ok && ok->isEnabled()) {
                ok->click();
            }
        } else if (dialog->objectName() == QStringLiteral("hdrMergePreview")) {
            auto* depth = control<QComboBox>(*dialog, "hdrMergeDepth");
            if (depth) {
                depth->setCurrentIndex(depth->findData(depth_));
            }
            if (hook) {
                hook(Stage::Preview, *dialog);
            }
            if (!timedOut && dialog->isVisible()) {
                if (auto* ok = control<QPushButton>(*dialog, "hdrMergeAccept"); ok && ok->isEnabled()) {
                    ok->click();
                }
            }
        } else if (auto* tone = qobject_cast<pictura::HdrConversionDialog*>(dialog)) {
            if (hook) {
                hook(Stage::Conversion, *dialog);
            }
            if (!timedOut && dialog->isVisible()) {
                if (auto* method = control<QComboBox>(*tone, "hdrConversionMethod")) {
                    method->setCurrentIndex(2);
                }
                if (auto* exposure = control<QDoubleSpinBox>(*tone, "hdrConversionExposure")) {
                    exposure->setValue(-1.0);
                }
                tone->accept();
            }
        } else if (qobject_cast<QMessageBox*>(dialog)) {
            if (hook) {
                hook(Stage::Warning, *dialog);
            }
            if (!timedOut) {
                dialog->accept();
            }
        }
    });
    driver.start();
    const bool dispatched = frame_->registry()->dispatch(QString::fromLatin1(pictura::command_ids::FileAutomateMergeToHdrPro));
    return dispatched && !timedOut;
}

void MergeToHdrTest::rejectsTwoSources()
{
    bool pickerSeen = false;
    paths_.removeLast();
    QVERIFY(run([&](Stage stage, QDialog& dialog) {
        if (stage == Stage::Picker) {
            pickerSeen = true;
            auto& picker = static_cast<pictura::LoadLayersDialog&>(dialog);
            picker.addFiles(paths_);
            auto* ok = control<QPushButton>(dialog, "loadLayersOk");
            QVERIFY(ok);
            QVERIFY(!ok->isEnabled());
        }
    }));
    QVERIFY(pickerSeen);
    QCOMPARE(frame_->documentCount(), 0);
}

void MergeToHdrTest::rejectsUnsupportedDepth()
{
    // PNG IHDR declares the sample depth at byte 24. Reject it before Qt decoding.
    QFile source(paths_[1]);
    QVERIFY(source.open(QIODevice::ReadWrite));
    QVERIFY(source.seek(24));
    QVERIFY(source.putChar(12));
    source.close();
    bool reported = false;
    QVERIFY(run([&](Stage stage, QDialog& dialog) {
        if (stage == Stage::Warning) {
            auto* warning = qobject_cast<QMessageBox*>(&dialog);
            QVERIFY(warning);
            QVERIFY(warning->text().contains(QStringLiteral("Unsupported native exposure depth")));
            reported = true;
        }
    }));
    QVERIFY(reported);
    QCOMPARE(frame_->documentCount(), 0);
}

void MergeToHdrTest::mergesDeepSources()
{
    QImage deep(8, 8, QImage::Format_RGBA64);
    deep.fill(QColor::fromRgba64(32768, 32768, 32768, 65535));
    deep.setPixelColor(1, 0, QColor::fromRgba64(32769, 32769, 32769, 65535));
    paths_[1] = fixtures_.filePath(QStringLiteral("deep.png"));
    QVERIFY(deep.save(paths_[1]));
    QVERIFY(run());
    auto* view = frame_->activeView();
    QVERIFY(view);
    QCOMPARE(view->document_depth_bits(), 32);
    const auto a = pictura::hdr_scene_pixel(*view, 0, 0);
    const auto b = pictura::hdr_scene_pixel(*view, 1, 0);
    QVERIFY(a.size() && b.size());
    QVERIFY(b[0] > a[0]);
    QVERIFY(b[0] - a[0] < 0.001);
}

void MergeToHdrTest::reopensWhitePoint()
{
    QVERIFY(run([](Stage stage, QDialog& dialog) {
        if (stage == Stage::Preview) {
            auto* brightness = control<QDoubleSpinBox>(dialog, "hdrMergeBrightness");
            QVERIFY(brightness);
            brightness->setValue(-1.25);
        }
    }));
    auto* view = frame_->activeView();
    QVERIFY(view);
    const auto original = pictura::hdr_scene_pixel(*view, 1, 1);
    QVERIFY(original.size());
    for (const auto& extension : {QStringLiteral("psd"), QStringLiteral("psb"), QStringLiteral("tif")}) {
        const QString path = fixtures_.filePath(QStringLiteral("merged.") + extension);
        QVERIFY2(view->save(path), qPrintable(path));
        QVERIFY2(frame_->openDocumentAtPath(path, false), qPrintable(path));
        auto* reopened = frame_->activeView();
        QVERIFY(reopened);
        QCOMPARE(reopened->document_depth_bits(), 32);
        const auto params = pictura::hdr_preview_options(*reopened);
        QCOMPARE(params.size(), size_t(3));
        QCOMPARE(params[1], -1.25);
        const auto restored = pictura::hdr_scene_pixel(*reopened, 1, 1);
        QVERIFY2(restored.size(), qPrintable(path));
        QCOMPARE(restored[0], original[0]);
    }
}

void MergeToHdrTest::estimatesMissingExposure()
{
    bool previewSeen = false;
    bool exposureSeen = false;
    QVERIFY(run([&](Stage stage, QDialog& dialog) {
        if (stage == Stage::Exposure) {
            exposureSeen = true;
        }
        if (stage == Stage::Preview) {
            previewSeen = true;
            auto* base = control<QComboBox>(dialog, "hdrMergeBase");
            QVERIFY(base);
            QCOMPARE(base->count(), 3);
            QVERIFY(base->itemText(0).contains(QStringLiteral("EV100")));
            dialog.reject();
        }
    }));
    QVERIFY(previewSeen);
    QVERIFY(!exposureSeen);
    QCOMPARE(frame_->documentCount(), 0);
}

void MergeToHdrTest::rtlExposureLabels()
{
    const auto oldDirection = qApp->layoutDirection();
    const QLocale oldLocale;
    const auto restore = qScopeGuard([&] {
        qApp->setLayoutDirection(oldDirection);
        QLocale::setDefault(oldLocale);
    });
    QLocale::setDefault(QLocale(QLocale::German));
    QTemporaryDir translationHome;
    QVERIFY(translationHome.isValid());
    const auto oldData = qgetenv("XDG_DATA_HOME");
    qputenv("XDG_DATA_HOME", translationHome.path().toUtf8());
    const auto restoreData = qScopeGuard([&] {
        if (oldData.isNull()) qunsetenv("XDG_DATA_HOME");
        else qputenv("XDG_DATA_HOME", oldData);
    });
    QFile translation(translationHome.filePath(QStringLiteral("rtl.ts")));
    QVERIFY(translation.open(QIODevice::WriteOnly));
    translation.write(R"(<?xml version="1.0"?><TS version="2.1" language="ar"><context><name>MergeToHdrDialog</name><message><source>%1 (%2 EV100)</source><translation>تعريض %1 (%2 EV100)</translation></message></context></TS>)");
    translation.close();
    const QString id = pictura::importUiTranslation(translation.fileName(), nullptr);
    QVERIFY(!id.isEmpty());
    auto translator = pictura::installStartupUiTranslation(id, false, {QStringLiteral("en")});
    QVERIFY(translator);
    const QString renamed = fixtures_.filePath(QStringLiteral("abc-%2-שלום.png"));
    QVERIFY(QFile::copy(paths_.first(), renamed));
    paths_[0] = renamed;
    bool seen = false;
    QVERIFY(run([&](Stage stage, QDialog& dialog) {
        if (stage == Stage::Preview) {
            auto* base = control<QComboBox>(dialog, "hdrMergeBase");
            QVERIFY(base);
            const QString label = base->itemText(0);
            QVERIFY(label.startsWith(QStringLiteral("تعريض")));
            QVERIFY(label.contains(QChar(0x2068) + QStringLiteral("abc-%2-שלום.png") + QChar(0x2069)));
            QVERIFY(label.contains(QLatin1Char(',')));
            QString negativeLabel;
            for (int i = 0; i < base->count(); ++i) {
                if (base->itemText(i).contains(QChar(0x2066) + QStringLiteral("-"))) {
                    negativeLabel = base->itemText(i);
                    break;
                }
            }
            QVERIFY(!negativeLabel.isEmpty());
            const int sign = negativeLabel.indexOf(QChar(0x2066)) + 1;
            QTextLayout textLayout(negativeLabel, base->font());
            QTextOption option;
            option.setTextDirection(Qt::RightToLeft);
            textLayout.setTextOption(option);
            textLayout.beginLayout();
            QTextLine line = textLayout.createLine();
            line.setLineWidth(1000);
            textLayout.endLayout();
            const auto minus = line.glyphRuns(sign, 1);
            const auto digit = line.glyphRuns(sign + 1, 1);
            QVERIFY(!minus.isEmpty() && !minus.constFirst().positions().isEmpty());
            QVERIFY(!digit.isEmpty() && !digit.constFirst().positions().isEmpty());
            QVERIFY(minus.constFirst().positions().constFirst().x()
                    < digit.constFirst().positions().constFirst().x());
            QCOMPARE(base->itemData(0, Qt::ToolTipRole).toString(), renamed);
            seen = true;
            dialog.reject();
        }
    }));
    QVERIFY(seen);
}

void MergeToHdrTest::wheelZoomStepsAndSyncsCombo()
{
    bool checked = false;
    QVERIFY(run([&](Stage stage, QDialog& dialog) {
        if (stage != Stage::Preview) {
            return;
        }
        checked = true;
        auto* scroll = control<QScrollArea>(dialog, "hdrMergePreviewScroll");
        auto* image = control<QLabel>(dialog, "hdrMergeImage");
        auto* zoom = control<QComboBox>(dialog, "hdrMergeZoom");
        QVERIFY(scroll && image && zoom);
        QCOMPARE(zoom->currentData().toInt(), 0);
        const int fitWidth = image->width();
        QCOMPARE(fitWidth, 8);
        QWidget* viewport = scroll->viewport();
        const QPointF centre(viewport->rect().center());
        sendPreviewWheel(viewport, centre, 120);
        const int first = zoom->currentData().toInt();
        QVERIFY2(first > 0, "the first wheel step did not leave Fit");
        QVERIFY2(image->width() > fitWidth, "the first wheel step shrank the preview");
        QCOMPARE(image->width(), qRound(8.0 * first / 100.0));

        const int half = zoom->findData(50);
        QVERIFY(half >= 0);
        zoom->setCurrentIndex(half);
        QCOMPARE(image->width(), 4);
        sendPreviewWheel(viewport, centre, 120);
        QCOMPARE(zoom->currentData().toInt(), 100);
        QCOMPARE(image->width(), 8);
        sendPreviewWheel(viewport, centre, 120);
        QCOMPARE(zoom->currentData().toInt(), 200);
        QCOMPARE(image->width(), 16);
        sendPreviewWheel(viewport, centre, -120);
        QCOMPARE(zoom->currentData().toInt(), 100);
        QCOMPARE(image->width(), 8);

        const int fit = zoom->findData(0);
        QVERIFY(fit >= 0);
        zoom->setCurrentIndex(fit);
        QCOMPARE(zoom->currentData().toInt(), 0);
        QCOMPARE(image->width(), 8);
        dialog.reject();
    }));
    QVERIFY(checked);
}

void MergeToHdrTest::wheelZoomAnchorsAtCursor_data()
{
    QTest::addColumn<bool>("rtl");
    QTest::newRow("ltr") << false;
    QTest::newRow("rtl") << true;
}

void MergeToHdrTest::wheelZoomAnchorsAtCursor()
{
    QFETCH(bool, rtl);
    const auto previousDirection = qApp->layoutDirection();
    const auto restore = qScopeGuard([previousDirection] {
        qApp->setLayoutDirection(previousDirection);
    });
    qApp->setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
    QVERIFY(writeUniformBracket(fixtures_, paths_, QSize(400, 400)));
    bool checked = false;
    QVERIFY(run([&](Stage stage, QDialog& dialog) {
        if (stage != Stage::Preview) {
            return;
        }
        checked = true;
        auto* scroll = control<QScrollArea>(dialog, "hdrMergePreviewScroll");
        auto* image = control<QLabel>(dialog, "hdrMergeImage");
        auto* zoom = control<QComboBox>(dialog, "hdrMergeZoom");
        QVERIFY(scroll && image && zoom);
        dialog.showNormal();
        dialog.resize(520, 420);
        QCoreApplication::processEvents();
        const int hundred = zoom->findData(100);
        QVERIFY(hundred >= 0);
        zoom->setCurrentIndex(hundred);
        QCoreApplication::processEvents();
        QWidget* viewport = scroll->viewport();
        QScrollBar* h = scroll->horizontalScrollBar();
        QScrollBar* v = scroll->verticalScrollBar();
        QVERIFY(h && v);
        QVERIFY2(h->maximum() > 0 && v->maximum() > 0,
                 "the 100% preview did not overflow the pane");
        h->setValue(h->maximum() / 2);
        v->setValue(v->maximum() / 2);
        QCoreApplication::processEvents();
        const QPointF anchor(viewport->width() / 4.0, viewport->height() / 3.0);
        const auto documentPoint = [&] {
            const QPoint origin = image->mapTo(viewport, QPoint(0, 0));
            const double scaleX = double(image->width()) / 400.0;
            const double scaleY = double(image->height()) / 400.0;
            return QPointF((anchor.x() - origin.x()) / scaleX,
                           (anchor.y() - origin.y()) / scaleY);
        };
        const QPointF before = documentPoint();
        sendPreviewWheel(viewport, anchor, 120);
        QCoreApplication::processEvents();
        QCOMPARE(zoom->currentData().toInt(), 200);
        const QPointF after = documentPoint();
        QVERIFY2(qAbs(before.x() - after.x()) <= 2.0 && qAbs(before.y() - after.y()) <= 2.0,
                 qPrintable(QStringLiteral("anchor drifted (%1,%2) -> (%3,%4)")
                                .arg(before.x())
                                .arg(before.y())
                                .arg(after.x())
                                .arg(after.y())));
        dialog.reject();
    }));
    QVERIFY(checked);
}

void MergeToHdrTest::coalescesPendingPreview()
{
    QVERIFY(writeUniformBracket(fixtures_, paths_, QSize(1500, 100)));
    bool seen = false;
    QVERIFY(run([&](Stage stage, QDialog& dialog) {
        if (stage != Stage::Preview) {
            return;
        }
        seen = true;
        auto* image = control<QLabel>(dialog, "hdrMergeImage");
        auto* zoom = control<QComboBox>(dialog, "hdrMergeZoom");
        auto* brightness = control<QDoubleSpinBox>(dialog, "hdrMergeBrightness");
        QVERIFY(image && zoom && brightness);
        zoom->setCurrentIndex(zoom->findData(100));
        QTRY_COMPARE(image->pixmap().width(), 1500);
        const QImage previous = image->pixmap().toImage();

        PausedPreviewPool pause;
        brightness->setValue(-2.0);
        zoom->setCurrentIndex(zoom->findData(50));
        brightness->setValue(1.0);
        QCOMPARE(image->width(), 750);
        QCOMPARE(image->pixmap().toImage(), previous);
        pause.resume();

        const int expected = qMin(255, previous.pixelColor(1, 1).red() * 2);
        QTRY_VERIFY(qAbs(image->pixmap().toImage().pixelColor(1, 1).red() - expected) <= 1);
        QVERIFY(image->pixmap().width() >= image->width());
        if (dialog.devicePixelRatioF() <= 1.0) {
            QCOMPARE(image->pixmap().width(), 750);
        }
        dialog.reject();
    }));
    QVERIFY(seen);
}

void MergeToHdrTest::closesWithPendingPreview()
{
    PausedPreviewPool pause;
    bool seen = false;
    QVERIFY(run([&](Stage stage, QDialog& dialog) {
        if (stage == Stage::Preview) {
            seen = true;
            auto* image = control<QLabel>(dialog, "hdrMergeImage");
            QVERIFY(image);
            QVERIFY(image->pixmap().isNull());
            dialog.reject();
        }
    }));
    QVERIFY(seen);
    QCOMPARE(frame_->documentCount(), 0);
    pause.resume();
    QVERIFY(QThreadPool::globalInstance()->waitForDone(5000));
    QCoreApplication::processEvents();
    QCOMPARE(frame_->documentCount(), 0);
}

void MergeToHdrTest::zoomLevelsFitAndResize()
{
    QVERIFY(writeUniformBracket(fixtures_, paths_, QSize(1500, 100)));
    bool checked = false;
    QVERIFY(run([&](Stage stage, QDialog& dialog) {
        if (stage != Stage::Preview) {
            return;
        }
        checked = true;
        auto* scroll = control<QScrollArea>(dialog, "hdrMergePreviewScroll");
        auto* image = control<QLabel>(dialog, "hdrMergeImage");
        auto* zoom = control<QComboBox>(dialog, "hdrMergeZoom");
        QVERIFY(scroll && image && zoom);
        const int hundred = zoom->findData(100);
        const int half = zoom->findData(50);
        const int twice = zoom->findData(200);
        const int fit = zoom->findData(0);
        QVERIFY(hundred >= 0 && half >= 0 && twice >= 0 && fit >= 0);
        zoom->setCurrentIndex(hundred);
        QCOMPARE(image->width(), 1500);
        QCOMPARE(image->height(), 100);
        QCOMPARE(zoom->currentText(), QStringLiteral("100%"));
        zoom->setCurrentIndex(half);
        QCOMPARE(image->width(), 750);
        QCOMPARE(image->height(), 50);
        zoom->setCurrentIndex(twice);
        QCOMPARE(image->width(), 3000);
        QCOMPARE(image->height(), 200);

        zoom->setCurrentIndex(fit);
        const QSize documentSize(1500, 100);
        const auto expectedFit = [&] {
            const QSize viewport = scroll->viewport()->size();
            return viewport.width() >= documentSize.width() && viewport.height() >= documentSize.height()
                ? documentSize : documentSize.scaled(viewport, Qt::KeepAspectRatio);
        };
        // The fit is recomputed after the viewport's queued resize.
        QTRY_COMPARE(image->size(), expectedFit());
        const QSize fitSize = image->size();
        QVERIFY(fitSize.width() <= scroll->viewport()->width());
        QVERIFY(fitSize.height() <= scroll->viewport()->height());
        QCOMPARE(zoom->currentText(), QStringLiteral("Fit"));

        zoom->setCurrentIndex(hundred);
        QCOMPARE(image->width(), 1500);
        dialog.showNormal();
        dialog.resize(520, 420);
        QCoreApplication::processEvents();
        QCOMPARE(zoom->currentData().toInt(), 100);
        QCOMPARE(image->width(), 1500);
        QCOMPARE(image->height(), 100);

        zoom->setCurrentIndex(fit);
        QTRY_COMPARE(image->size(), expectedFit());
        const int smallFit = image->width();
        QVERIFY(smallFit <= scroll->viewport()->width());
        dialog.resize(760, 560);
        QTRY_COMPARE(image->size(), expectedFit());
        QCOMPARE(zoom->currentData().toInt(), 0);
        QVERIFY(image->width() >= smallFit);
        QVERIFY(image->width() <= scroll->viewport()->width());
        dialog.reject();
    }));
    QVERIFY(checked);
}

void MergeToHdrTest::sharpPreviewAtDisplayResolution()
{
    QVERIFY(writeUniformBracket(fixtures_, paths_, QSize(1500, 100)));
    bool checked = false;
    QVERIFY(run([&](Stage stage, QDialog& dialog) {
        if (stage != Stage::Preview) {
            return;
        }
        checked = true;
        auto* image = control<QLabel>(dialog, "hdrMergeImage");
        auto* zoom = control<QComboBox>(dialog, "hdrMergeZoom");
        QVERIFY(image && zoom);
        const int hundred = zoom->findData(100);
        QVERIFY(hundred >= 0);
        zoom->setCurrentIndex(hundred);
        QCOMPARE(image->width(), 1500);
        QCOMPARE(image->height(), 100);
        QTRY_COMPARE(image->pixmap().width(), 1500);
        const QImage full = image->pixmap().toImage();
        QCOMPARE(full.width(), 1500);
        QCOMPARE(full.height(), 100);
        QVERIFY2(full.width() > 1440, "the preview was capped below the displayed resolution");

        const int half = zoom->findData(50);
        QVERIFY(half >= 0);
        zoom->setCurrentIndex(half);
        QTRY_VERIFY(image->pixmap().width() >= image->width());
        const QImage halfLevel = image->pixmap().toImage();
        QVERIFY2(halfLevel.width() >= image->width() && halfLevel.height() >= image->height(),
                 "the preview upscaled a fixed proxy at 50%");
        const int fit = zoom->findData(0);
        QVERIFY(fit >= 0);
        zoom->setCurrentIndex(fit);
        QCoreApplication::processEvents();
        QTRY_VERIFY(image->pixmap().width() >= image->width());
        const QImage fitLevel = image->pixmap().toImage();
        QVERIFY2(fitLevel.width() >= image->width() && fitLevel.height() >= image->height(),
                 "the fitted preview upscaled a fixed proxy");
        dialog.reject();
    }));
    QVERIFY(checked);
}

void MergeToHdrTest::addsCleanSavedDocuments()
{
    QVERIFY(frame_->openDocumentAtPath(paths_.at(0), false));
    QVERIFY(frame_->openDocumentAtPath(paths_.at(1), false));
    auto* dirty = frame_->activeView();
    QVERIFY(dirty);
    QVERIFY(dirty->duplicate_layer(0) >= 0);
    QVERIFY(frame_->isDocumentDirty(frame_->activeDocumentIndex()));
    auto* scratch = new pictura::PictureView(frame_.get());
    QVERIFY(scratch->open_image(paths_.at(2)));
    frame_->addDocument(scratch, {});
    bool found = false;
    QVERIFY(run([&](Stage stage, QDialog& dialog) {
        if (stage == Stage::Picker) {
            auto* add = control<QPushButton>(dialog, "loadLayersAddOpen");
            QVERIFY(add && add->isEnabled());
            add->click();
            QCOMPARE(static_cast<pictura::LoadLayersDialog&>(dialog).paths(), QStringList{paths_.at(0)});
            found = true;
            dialog.reject();
        }
    }));
    QVERIFY(found);
    QCOMPARE(frame_->documentCount(), 3);
}

void MergeToHdrTest::rejectsInvalidCurve()
{
    const QString path = fixtures_.filePath(QStringLiteral("invalid.phdr-curve"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QVERIFY(file.write(R"({"kind":"pictura-hdr-response","version":2,"exponents":[0,1,1]})") > 0);
    file.close();
    pictura::setOpenFileNameProviderForTest([&](QWidget*, const QString&, const QString&,
                                                const QStringList&, QString*) { return path; });
    const auto reset = qScopeGuard([] { pictura::setOpenFileNameProviderForTest({}); });
    bool rejected = false;
    QVERIFY(run([&](Stage stage, QDialog& dialog) {
        if (stage == Stage::Preview) {
            auto* load = control<QPushButton>(dialog, "hdrMergeLoadCurve");
            QVERIFY(load);
            QTimer::singleShot(0, &dialog, [&] {
                auto* warning = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
                if (warning) {
                    rejected = true;
                    warning->accept();
                }
            });
            load->click();
            dialog.reject();
        }
    }));
    QVERIFY(rejected);
    QCOMPARE(frame_->documentCount(), 0);
}

void MergeToHdrTest::alignmentFailureIsAtomic()
{
    align_ = true;
    bool failed = false;
    QVERIFY(run([&](Stage stage, QDialog& dialog) {
        if (stage == Stage::Preview) {
            auto* ok = control<QPushButton>(dialog, "hdrMergeAccept");
            auto* error = control<QLabel>(dialog, "hdrMergeError");
            QVERIFY(ok && !ok->isEnabled());
            QVERIFY(error && !error->text().isEmpty());
            failed = true;
        }
    }));
    QVERIFY(failed);
    QCOMPARE(frame_->documentCount(), 0);
}

void MergeToHdrTest::selectsGhostBase()
{
    bool changed = false;
    QVERIFY(run([&](Stage stage, QDialog& dialog) {
        if (stage == Stage::Preview) {
            auto* ghosts = control<QCheckBox>(dialog, "hdrMergeGhost");
            auto* base = control<QComboBox>(dialog, "hdrMergeBase");
            QVERIFY(ghosts && base);
            ghosts->setChecked(true);
            base->setCurrentIndex(0);
            QVERIFY(base->isEnabled());
            QVERIFY(base->itemData(0, Qt::ForegroundRole).isValid());
            QVERIFY(!base->itemData(1, Qt::ForegroundRole).isValid());
            changed = true;
        }
    }));
    QVERIFY(changed);
}

void MergeToHdrTest::previewBrightness()
{
    QVERIFY(run());
    QVERIFY(frame_->activeView());
    const auto baseline = frame_->activeView()->composite_argb(1, 1);
    bool previewChanged = false;
    bool previewMatches = false;
    QVERIFY(run([&](Stage stage, QDialog& dialog) {
        if (stage == Stage::Preview) {
            auto* brightness = control<QDoubleSpinBox>(dialog, "hdrMergeBrightness");
            auto* image = control<QLabel>(dialog, "hdrMergeImage");
            QVERIFY(brightness && image);
            QTRY_VERIFY(!image->pixmap().isNull());
            const QImage before = image->pixmap().toImage();
            previewMatches = before.pixelColor(1, 1).red() == qRed(baseline);
            brightness->setValue(1.0);
            QTRY_VERIFY(before != image->pixmap().toImage());
            previewChanged = true;
        }
    }));
    QVERIFY(previewChanged);
    QVERIFY(previewMatches);
    QCOMPARE(frame_->documentCount(), 2);
    QCOMPARE(frame_->activeView()->composite_argb(1, 1), baseline);
}

void MergeToHdrTest::publishesOrCancels()
{
    QVERIFY(run());
    QCOMPARE(frame_->documentCount(), 1);
    QCOMPARE(frame_->activeView()->document_depth_bits(), 32);
    QVERIFY(frame_->documentPath(0).isEmpty());
    QVERIFY(frame_->isDocumentDirty(0));
    for (Stage phase : {Stage::Picker, Stage::Preview}) {
        bool reached = false;
        QVERIFY(run([&](Stage stage, QDialog& dialog) {
            if (stage == phase) {
                reached = true;
                dialog.reject();
            }
        }));
        QVERIFY(reached);
        QCOMPARE(frame_->documentCount(), 1);
    }
}

void MergeToHdrTest::temporaryStackAndBackground()
{
    bool inspected = false;
    QVERIFY(run([&](Stage stage, QDialog&) {
        if (stage == Stage::Preview) {
            inspected = true;
            QVERIFY(frame_->activeView());
            QCOMPARE(frame_->activeView()->document_depth_bits(), 32);
            QCOMPARE(frame_->activeView()->layer_count(), 4);
            QCOMPARE(frame_->activeView()->layer_name(0), QStringLiteral("Merge to HDR Pro"));
        }
    }));
    QVERIFY(inspected);
    QCOMPARE(frame_->activeView()->layer_count(), 1);
    QCOMPARE(frame_->activeView()->layer_name(0), QStringLiteral("Background"));
    QCOMPARE(frame_->activeView()->document_depth_bits(), 32);
}

void MergeToHdrTest::adjustsFloatTone()
{
    bool changed = false;
    QVERIFY(run([&](Stage stage, QDialog& dialog) {
        if (stage != Stage::Preview) { return; }
        auto* image = control<QLabel>(dialog, "hdrMergeImage");
        auto* exposure = control<QDoubleSpinBox>(dialog, "hdrExposure");
        auto* method = control<QComboBox>(dialog, "hdrMergeToneMethod");
        QVERIFY(image && exposure && method);
        QTRY_VERIFY(!image->pixmap().isNull());
        const QImage before = image->pixmap().toImage();
        method->setCurrentIndex(1);
        exposure->setValue(-1.0);
        QTRY_VERIFY(before != image->pixmap().toImage());
        changed = true;
    }));
    QVERIFY(changed);
    QCOMPARE(frame_->activeView()->document_depth_bits(), 32);
}

void MergeToHdrTest::togglesSourcesAtTwo()
{
    bool previewSeen = false;
    QVERIFY(run([&](Stage stage, QDialog& dialog) {
        if (stage != Stage::Preview) { return; }
        previewSeen = true;
        QVERIFY(dialog.isFullScreen());
        auto* strip = control<QScrollArea>(dialog, "hdrMergeSources");
        auto* first = control<QCheckBox>(dialog, "hdrMergeSource0");
        auto* second = control<QCheckBox>(dialog, "hdrMergeSource1");
        auto* third = control<QCheckBox>(dialog, "hdrMergeSource2");
        auto* ghost = control<QCheckBox>(dialog, "hdrMergeGhost");
        auto* base = control<QComboBox>(dialog, "hdrMergeBase");
        auto* image = control<QLabel>(dialog, "hdrMergeImage");
        auto* accept = control<QPushButton>(dialog, "hdrMergeAccept");
        QVERIFY(strip && first && second && third && ghost && base && image && accept);
        QVERIFY(first->isChecked() && second->isChecked() && third->isChecked());
        ghost->setChecked(true);
        base->setCurrentIndex(0);
        first->click();
        QVERIFY(!first->isChecked() && first->isEnabled());
        QVERIFY(second->isChecked() && !second->isEnabled());
        QVERIFY(third->isChecked() && !third->isEnabled());
        second->click();
        QVERIFY(second->isChecked());
        QVERIFY(!frame_->activeView()->layer_visible(1));
        QVERIFY(base->currentIndex() != 0);
        QVERIFY(accept->isEnabled());
        first->click();
        QVERIFY(first->isChecked() && second->isEnabled() && third->isEnabled());
        QCOMPARE(base->currentIndex(), 0);
        QVERIFY(frame_->activeView()->layer_visible(1));
        ghost->setChecked(false);
        QTRY_VERIFY(!image->pixmap().isNull());
        const QImage full = image->pixmap().toImage();
        second->click();
        QTRY_VERIFY(full != image->pixmap().toImage());
        QTest::keyClick(&dialog, Qt::Key_Escape);
    }));
    QVERIFY(previewSeen);
    QCOMPARE(frame_->documentCount(), 0);

    QVERIFY(run());
    const auto full = frame_->activeView()->composite_argb(1, 1);
    QVERIFY(run([&](Stage stage, QDialog& dialog) {
        if (stage == Stage::Preview) {
            auto* middle = control<QCheckBox>(dialog, "hdrMergeSource1");
            QVERIFY(middle);
            middle->click();
        }
    }));
    QCOMPARE(frame_->documentCount(), 2);
    QCOMPARE(frame_->activeView()->layer_count(), 1);
    QCOMPARE(frame_->activeView()->document_depth_bits(), 32);
    QVERIFY(frame_->activeView()->composite_argb(1, 1) != full);
}

void MergeToHdrTest::editsToneCurve()
{
    QVERIFY(run());
    const auto baseline = frame_->activeView()->composite_argb(1, 1);
    bool previewSeen = false;
    QVERIFY(run([&](Stage stage, QDialog& dialog) {
        if (stage != Stage::Preview) { return; }
        previewSeen = true;
        auto* tabs = control<QTabWidget>(dialog, "hdrMergeTabs");
        auto* image = control<QLabel>(dialog, "hdrMergeImage");
        QVERIFY(tabs && image);
        QCOMPARE(tabs->tabText(0), QStringLiteral("Advanced"));
        QCOMPARE(tabs->tabText(1), QStringLiteral("Curve"));
        QVERIFY(tabs->widget(0)->findChild<QSpinBox*>(QStringLiteral("hdrShadow")));
        tabs->setCurrentIndex(1);
        auto* curve = control<pictura::CurveWidget>(dialog, "hdrMergeToneCurve");
        auto* input = control<QDoubleSpinBox>(dialog, "hdrMergeCurveInput");
        auto* output = control<QDoubleSpinBox>(dialog, "hdrMergeCurveOutput");
        auto* corner = control<QCheckBox>(dialog, "hdrMergeCurveCorner");
        auto* reset = control<QPushButton>(dialog, "hdrMergeCurveReset");
        QVERIFY(curve && input && output && corner && reset);
        QCOMPARE(curve->points().size(), 2);
        QCOMPARE(curve->points().first(), QPointF(0, 0));
        QCOMPARE(curve->points().last(), QPointF(1, 1));
        QVERIFY(!input->isEnabled() && !output->isEnabled() && !corner->isEnabled());
        QTRY_VERIFY(!image->pixmap().isNull());
        const QImage identity = image->pixmap().toImage();
        PausedPreviewPool pause;
        QTest::mousePress(curve, Qt::LeftButton, Qt::NoModifier, QPoint(65, 45));
        QCOMPARE(curve->points().size(), 3);
        const QPointF inserted = curve->points().at(1);
        QTest::mouseMove(curve, QPoint(80, 55));
        QTest::mouseRelease(curve, Qt::LeftButton, Qt::NoModifier, QPoint(80, 55));
        QVERIFY(curve->points().at(1) != inserted);
        QVERIFY(input->isEnabled() && output->isEnabled());
        input->setValue(40);
        output->setValue(15);
        QVERIFY(QMetaObject::invokeMethod(output, "editingFinished"));
        QVERIFY(qAbs(curve->points().at(1).x() - 0.4) < 0.005);
        QVERIFY(qAbs(curve->points().at(1).y() - 0.15) < 0.005);
        pause.resume();
        QTRY_VERIFY(identity != image->pixmap().toImage());
        const QImage smooth = image->pixmap().toImage();
        QVERIFY(corner->isEnabled());
        corner->click();
        QVERIFY(corner->isChecked());
        // Corner marks the selected point only, and makes the curve angular there.
        QVERIFY(curve->isCorner(1) && !curve->isCorner(0) && !curve->isCorner(2));
        QTRY_VERIFY(image->pixmap().toImage() != smooth);
        QVERIFY(identity != image->pixmap().toImage());
        reset->click();
        QVERIFY(!corner->isChecked());
        QCOMPARE(curve->points().size(), 2);
        QTRY_COMPARE(image->pixmap().toImage(), identity);
        QTest::mouseClick(curve, Qt::LeftButton, Qt::NoModifier, QPoint(65, 45));
        output->setValue(10);
        QVERIFY(QMetaObject::invokeMethod(output, "editingFinished"));
    }));
    QVERIFY(previewSeen);
    QCOMPARE(frame_->activeView()->document_depth_bits(), 32);
    QVERIFY(frame_->activeView()->composite_argb(1, 1) != baseline);
}

void MergeToHdrTest::loadsLegacyTonePreset()
{
    const QString path = fixtures_.filePath(QStringLiteral("legacy.phdr-preset"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QVERIFY(file.write(R"({"kind":"pictura-hdr-preset","version":1,"align":false,"ghosts":false,"depth":32,"previewEv":0,"tone":[187,4,0.99,0,30,0,0,0,20,0,0.5,0]})") > 0);
    file.close();
    pictura::setOpenFileNameProviderForTest([&](QWidget*, const QString&, const QString&,
                                                const QStringList&, QString*) { return path; });
    const auto resetProvider = qScopeGuard([] { pictura::setOpenFileNameProviderForTest({}); });
    bool previewSeen = false;
    QVERIFY(run([&](Stage stage, QDialog& dialog) {
        if (stage != Stage::Preview) { return; }
        previewSeen = true;
        auto* presets = control<QComboBox>(dialog, "hdrMergePreset");
        auto* curve = control<pictura::CurveWidget>(dialog, "hdrMergeToneCurve");
        auto* reset = control<QPushButton>(dialog, "hdrMergeCurveReset");
        auto* image = control<QLabel>(dialog, "hdrMergeImage");
        auto* zoom = control<QComboBox>(dialog, "hdrMergeZoom");
        QVERIFY(presets && curve && reset && image && zoom);
        const int actualSize = zoom->findData(100);
        QVERIFY(actualSize >= 0);
        // Full-screen layout can resize the Fit preview while the file picker is open.
        zoom->setCurrentIndex(actualSize);
        QTRY_VERIFY(!image->pixmap().isNull());
        const QImage baseline = image->pixmap().toImage();
        QVERIFY(QMetaObject::invokeMethod(presets, "activated", Q_ARG(int, 1)));
        QCOMPARE(curve->points().size(), 2);
        QTRY_VERIFY(image->pixmap().toImage() != baseline);
        reset->click();
        QTRY_COMPARE(image->pixmap().toImage(), baseline);
        dialog.reject();
    }));
    QVERIFY(previewSeen);
    QCOMPARE(frame_->documentCount(), 0);
}

void MergeToHdrTest::loadsPerPointCornerPresets()
{
    const QString perPoint = fixtures_.filePath(QStringLiteral("corners.phdr-preset"));
    const QString whole = fixtures_.filePath(QStringLiteral("corner.phdr-preset"));
    const auto write = [](const QString& path, const QByteArray& json) {
        QFile file(path);
        return file.open(QIODevice::WriteOnly) && file.write(json) == json.size();
    };
    const QByteArray head = R"({"kind":"pictura-hdr-preset","version":1,"align":false,"ghosts":false,"depth":32,"previewEv":0,)";
    QVERIFY(write(perPoint, head + R"("tonePoints":[[0,0],[0.3,0.5],[0.7,0.6],[1,1]],"toneCorners":[false,true,false,false]})"));
    QVERIFY(write(whole, head + R"("tonePoints":[[0,0],[0.4,0.6],[1,1]],"toneCorner":true})"));
    const QString saved = fixtures_.filePath(QStringLiteral("saved.phdr-preset"));
    QString path;
    pictura::setOpenFileNameProviderForTest([&](QWidget*, const QString&, const QString&,
                                                const QStringList&, QString*) { return path; });
    const auto resetProvider = qScopeGuard([] { pictura::setOpenFileNameProviderForTest({}); });
    bool previewSeen = false;
    QVERIFY(run([&](Stage stage, QDialog& dialog) {
        if (stage != Stage::Preview) { return; }
        previewSeen = true;
        auto* presets = control<QComboBox>(dialog, "hdrMergePreset");
        auto* curve = control<pictura::CurveWidget>(dialog, "hdrMergeToneCurve");
        QVERIFY(presets && curve);
        path = perPoint;
        QVERIFY(QMetaObject::invokeMethod(presets, "activated", Q_ARG(int, 1)));
        QCOMPARE(curve->points().size(), 4);
        QCOMPARE(curve->corners(), (QVector<bool>{false, true, false, false}));
        pictura::setSaveFileNameProviderForTest([&](QWidget*, const QString&, const QString&,
                                                    const QStringList&, QString*) { return saved; });
        QVERIFY(QMetaObject::invokeMethod(presets, "activated", Q_ARG(int, 2)));
        pictura::setSaveFileNameProviderForTest({});
        QFile file(saved);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QJsonObject json = QJsonDocument::fromJson(file.readAll()).object();
        QCOMPARE(json.value(QStringLiteral("toneCorners")).toArray().size(), 4);
        QVERIFY(json.value(QStringLiteral("toneCorners")).toArray().at(1).toBool());
        // An older build reads only `toneCorner` and refuses a preset without it.
        QCOMPARE(json.value(QStringLiteral("toneCorner")), QJsonValue(true));
        path = whole;
        QVERIFY(QMetaObject::invokeMethod(presets, "activated", Q_ARG(int, 1)));
        QCOMPARE(curve->points().size(), 3);
        QCOMPARE(curve->corners(), (QVector<bool>{false, true, false}));
        dialog.reject();
    }));
    QVERIFY(previewSeen);
    QCOMPARE(frame_->documentCount(), 0);
}

void MergeToHdrTest::budgetFailureIsAtomic()
{
    pictura::set_available_memory_for_test(0);
    const auto restore = qScopeGuard([] { pictura::set_available_memory_for_test(-1); });
    bool reported = false;
    QVERIFY(run([&](Stage stage, QDialog&) { reported |= stage == Stage::Warning; }));
    QVERIFY(reported);
    QCOMPARE(frame_->documentCount(), 0);
}

PICTURA_QT_TEST_MAIN(MergeToHdrTest)
#include "tst_merge_to_hdr.moc"
