#include "menu_registrar.h"

#include "api/engine_bridge.h"
#include "commands.h"
#include "panel_host.h"
#include "panels/measurement_log_panel.h"
#include "tools.h"

#include <QtCore/QVariant>
#include <QtGui/QAction>
#include <QtWidgets/QMenu>

namespace pictura {

void MenuRegistrar::wireMeasurementLog()
{
    if (!edition_is_extended()) {
        return;
    }
    commands_->setHandler(command_ids::ImageAnalysisRecordMeasurements, [this] {
        auto* panel = panels_ ? panels_->measurementLogPanel() : nullptr;
        auto* view = activeView();
        if (!panel || !view || !view->has_document()) {
            return;
        }
        const ToolId tool = tools_ ? tools_->activeTool() : ToolId::Move;
        uint8_t source = 0;
        if (tool == ToolId::Ruler) {
            source = 1;
        } else if (tool == ToolId::Count) {
            source = 2;
        }
        panel->record(*view, source, activeDocumentName());
    });
    commands_->setEnabledProvider(command_ids::ImageAnalysisRecordMeasurements, [this] {
        const auto* view = activeView();
        return view && view->has_document();
    });
    commands_->setHandler(command_ids::ImageAnalysisSelectDataPointsCustom, [this] {
        if (auto* panel = panels_ ? panels_->measurementLogPanel() : nullptr) {
            panel->editDataPoints();
        }
    });
}

void MenuRegistrar::buildMeasurementLogMenu()
{
    if (auto* panel = panels_ ? panels_->measurementLogPanel() : nullptr) {
        panel->setRecordAction(commands_->action(command_ids::ImageAnalysisRecordMeasurements));
    }
    auto* custom = commands_->action(command_ids::ImageAnalysisSelectDataPointsCustom);
    auto* menu = custom ? qobject_cast<QMenu*>(custom->parent()) : nullptr;
    if (!menu) {
        return;
    }
    menu->setObjectName(QStringLiteral("measurementDataPointsMenu"));
    connect(menu, &QMenu::aboutToShow, this, [this, menu] {
        for (auto* item : menu->actions()) {
            if (item->property("measurementPreset").toBool()) {
                delete item;
            }
        }
        if (auto* panel = panels_ ? panels_->measurementLogPanel() : nullptr) {
            for (const QString& name : panel->presets().keys()) {
                auto* item = menu->addAction(name, panel, [panel, name] { panel->applyPreset(name); });
                item->setProperty("measurementPreset", true);
            }
        }
    });
}

} // namespace pictura
