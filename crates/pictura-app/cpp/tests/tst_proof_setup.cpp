// View > Proof Setup and Proof Colors (`color/proof-setup`): the menu state,
// the canvas proof display, persistence, and the Custom dialog.

#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QTimer>
#include <QtCore/QTemporaryDir>
#include <QtGui/QAction>
#include <QtGui/QImage>
#include <QtTest/QtTest>
#include <QtWidgets/QApplication>
#include <QtWidgets/QColorDialog>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSlider>
#include <QtWidgets/QSpinBox>

#include <memory>

#include "api/document_api.h"
#include "api/engine_bridge.h"
#include "api/layers_bridge.h"
#include "api/proofing_bridge.h"
#include "api/selection_bridge.h"
#include "color_picker_dialog.h"
#include "command_ids.h"
#include "commands.h"
#include "frame.h"
#include "proof_setup_dialog.h"
#include "panels/color_swatch_widget.h"
#include "preferences_dialog.h"

#include "qt_test_support.h"

namespace {

QString proofFixture()
{
    QString fixture =
        QFINDTESTDATA("../../../../crates/pictura-codec/tests/fixtures/metadata.psd");
    QDir dir(QCoreApplication::applicationDirPath());
    for (int i = 0; i < 6 && fixture.isEmpty(); ++i) {
        const QString candidate =
            dir.filePath(QStringLiteral("crates/pictura-codec/tests/fixtures/metadata.psd"));
        if (QFileInfo::exists(candidate)) {
            fixture = candidate;
        } else if (!dir.cdUp()) {
            break;
        }
    }
    return fixture;
}

} // namespace

class ProofSetupTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void defaultsAreWorkingCmyk();
    void setupSurvivesRestart();
    void menuSelectsSetup();
    void proofColorsToggles();
    void titleNamesProofSetup();
    void canvasShowsProof();
    void proofingIsViewOnly();
    void proofSkipsMaskViews();
    void customDialogAppliesAndCancelKeeps();
    void gamutWarningMarksCanvasOnly();
    void gamutWarningRefreshesWithProofAndStyle();
    void gamutWarningSkipsMaskViews();
    void gamutWarningSurvivesRestart();
    void gamutPreferencesAcceptAndCancel();
    void gamutPreferencesUsePicturaPicker();
    void gamutOpacitySliderFollowsNumericField();
    void gamutWarningSkipsSpecialPreviews();

private:
    pictura::PictureView* whiteDocument();
    pictura::PictureView* gamutDocument();
    bool applyWarningAppearance(const QColor& color, int opacity);
    QAction* action(const char* id);

    pictura::test::ScopedStateHome stateHome_;
    QTemporaryDir images_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void ProofSetupTest::initTestCase()
{
    QVERIFY(stateHome_.isValid() && images_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void ProofSetupTest::init()
{
    if (!window_) {
        window_ = pictura::test::makeMainWindow();
    }
    if (!window_ || !window_->newDocument(QStringLiteral("Reset"), 1, 1,
                                          QStringLiteral("rgb"), 8, QStringLiteral("white"))) {
        return;
    }
    if (QAction* cmyk = action(pictura::command_ids::ViewProofSetupWorkingCmyk)) {
        cmyk->trigger();
    }
    if (QAction* warning = action(pictura::command_ids::ViewGamutWarning);
        warning && warning->isChecked()) {
        warning->trigger();
    }
    if (QAction* colors = action(pictura::command_ids::ViewProofColors);
        colors && colors->isChecked()) {
        colors->trigger();
    }
    window_->closeActiveDocument(false);
}

void ProofSetupTest::cleanup()
{
    while (window_ && window_->documentCount() > 0) {
        window_->closeActiveDocument(false);
    }
    window_.reset();
    auto before = pictura::loadPreferences();
    auto after = before;
    after.gamutWarningRgb = 0x808080;
    after.gamutWarningOpacity = 100;
    QVERIFY(pictura::savePreferences(before, after));
}

pictura::PictureView* ProofSetupTest::whiteDocument()
{
    if (!window_->newDocument(QStringLiteral("Proof"), 16, 16, QStringLiteral("rgb"), 8,
                              QStringLiteral("white"))) {
        return nullptr;
    }
    return window_->activeView();
}

QAction* ProofSetupTest::action(const char* id)
{
    return window_->registry()->action(QString::fromLatin1(id));
}

void ProofSetupTest::defaultsAreWorkingCmyk()
{
    pictura::PictureView* view = whiteDocument();
    QVERIFY(view);
    QCOMPARE(pictura::proof_device(*view), 0);
    QCOMPARE(pictura::proof_intent(*view), 1);
    QVERIFY(pictura::proof_bpc(*view));
    QVERIFY(!pictura::proof_simulate_paper(*view));
    QVERIFY(!pictura::proof_simulate_black(*view));
    QVERIFY(!pictura::proof_colors_active(*view));
    QCOMPARE(pictura::proof_setup_name(*view), QStringLiteral("Working CMYK"));
    window_->closeActiveDocument(false);
}

void ProofSetupTest::setupSurvivesRestart()
{
    pictura::PictureView* view = whiteDocument();
    QVERIFY(view);
    QVERIFY(action(pictura::command_ids::ViewProofSetupWorkingGray));
    action(pictura::command_ids::ViewProofSetupWorkingGray)->trigger();
    action(pictura::command_ids::ViewProofColors)->trigger();
    QCOMPARE(pictura::proof_device(*view), 1);
    QVERIFY(pictura::proof_colors_active(*view));
    window_->saveSessionNow();

    window_.reset();
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    view = whiteDocument();
    QVERIFY(view);
    QCOMPARE(pictura::proof_device(*view), 1);
    QVERIFY(pictura::proof_colors_active(*view));
    window_->closeActiveDocument(false);
}

void ProofSetupTest::menuSelectsSetup()
{
    pictura::PictureView* view = whiteDocument();
    QVERIFY(view);
    QAction* cmyk = action(pictura::command_ids::ViewProofSetupWorkingCmyk);
    QAction* gray = action(pictura::command_ids::ViewProofSetupWorkingGray);
    QVERIFY(cmyk && gray);
    QVERIFY(cmyk->isChecked());
    gray->trigger();
    QCOMPARE(pictura::proof_device(*view), 1);
    QVERIFY(gray->isChecked());
    QVERIFY(!cmyk->isChecked());
    window_->closeActiveDocument(false);
}

void ProofSetupTest::proofColorsToggles()
{
    pictura::PictureView* view = whiteDocument();
    QVERIFY(view);
    QAction* colors = action(pictura::command_ids::ViewProofColors);
    QVERIFY(colors);
    colors->trigger();
    QVERIFY(pictura::proof_colors_active(*view));
    QVERIFY(colors->isChecked());
    colors->trigger();
    QVERIFY(!pictura::proof_colors_active(*view));
    QVERIFY(!colors->isChecked());
    window_->closeActiveDocument(false);
}

void ProofSetupTest::titleNamesProofSetup()
{
    QVERIFY(whiteDocument());
    action(pictura::command_ids::ViewProofSetupWorkingGray)->trigger();
    action(pictura::command_ids::ViewProofColors)->trigger();
    QVERIFY2(window_->windowTitle().contains(QStringLiteral("Working Gray")),
             qPrintable(window_->windowTitle()));
    window_->closeActiveDocument(false);
}

void ProofSetupTest::canvasShowsProof()
{
    const QString fixture = proofFixture();
    QVERIFY2(!fixture.isEmpty(), "metadata.psd fixture not found");
    QVERIFY(window_->openDocumentAtPath(fixture, false));
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view);
    pictura::set_proof_setup(*view, 0, 1, true, true, false);
    const QImage before = view->canvas_display_image(0, 0, 0, 1, 1);
    action(pictura::command_ids::ViewProofColors)->trigger();
    const QImage after = view->canvas_display_image(0, 0, 0, 1, 1);
    QVERIFY2(before.pixelColor(0, 0) != after.pixelColor(0, 0),
             "the canvas must show the soft-proof preview");
    window_->closeActiveDocument(false);
}

void ProofSetupTest::proofingIsViewOnly()
{
    pictura::PictureView* view = whiteDocument();
    QVERIFY(view);
    pictura::set_proof_setup(*view, 0, 1, true, true, false);
    const int depth = view->history_depth();
    const bool dirty = pictura::document_api::isDirty(*view);
    const QImage before = view->canvas_display_image(0, 0, 0, 1, 1);
    action(pictura::command_ids::ViewProofColors)->trigger();
    action(pictura::command_ids::ViewProofColors)->trigger();
    QCOMPARE(view->history_depth(), depth);
    QCOMPARE(pictura::document_api::isDirty(*view), dirty);
    QCOMPARE(before.pixelColor(0, 0), view->canvas_display_image(0, 0, 0, 1, 1).pixelColor(0, 0));
    window_->closeActiveDocument(false);
}

void ProofSetupTest::proofSkipsMaskViews()
{
    const QString fixture =
        QFINDTESTDATA("../../../../crates/pictura-codec/tests/fixtures/masked.psd");
    QVERIFY2(!fixture.isEmpty(), "masked.psd fixture not found");
    QVERIFY(window_->openDocumentAtPath(fixture, false));
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view);

    QVERIFY(pictura::mask_solo_set(*view, QStringLiteral("0")));
    pictura::set_proof_setup(*view, 0, 1, true, true, false);
    const QImage soloBefore = view->canvas_display_image(0, 0, 0, 1, 1);
    action(pictura::command_ids::ViewProofColors)->trigger();
    const QImage soloAfter = view->canvas_display_image(0, 0, 0, 1, 1);
    QCOMPARE(soloBefore.pixelColor(0, 0), soloAfter.pixelColor(0, 0));
    QVERIFY(pictura::mask_solo_set(*view, QString()));

    view->select_all();
    QVERIFY(pictura::quick_mask_set(*view, true));
    const QImage quickBefore = view->canvas_display_image(0, 0, 0, 1, 1);
    action(pictura::command_ids::ViewProofColors)->trigger();
    const QImage quickAfter = view->canvas_display_image(0, 0, 0, 1, 1);
    QCOMPARE(quickBefore.pixelColor(0, 0), quickAfter.pixelColor(0, 0));
    window_->closeActiveDocument(false);
}

void ProofSetupTest::customDialogAppliesAndCancelKeeps()
{
    pictura::PictureView* view = whiteDocument();
    QVERIFY(view);

    QTimer::singleShot(0, []() {
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            if (auto* dialog = qobject_cast<pictura::ProofSetupDialog*>(widget)) {
                dialog->setDeviceForTest(3);
                dialog->setSimulateBlackForTest(true);
                dialog->accept();
                return;
            }
        }
    });
    action(pictura::command_ids::ViewProofSetupCustom)->trigger();
    QCOMPARE(pictura::proof_device(*view), 3);
    QVERIFY(pictura::proof_simulate_black(*view));

    QTimer::singleShot(0, []() {
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            if (auto* dialog = qobject_cast<pictura::ProofSetupDialog*>(widget)) {
                dialog->setDeviceForTest(4);
                dialog->reject();
                return;
            }
        }
    });
    action(pictura::command_ids::ViewProofSetupCustom)->trigger();
    QCOMPARE(pictura::proof_device(*view), 3);
    QVERIFY(pictura::proof_simulate_black(*view));
    window_->closeActiveDocument(false);
}

pictura::PictureView* ProofSetupTest::gamutDocument()
{
    const QString path = images_.filePath(QStringLiteral("gamut.png"));
    QImage patches(4, 1, QImage::Format_RGBA8888);
    patches.setPixelColor(0, 0, QColor(255, 255, 255));
    patches.setPixelColor(1, 0, QColor(0, 255, 0));
    patches.setPixelColor(2, 0, QColor(0, 255, 0, 128));
    patches.setPixelColor(3, 0, QColor(0, 0, 0, 0));
    return patches.save(path) && window_->openDocumentAtPath(path, false)
        ? window_->activeView()
        : nullptr;
}

bool ProofSetupTest::applyWarningAppearance(const QColor& color, int opacity)
{
    action(pictura::command_ids::EditPreferencesTransparencyGamut)->trigger();
    auto* prefs = window_->findChild<pictura::PreferencesDialog*>();
    if (!prefs) {
        return false;
    }
    auto* swatch = prefs->findChild<pictura::ColorSwatchWidget*>(
        QStringLiteral("preferencesGamutWarningColor"));
    auto* amount = prefs->findChild<QSpinBox*>(QStringLiteral("preferencesGamutWarningOpacity"));
    auto* buttons = prefs->findChild<QDialogButtonBox*>(QStringLiteral("gamutAppearanceButtons"));
    if (!swatch || !amount || !buttons) {
        return false;
    }
    swatch->setColor(color);
    amount->setValue(opacity);
    buttons->button(QDialogButtonBox::Apply)->click();
    prefs->hide();
    return true;
}

void ProofSetupTest::gamutWarningMarksCanvasOnly()
{
    auto* warning = action(pictura::command_ids::ViewGamutWarning);
    QVERIFY(warning && !warning->isEnabled());
    window_->registry()->dispatch(QString::fromLatin1(pictura::command_ids::ViewGamutWarning));
    QVERIFY(!warning->isChecked());
    auto* view = gamutDocument();
    QVERIFY(view);
    const QImage original = view->image();
    const QImage before = view->canvas_display_image(0, 0, 0, 4, 1);
    QVERIFY(!before.isNull());
    const int history = view->history_depth();
    const bool dirty = pictura::document_api::isDirty(*view);
    const QString beforePath = images_.filePath(QStringLiteral("before-warning.png"));
    const QString afterPath = images_.filePath(QStringLiteral("after-warning.png"));
    QVERIFY(pictura::document_api::saveCopy(*view, beforePath));
    QVERIFY(warning->isEnabled() && !warning->isChecked());
    QCOMPARE(warning->shortcut(), QKeySequence(QStringLiteral("Ctrl+Shift+Y")));
    warning->trigger();
    QVERIFY(warning->isChecked());
    QVERIFY(!pictura::proof_colors_active(*view));

    const QImage after = view->canvas_display_image(0, 0, 0, 4, 1);
    QCOMPARE(after.pixelColor(0, 0), before.pixelColor(0, 0));
    QCOMPARE(after.pixelColor(1, 0), QColor(128, 128, 128));
    QCOMPARE(after.pixelColor(2, 0).rgba(), qRgba(128, 128, 128, 128));
    QCOMPARE(after.pixelColor(3, 0), before.pixelColor(3, 0));
    QCOMPARE(view->image(), original);
    QCOMPARE(view->history_depth(), history);
    QCOMPARE(pictura::document_api::isDirty(*view), dirty);
    QVERIFY(pictura::document_api::saveCopy(*view, afterPath));
    const QImage unmarkedExport(beforePath);
    QVERIFY(!unmarkedExport.isNull());
    QCOMPARE(QImage(afterPath), unmarkedExport);
}

void ProofSetupTest::gamutWarningRefreshesWithProofAndStyle()
{
    auto* view = gamutDocument();
    QVERIFY(view);
    const auto sample = [view] { return view->canvas_display_image(0, 0, 0, 4, 1).pixelColor(1, 0); };
    const QColor original = sample();
    action(pictura::command_ids::ViewGamutWarning)->trigger();
    const auto revision = view->canvas_revision();
    QVERIFY(applyWarningAppearance(QColor(Qt::magenta), 40));
    QVERIFY(view->canvas_revision() > revision);
    QCOMPARE(sample(), QColor(102, 153, 102));

    QTimer::singleShot(0, window_.get(), [this] {
        auto* dialog = window_->findChild<pictura::ProofSetupDialog*>();
        QVERIFY(dialog);
        dialog->setDeviceForTest(2);
        dialog->accept();
    });
    action(pictura::command_ids::ViewProofSetupCustom)->trigger();
    QCOMPARE(sample(), original);
}

void ProofSetupTest::gamutWarningSkipsMaskViews()
{
    const QString fixture =
        QFINDTESTDATA("../../../../crates/pictura-codec/tests/fixtures/masked.psd");
    QVERIFY(!fixture.isEmpty());
    QVERIFY(window_->openDocumentAtPath(fixture, false));
    auto* view = window_->activeView();
    auto* warning = action(pictura::command_ids::ViewGamutWarning);
    QVERIFY(view && warning && !warning->isChecked());
    const auto compare = [view, warning] {
        const QImage before = view->canvas_display_image(0, 0, 0, 1, 1);
        QVERIFY(!before.isNull());
        warning->trigger();
        QCOMPARE(view->canvas_display_image(0, 0, 0, 1, 1), before);
        warning->trigger();
    };
    QVERIFY(pictura::mask_solo_set(*view, QStringLiteral("0")));
    compare();
    QVERIFY(pictura::mask_solo_set(*view, QString()));
    view->select_all();
    QVERIFY(pictura::quick_mask_set(*view, true));
    compare();
}

void ProofSetupTest::gamutWarningSurvivesRestart()
{
    auto* first = gamutDocument();
    QVERIFY(first);
    QVERIFY(applyWarningAppearance(QColor(Qt::cyan), 80));
    action(pictura::command_ids::ViewGamutWarning)->trigger();
    QCOMPARE(first->canvas_display_image(0, 0, 0, 4, 1).pixelColor(1, 0), QColor(0, 255, 204));
    const QString secondPath = images_.filePath(QStringLiteral("second.png"));
    QVERIFY(QImage(images_.filePath(QStringLiteral("gamut.png"))).save(secondPath));
    QVERIFY(window_->openDocumentAtPath(secondPath, false));
    auto* second = window_->activeView();
    QVERIFY(second && first != second);
    QCOMPARE(second->canvas_display_image(0, 0, 0, 4, 1).pixelColor(1, 0), QColor(0, 255, 204));
    window_->saveSessionNow();
    window_.reset();
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_);
    auto* reopened = gamutDocument();
    QVERIFY(reopened && action(pictura::command_ids::ViewGamutWarning)->isChecked());
    QCOMPARE(reopened->canvas_display_image(0, 0, 0, 4, 1).pixelColor(1, 0), QColor(0, 255, 204));
    QCOMPARE(pictura::loadPreferences().gamutWarningOpacity, 80);
}

void ProofSetupTest::gamutPreferencesAcceptAndCancel()
{
    QVERIFY(applyWarningAppearance(QColor(Qt::red), 75));
    action(pictura::command_ids::EditPreferencesTransparencyGamut)->trigger();
    auto* prefs = window_->findChild<pictura::PreferencesDialog*>();
    QVERIFY(prefs);
    auto* swatch = prefs->findChild<pictura::ColorSwatchWidget*>(
        QStringLiteral("preferencesGamutWarningColor"));
    auto* amount = prefs->findChild<QSpinBox*>(QStringLiteral("preferencesGamutWarningOpacity"));
    auto* buttons = prefs->findChild<QDialogButtonBox*>(QStringLiteral("gamutAppearanceButtons"));
    QVERIFY(swatch && amount && buttons);
    QCOMPARE(swatch->color(), QColor(Qt::red));
    QCOMPARE(amount->value(), 75);
    swatch->setColor(QColor(Qt::blue));
    amount->setValue(50);
    buttons->button(QDialogButtonBox::Cancel)->click();
    QCOMPARE(swatch->color(), QColor(Qt::red));
    QCOMPARE(amount->value(), 75);
    QCOMPARE(pictura::loadPreferences().gamutWarningRgb, 0xff0000);
    QCOMPARE(pictura::loadPreferences().gamutWarningOpacity, 75);
}

void ProofSetupTest::gamutPreferencesUsePicturaPicker()
{
    pictura::ColorPickerDialog::setPickerPreference(0);
    action(pictura::command_ids::EditPreferencesTransparencyGamut)->trigger();
    auto* prefs = window_->findChild<pictura::PreferencesDialog*>();
    QVERIFY(prefs);
    auto* swatch = prefs->findChild<pictura::ColorSwatchWidget*>(
        QStringLiteral("preferencesGamutWarningColor"));
    QVERIFY(swatch);

    bool opened = false;
    bool wrongPicker = false;
    int ticks = 0;
    QTimer timer;
    timer.setInterval(10);
    connect(&timer, &QTimer::timeout, [&]() {
        if (auto* other = qobject_cast<QColorDialog*>(QApplication::activeModalWidget())) {
            wrongPicker = true;
            timer.stop();
            other->reject();
            return;
        }
        pictura::ColorPickerDialog* dialog = nullptr;
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            if (auto* candidate = qobject_cast<pictura::ColorPickerDialog*>(widget);
                candidate && candidate->isVisible()) {
                dialog = candidate;
                break;
            }
        }
        if (!dialog) {
            if (++ticks > 300) {
                timer.stop();
                if (QWidget* modal = QApplication::activeModalWidget()) {
                    modal->close();
                }
            }
            return;
        }
        auto* picker = dialog->findChild<pictura::ColorPicker*>();
        if (!picker) {
            timer.stop();
            dialog->reject();
            return;
        }
        picker->setColor(QColor(Qt::blue));
        opened = true;
        timer.stop();
        dialog->accept();
    });
    timer.start();
    swatch->click();
    timer.stop();
    QVERIFY2(!wrongPicker, "the generic Qt colour dialog must not open");
    QVERIFY2(opened, "the Pictura Color Picker must open");
    QCOMPARE(swatch->color(), QColor(Qt::blue));
    prefs->hide();
}

void ProofSetupTest::gamutOpacitySliderFollowsNumericField()
{
    action(pictura::command_ids::EditPreferencesTransparencyGamut)->trigger();
    auto* prefs = window_->findChild<pictura::PreferencesDialog*>();
    QVERIFY(prefs);
    auto* amount = prefs->findChild<QSpinBox*>(QStringLiteral("preferencesGamutWarningOpacity"));
    auto* slider = prefs->findChild<QSlider*>(
        QStringLiteral("preferencesGamutWarningOpacitySlider"));
    auto* buttons = prefs->findChild<QDialogButtonBox*>(QStringLiteral("gamutAppearanceButtons"));
    QVERIFY(amount && slider && buttons);
    QCOMPARE(slider->minimum(), 0);
    QCOMPARE(slider->maximum(), 100);
    QCOMPARE(slider->value(), amount->value());

    amount->setValue(40);
    QCOMPARE(slider->value(), 40);
    slider->setValue(25);
    QCOMPARE(amount->value(), 25);
    buttons->button(QDialogButtonBox::Apply)->click();
    QCOMPARE(pictura::loadPreferences().gamutWarningOpacity, 25);
    prefs->hide();
}

void ProofSetupTest::gamutWarningSkipsSpecialPreviews()
{
    auto* view = gamutDocument();
    QVERIFY(view);
    QVERIFY(pictura::color_range_preview_set(*view, 11, QString(), 40, false, 100, false, 2));
    const QImage before = view->canvas_display_image(0, 0, 0, 4, 1);
    QCOMPARE(before.pixelColor(1, 0), QColor(Qt::green));
    action(pictura::command_ids::ViewGamutWarning)->trigger();
    QCOMPARE(view->canvas_display_image(0, 0, 0, 4, 1), before);
    QVERIFY(pictura::color_range_preview_clear(*view));
    QCOMPARE(view->canvas_display_image(0, 0, 0, 4, 1).pixelColor(1, 0), QColor(128, 128, 128));
}

PICTURA_QT_TEST_MAIN(ProofSetupTest)
#include "tst_proof_setup.moc"
