#include "frame_includes.h"

#include <QtCore/QLocale>

#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QLineEdit>

namespace pictura {

namespace {

constexpr double kMinPixelAspect = 0.01;
constexpr double kMaxPixelAspect = 100.0;
const QString kSquare = QStringLiteral("Square Pixels");

const QJsonObject& defaultPresets()
{
    static const QJsonObject presets{
        {kSquare, 1.0},
        {QStringLiteral("DV NTSC"), 0.91},
        {QStringLiteral("DV NTSC Widescreen"), 1.21},
        {QStringLiteral("DV PAL"), 1.09},
        {QStringLiteral("DV PAL Widescreen"), 1.46},
        {QStringLiteral("HDV 1080"), 1.33},
        {QStringLiteral("DVCPRO HD 1080"), 1.5},
    };
    return presets;
}

bool validRatio(double ratio)
{
    return ratio >= kMinPixelAspect && ratio <= kMaxPixelAspect;
}

bool canAssign(PictureView* view)
{
    return view && view->has_document() && pictura::compatibility_reason(*view).isEmpty()
        && !view->transform_session_active();
}

} // namespace

void PicturaMainWindow::loadPixelAspectPresets(const SessionState& state)
{
    pixelAspectPresets_ = defaultPresets();
    if (state.pixelAspectPresetsSet) {
        pixelAspectPresets_ = {{kSquare, 1.0}};
        for (auto item = state.pixelAspectPresets.begin(); item != state.pixelAspectPresets.end();
             ++item) {
            if (item.key() != kSquare && !item.key().trimmed().isEmpty()
                && validRatio(item.value().toDouble())) {
                pixelAspectPresets_.insert(item.key(), item.value());
            }
        }
    }
}

void PicturaMainWindow::registerPixelAspectHandlers()
{
    const auto editable = [this] { return canAssign(activeView()); };
    const auto correctable = [this] {
        const DocWindow* window = documents_->activeWindow();
        const PictureView* view = activeView();
        return window && window->canvas && view && view->has_document()
            && pictura::pixel_aspect_ratio(*view) != 1.0;
    };

    auto* registry = commandRegistry();
    registry->setHandler(command_ids::ViewPixelAspectCustom, [this] { showCustomPixelAspect(); });
    registry->setHandler(command_ids::ViewPixelAspectDelete, [this] { deletePixelAspectPreset(); });
    registry->setHandler(command_ids::ViewPixelAspectReset, [this] { resetPixelAspectPresets(); });
    registry->setEnabledProvider(command_ids::ViewPixelAspectCustom, editable);
    registry->setEnabledProvider(command_ids::ViewPixelAspectDelete, [this, editable] {
        return editable() && pixelAspectPresets_.size() > 1;
    });
    registry->setEnabledProvider(command_ids::ViewPixelAspectReset, editable);
    registry->setEnabledProvider(command_ids::ViewPixelAspectCorrection, correctable);
    registry->setCheckedProvider(command_ids::ViewPixelAspectCorrection, [this, correctable] {
        return correctable() && documents_->activeWindow()->canvas->pixelAspectCorrection();
    });
    registry->setHandler(command_ids::ViewPixelAspectCorrection, [this, correctable] {
        if (correctable()) {
            ImageView* canvas = documents_->activeWindow()->canvas;
            canvas->setPixelAspectCorrection(!canvas->pixelAspectCorrection());
            commandRegistry()->refresh();
        }
    });
}

void PicturaMainWindow::installPixelAspectPresetMenu()
{
    auto* registry = commandRegistry();
    auto* menu = registry->menu({QStringLiteral("View"), QStringLiteral("Pixel Aspect Ratio")});
    auto* before = registry->action(QString::fromLatin1(command_ids::ViewPixelAspectCustom));
    if (!menu || !before) {
        return;
    }
    QAction* divider = menu->insertSeparator(before);
    connect(menu, &QMenu::aboutToShow, this, [this, menu, divider] {
        for (QAction* item : menu->actions()) {
            if (item->property("pixelAspectPreset").isValid()) {
                menu->removeAction(item);
                item->deleteLater();
            }
        }
        PictureView* view = activeView();
        const bool present = view && view->has_document();
        const double current = present ? pictura::pixel_aspect_ratio(*view) : 1.0;
        bool matched = false;
        for (auto preset = pixelAspectPresets_.constBegin(); preset != pixelAspectPresets_.constEnd();
             ++preset) {
            const double ratio = preset.value().toDouble();
            auto* action = new QAction(tr("%1 (%2)").arg(
                preset.key(), QLocale().toString(ratio, 'g', 8)), menu);
            action->setProperty("pixelAspectPreset", preset.key());
            action->setCheckable(true);
            action->setChecked(present && !matched && current == ratio);
            matched = matched || current == ratio;
            action->setEnabled(canAssign(view));
            connect(action, &QAction::triggered, this, [this, ratio] {
                if (PictureView* active = activeView(); canAssign(active)) {
                    pictura::assign_pixel_aspect_ratio(*active, ratio);
                }
            });
            menu->insertAction(divider, action);
        }
        if (present && !matched) {
            auto* active = new QAction(
                tr("Current Ratio (%1)").arg(QLocale().toString(current, 'g', 8)), menu);
            active->setProperty("pixelAspectPreset", QStringLiteral(""));
            active->setCheckable(true);
            active->setChecked(true);
            active->setEnabled(false);
            menu->insertAction(divider, active);
        }
    });
}

void PicturaMainWindow::showCustomPixelAspect()
{
    QPointer<PictureView> view = activeView();
    if (!canAssign(view)) {
        return;
    }
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("customPixelAspectDialog"));
    dialog.setWindowTitle(tr("Custom Pixel Ratio"));
    auto* layout = new QFormLayout(&dialog);
    auto* name = new QLineEdit(&dialog);
    name->setObjectName(QStringLiteral("pixelAspectName"));
    auto* factor = new QDoubleSpinBox(&dialog);
    factor->setObjectName(QStringLiteral("pixelAspectFactor"));
    factor->setDecimals(6);
    factor->setRange(kMinPixelAspect, kMaxPixelAspect);
    factor->setValue(pictura::pixel_aspect_ratio(*view));
    layout->addRow(tr("Preset name"), name);
    layout->addRow(tr("Pixel width divided by height"), factor);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    auto* save = buttons->button(QDialogButtonBox::Save);
    save->setEnabled(false);
    connect(name, &QLineEdit::textChanged, &dialog, [this, save](const QString& text) {
        const QString key = text.trimmed();
        save->setEnabled(!key.isEmpty() && !defaultPresets().contains(key)
                         && !pixelAspectPresets_.contains(key));
    });
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addRow(buttons);
    if (runDialog(dialog, this) == QDialog::Accepted && canAssign(view)) {
        pixelAspectPresets_.insert(name->text().trimmed(), factor->value());
        pictura::assign_pixel_aspect_ratio(*view, factor->value());
        commandRegistry()->refresh();
        saveSession();
    }
}

void PicturaMainWindow::deletePixelAspectPreset()
{
    if (!canAssign(activeView())) {
        return;
    }
    QStringList names = pixelAspectPresets_.keys();
    names.removeAll(kSquare);
    if (names.isEmpty()) {
        return;
    }
    QInputDialog dialog(this);
    dialog.setObjectName(QStringLiteral("deletePixelAspectDialog"));
    dialog.setWindowTitle(tr("Delete Pixel Ratio Preset"));
    dialog.setLabelText(tr("Preset to delete"));
    dialog.setComboBoxItems(names);
    dialog.setOkButtonText(tr("Delete"));
    if (runDialog(dialog, this) == QDialog::Accepted) {
        pixelAspectPresets_.remove(dialog.textValue());
        commandRegistry()->refresh();
        saveSession();
    }
}

void PicturaMainWindow::resetPixelAspectPresets()
{
    if (!canAssign(activeView())) {
        return;
    }
    QMessageBox dialog(QMessageBox::Question, tr("Reset Pixel Ratio Presets"),
                       tr("Restore the standard pixel ratios?"), QMessageBox::Cancel, this);
    dialog.setObjectName(QStringLiteral("resetPixelAspectDialog"));
    auto* keep = dialog.addButton(tr("Keep Custom Presets"), QMessageBox::AcceptRole);
    keep->setObjectName(QStringLiteral("pixelAspectKeepCustom"));
    auto* reset = dialog.addButton(tr("Defaults Only"), QMessageBox::DestructiveRole);
    reset->setObjectName(QStringLiteral("pixelAspectDefaultsOnly"));
    runDialog(dialog, this);
    if (dialog.clickedButton() == reset) {
        pixelAspectPresets_ = defaultPresets();
    } else if (dialog.clickedButton() == keep) {
        for (auto item = defaultPresets().constBegin(); item != defaultPresets().constEnd(); ++item) {
            pixelAspectPresets_.insert(item.key(), item.value());
        }
    } else {
        return;
    }
    commandRegistry()->refresh();
    saveSession();
}

} // namespace pictura
