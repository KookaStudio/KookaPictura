#include <QtCore/QFile>
#include <QtCore/QJsonArray>
#include <QtCore/QScopeGuard>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtTest/QtTest>
#include <QtWidgets/QAbstractButton>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>

#include <functional>
#include <utility>

#include "api/document_bridge.h"
#include "api/layers_bridge.h"
#include "color_picker_dialog.h"
#include "commands.h"
#include "duotone_options_dialog.h"
#include "frame.h"
#include "qt_test_support.h"

using pictura::DuotoneOptionsDialog;
using pictura::PictureView;

namespace {

template <typename Dialog>
Dialog* visibleDialog(QObject& owner, const QString& name = {})
{
    for (auto* dialog : owner.findChildren<Dialog*>(name)) {
        if (dialog->isVisible()) return dialog;
    }
    return nullptr;
}

using DialogEdit = std::function<void(DuotoneOptionsDialog&)>;

void scheduleOptions(QObject& owner, DialogEdit edit, bool accept)
{
    QTimer::singleShot(0, &owner, [&owner, edit = std::move(edit), accept] {
        auto* dialog = visibleDialog<DuotoneOptionsDialog>(owner);
        if (!dialog) return;
        edit(*dialog);
        if (accept) dialog->accept();
        else dialog->reject();
    });
}

void scheduleFlatten(QObject& owner, bool confirm, DialogEdit edit = {}, bool accept = false)
{
    QTimer::singleShot(0, &owner, [&owner, confirm, edit = std::move(edit), accept] {
        auto* box = visibleDialog<QMessageBox>(owner);
        if (!box) return;
        if (confirm) scheduleOptions(owner, edit, accept);
        box->button(confirm ? QMessageBox::Ok : QMessageBox::Cancel)->click();
    });
}

} // namespace

class DuotoneOptionsTest : public QObject {
    Q_OBJECT

private slots:
    void duotoneAvailability();
    void duotoneOptionsAndInkControls();
    void duotonePresetRoundTripAndRefusal();
    void duotonePresetSuffixConfirmsOverwrite();
    void duotonePreviewCancelRestoresDocument();
    void duotoneAcceptsAndReeditsInOneStep();
    void duotoneSeparationsUndo();
    void duotoneActionReplaysValidatedSettings();
};

void DuotoneOptionsTest::duotoneAvailability()
{
    pictura::test::ScopedStateHome home;
    auto window = pictura::test::makeMainWindow();
    auto* action = window->registry()->action(pictura::command_ids::ImageModeDuotone);
    QVERIFY(action && action->isCheckable());
    QVERIFY(window->newDocument(QStringLiteral("RGB"), 8, 8, QStringLiteral("rgb"), 8,
                                QStringLiteral("white")));
    window->registry()->refresh();
    QVERIFY(!action->isEnabled());
    QVERIFY(window->newDocument(QStringLiteral("Gray16"), 8, 8, QStringLiteral("grayscale"), 8,
                                QStringLiteral("white")));
    auto* gray16 = window->activeView();
    QVERIFY(gray16);
    QVERIFY(pictura::convert_image_depth(*gray16, 16));
    QCOMPARE(pictura::image_depth_bits(*gray16), 16);
    window->registry()->refresh();
    QVERIFY(!action->isEnabled());
    QVERIFY(window->newDocument(QStringLiteral("Gray"), 8, 8, QStringLiteral("grayscale"), 8,
                                QStringLiteral("white")));
    window->registry()->refresh();
    QVERIFY(action->isEnabled());
    QVERIFY(!action->isChecked());
    bool opened = false;
    scheduleOptions(*window, [&](DuotoneOptionsDialog&) { opened = true; }, true);
    action->trigger();
    QVERIFY(opened);
    QVERIFY(action->isChecked());
    QVERIFY(action->isEnabled());
}

void DuotoneOptionsTest::duotoneOptionsAndInkControls()
{
    DuotoneOptionsDialog dialog(pictura::duotone_default_settings(1), nullptr);
    auto* types = dialog.findChild<QComboBox*>(QStringLiteral("duotoneType"));
    auto* overprints = dialog.findChild<QPushButton*>(QStringLiteral("duotoneOverprints"));
    QVERIFY(types && overprints);
    QCOMPARE(types->count(), 4);
    constexpr int expected[] = {0, 1, 4, 11};
    for (int type = 0; type < 4; ++type) {
        types->setCurrentIndex(type);
        QCOMPARE(dialog.settings().value(QStringLiteral("inks")).toArray().size(), type + 1);
        QCOMPARE(dialog.settings().value(QStringLiteral("overprints")).toArray().size(), expected[type]);
        QCOMPARE(overprints->isEnabled(), type != 0);
    }
    auto* ink = dialog.findChild<QLineEdit*>(QStringLiteral("duotoneInkName0"));
    auto* curve = dialog.findChild<QPushButton*>(QStringLiteral("duotoneCurve0"));
    QVERIFY(ink && curve);
    ink->setText(QStringLiteral("Custom Ink"));
    bool edited = false;
    QTimer::singleShot(0, &dialog, [&] {
        auto* modal = visibleDialog<QDialog>(dialog, QStringLiteral("duotoneCurveDialog"));
        if (!modal) return;
        auto* midtone = modal->findChild<QDoubleSpinBox*>(QStringLiteral("duotonePoint6"));
        if (midtone) {
            midtone->setValue(73.5);
            edited = true;
        }
        modal->accept();
    });
    curve->click();
    QVERIFY(edited);
    const auto inks = dialog.settings().value(QStringLiteral("inks")).toArray();
    QCOMPARE(inks.at(0).toObject().value(QStringLiteral("name")).toString(), QStringLiteral("Custom Ink"));
    QCOMPARE(inks.at(0).toObject().value(QStringLiteral("transfer")).toArray().at(6).toInt(), 735);

    const int preference = pictura::ColorPickerDialog::pickerPreference();
    pictura::ColorPickerDialog::setPickerPreference(0);
    const auto resetPreference = qScopeGuard([preference] {
        pictura::ColorPickerDialog::setPickerPreference(preference);
    });
    const auto editPicker = [&dialog](const QColor& color) {
        QTimer::singleShot(0, &dialog, [&dialog, color] {
            auto* active = visibleDialog<pictura::ColorPickerDialog>(dialog);
            auto* picker = active ? active->findChild<pictura::ColorPicker*>() : nullptr;
            if (picker) picker->setColor(color);
            if (active) active->accept();
        });
    };
    auto* inkColor = dialog.findChild<QPushButton*>(QStringLiteral("duotoneInkColor0"));
    QVERIFY(inkColor);
    editPicker(QColor(210, 80, 55));
    inkColor->click();
    QCOMPARE(dialog.settings().value(QStringLiteral("inks")).toArray().at(0).toObject()
                 .value(QStringLiteral("color")).toObject().value(QStringLiteral("rgb")).toArray(),
             (QJsonArray{210, 80, 55}));

    QTimer::singleShot(0, &dialog, [&] {
        auto* active = visibleDialog<QDialog>(dialog, QStringLiteral("duotoneOverprintDialog"));
        if (!active) return;
        auto* combination = active->findChild<QPushButton*>(QStringLiteral("duotoneOverprint15"));
        if (combination) {
            editPicker(QColor(22, 111, 240));
            combination->click();
        }
        active->accept();
    });
    overprints->click();
    QCOMPARE(dialog.settings().value(QStringLiteral("overprints")).toArray().last().toObject()
                 .value(QStringLiteral("rgb")).toArray(),
             (QJsonArray{22, 111, 240}));
}

void DuotoneOptionsTest::duotonePresetRoundTripAndRefusal()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto good = directory.filePath(QStringLiteral("good.ado"));
    const auto bad = directory.filePath(QStringLiteral("bad.ado"));
    DuotoneOptionsDialog dialog(pictura::duotone_default_settings(1), nullptr);
    auto* type = dialog.findChild<QComboBox*>(QStringLiteral("duotoneType"));
    QVERIFY(type);
    type->setCurrentIndex(3);
    const auto saved = dialog.settings();
    QVERIFY(dialog.savePreset(good));
    type->setCurrentIndex(0);
    QVERIFY(dialog.loadPreset(good));
    QCOMPARE(dialog.settings(), saved);

    QFile badFile(bad);
    QVERIFY(badFile.open(QIODevice::WriteOnly));
    QVERIFY(badFile.write("invalid") == 7);
    badFile.close();
    QVERIFY(!dialog.loadPreset(bad));
    QCOMPARE(dialog.settings(), saved);
}

void DuotoneOptionsTest::duotonePresetSuffixConfirmsOverwrite()
{
    pictura::test::ScopedStateHome home;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("inks.ado"));
    DuotoneOptionsDialog original(pictura::duotone_default_settings(1), nullptr);
    QVERIFY(original.savePreset(path));

    DuotoneOptionsDialog replacement(pictura::duotone_default_settings(2), nullptr);
    auto* save = replacement.findChild<QPushButton*>(QStringLiteral("duotoneSavePreset"));
    QVERIFY(save);
    bool prompted = false;
    QTimer::singleShot(0, &replacement, [&] {
        auto* picker = replacement.findChild<QFileDialog*>();
        if (!picker) return;
        picker->setDirectory(directory.path());
        picker->selectFile(QStringLiteral("inks"));
        QTimer::singleShot(0, picker, [&] {
            auto* prompt = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
            if (!prompt) return;
            prompted = prompt->text().contains(QStringLiteral("inks.ado"));
            prompt->button(QMessageBox::No)->click();
        });
        QMetaObject::invokeMethod(picker, "accept");
        if (picker->isVisible()) picker->reject();
    });
    save->click();

    QVERIFY(prompted);
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), original.encodedSettings());
}

void DuotoneOptionsTest::duotonePreviewCancelRestoresDocument()
{
    pictura::test::ScopedStateHome home;
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window->newDocument(QStringLiteral("Gray"), 8, 8, QStringLiteral("grayscale"), 8,
                                QStringLiteral("white")));
    auto* view = window->activeView();
    QVERIFY(view);
    QVERIFY(view->add_layer(0) >= 0);
    const auto original = view->composite_argb(0, 0);
    const auto history = view->history_count();
    auto* action = window->registry()->action(pictura::command_ids::ImageModeDuotone);
    window->registry()->refresh();
    scheduleFlatten(*window, false);
    action->trigger();
    QCOMPARE(view->layer_count(), 2);

    bool previewed = false;
    scheduleFlatten(*window, true, [&](DuotoneOptionsDialog& dialog) {
        if (auto* check = dialog.findChild<QCheckBox*>(QStringLiteral("duotonePreview"))) {
            check->setChecked(true);
            previewed = pictura::image_mode(*view) == QStringLiteral("duotone");
        }
    });
    action->trigger();
    QVERIFY(previewed);
    QCOMPARE(pictura::image_mode(*view), QStringLiteral("grayscale"));
    QCOMPARE(view->layer_count(), 2);
    QCOMPARE(view->history_count(), history);
    QCOMPARE(view->composite_argb(0, 0), original);
}

void DuotoneOptionsTest::duotoneAcceptsAndReeditsInOneStep()
{
    pictura::test::ScopedStateHome home;
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window->newDocument(QStringLiteral("Gray"), 8, 8, QStringLiteral("grayscale"), 8,
                                QStringLiteral("white")));
    auto* view = window->activeView();
    QVERIFY(view);
    QVERIFY(view->add_layer(0) >= 0);
    const int history = view->history_count();
    auto* action = window->registry()->action(pictura::command_ids::ImageModeDuotone);
    window->registry()->refresh();
    scheduleFlatten(*window, true, [](DuotoneOptionsDialog&) {}, true);
    action->trigger();
    QCOMPARE(view->layer_count(), 0);
    QCOMPARE(view->history_count(), history + 1);
    QCOMPARE(view->history_label(view->history_index()), QStringLiteral("Convert Mode"));
    const auto first = pictura::duotone_document_settings(*view);
    QVERIFY(!first.isEmpty());
    QVERIFY(action->isEnabled());

    scheduleOptions(*window, [](DuotoneOptionsDialog& dialog) {
        if (auto* name = dialog.findChild<QLineEdit*>(QStringLiteral("duotoneInkName0"))) {
            name->setText(QStringLiteral("Edited"));
        }
    }, true);
    action->trigger();
    QVERIFY(pictura::duotone_document_settings(*view) != first);
    QCOMPARE(view->history_count(), history + 2);

    scheduleOptions(*window, [](DuotoneOptionsDialog&) {}, true);
    action->trigger();
    QCOMPARE(view->history_count(), history + 2);
    QVERIFY(view->undo());
    QCOMPARE(pictura::duotone_document_settings(*view), first);
    QVERIFY(view->undo());
    QCOMPARE(pictura::image_mode(*view), QStringLiteral("grayscale"));
    QCOMPARE(view->layer_count(), 2);
}

void DuotoneOptionsTest::duotoneSeparationsUndo()
{
    pictura::test::ScopedStateHome home;
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window->newDocument(QStringLiteral("Gray"), 8, 8, QStringLiteral("grayscale"), 8,
                                QStringLiteral("white")));
    auto* view = window->activeView();
    QVERIFY(view);
    auto* duotone = window->registry()->action(pictura::command_ids::ImageModeDuotone);
    window->registry()->refresh();
    scheduleOptions(*window, [](DuotoneOptionsDialog& dialog) {
        if (auto* type = dialog.findChild<QComboBox*>(QStringLiteral("duotoneType"))) type->setCurrentIndex(3);
    }, true);
    duotone->trigger();
    QCOMPARE(pictura::image_mode(*view), QStringLiteral("duotone"));
    const auto settings = pictura::duotone_document_settings(*view);
    QVERIFY(!settings.isEmpty());
    const auto appearance = view->composite_argb(0, 0);
    const int history = view->history_count();

    auto* multichannel = window->registry()->action(pictura::command_ids::ImageModeMultichannel);
    QVERIFY(multichannel && multichannel->isEnabled());
    multichannel->trigger();
    QCOMPARE(pictura::image_mode(*view), QStringLiteral("multichannel"));
    QCOMPARE(pictura::channels_alpha_names(*view).size(), 4);
    for (int index = 0; index < 4; ++index) QVERIFY(pictura::channels_alpha_is_spot(*view, index));
    QCOMPARE(view->history_count(), history + 1);
    QVERIFY(view->undo());
    QCOMPARE(pictura::duotone_document_settings(*view), settings);
    QCOMPARE(view->composite_argb(0, 0), appearance);
    QCOMPARE(pictura::image_mode(*view), QStringLiteral("duotone"));
}

void DuotoneOptionsTest::duotoneActionReplaysValidatedSettings()
{
    pictura::test::ScopedStateHome home;
    auto window = pictura::test::makeMainWindow();
    const QString id = QString::fromLatin1(pictura::command_ids::ImageModeDuotone);
    auto* registry = window->registry();
    QVERIFY(window->newDocument(QStringLiteral("Gray"), 8, 8, QStringLiteral("grayscale"), 8,
                                QStringLiteral("white")));
    registry->refresh();
    pictura::CommandParams recorded;
    registry->setRecordingSink([&](const QString& name, const pictura::CommandParams& params) {
        if (name == id) recorded = params;
    });
    scheduleOptions(*window, [](DuotoneOptionsDialog& dialog) {
        if (auto* type = dialog.findChild<QComboBox*>(QStringLiteral("duotoneType"))) type->setCurrentIndex(3);
    }, true);
    const bool dispatched = registry->dispatch(id);
    registry->setRecordingSink({});
    QVERIFY(dispatched);
    QVERIFY(recorded.values.value(QStringLiteral("settings")).isString());
    const auto settings = pictura::duotone_document_settings(*window->activeView());

    QVERIFY(window->newDocument(QStringLiteral("Replay"), 8, 8, QStringLiteral("grayscale"), 8,
                                QStringLiteral("white")));
    auto* view = window->activeView();
    QVERIFY(view);
    const int history = view->history_count();
    pictura::CommandParams invalid;
    invalid.values.insert(QStringLiteral("settings"), QStringLiteral("invalid"));
    QVERIFY(!registry->executeRecorded(id, invalid));
    QCOMPARE(view->history_count(), history);
    QVERIFY(registry->executeRecorded(id, recorded));
    QCOMPARE(view->history_count(), history + 1);
    QCOMPARE(pictura::duotone_document_settings(*view), settings);
}

PICTURA_QT_TEST_MAIN(DuotoneOptionsTest)
#include "tst_duotone_options.moc"
