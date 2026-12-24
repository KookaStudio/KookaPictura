#include "menu_registrar.h"

#include "api/layers_bridge.h"
#include "commands.h"
#include "dialogs.h"
#include "preset_store.h"

#include <QtCore/QByteArray>
#include <QtCore/QPointer>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QMessageBox>

#include <algorithm>

namespace pictura {

void MenuRegistrar::registerDefineCustomShapeHandler()
{
    commands_->setEnabledProvider(QStringLiteral("edit.define.custom.shape"), [this] {
        PictureView* view = activeView();
        return view && custom_shape_can_define(*view);
    });
    commands_->setHandler(QStringLiteral("edit.define.custom.shape"), [this] {
        const QPointer<PictureView> view(activeView());
        if (!view || !custom_shape_can_define(*view)) return;
        const auto snapshot = custom_shape_preset(*view, QStringLiteral("snapshot"));
        if (snapshot.empty()) {
            QMessageBox::warning(dialogParent(), tr("Define Custom Shape"),
                tr("The selected path has unsupported fill or geometry and cannot be defined as a shape."));
            return;
        }
        QInputDialog dialog(dialogParent());
        dialog.setObjectName(QStringLiteral("defineCustomShapeDialog"));
        dialog.setWindowTitle(tr("Define Custom Shape"));
        dialog.setLabelText(tr("Name:"));
        dialog.setTextValue(tr("Custom Shape"));
        if (runDialog(dialog, dialogParent()) != QDialog::Accepted) return;
        if (!view || view.data() != activeView()) return;
        const auto current = custom_shape_preset(*view, QStringLiteral("snapshot"));
        if (current.size() != snapshot.size() || !std::equal(current.begin(), current.end(), snapshot.begin())) {
            QMessageBox::warning(dialogParent(), tr("Define Custom Shape"), tr("The selected path changed. Try again."));
            return;
        }
        const auto encoded = custom_shape_preset(*view, dialog.textValue());
        const QByteArray bytes(reinterpret_cast<const char*>(encoded.data()), qsizetype(encoded.size()));
        const auto result = readPresetLibrary(PresetType::CustomShapes, QStringLiteral("kpset"), bytes);
        QString error;
        if (!result.ok || result.rows.isEmpty()
            || !PresetStore::current().append(PresetType::CustomShapes, result.rows, &error)) {
            QMessageBox::warning(dialogParent(), tr("Define Custom Shape"),
                error.isEmpty() ? tr("Could not save the shape. Enter a name and try again.") : error);
        }
    });
}

} // namespace pictura
