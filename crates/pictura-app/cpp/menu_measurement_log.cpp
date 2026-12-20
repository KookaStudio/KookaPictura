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
        if (panel->record(*view, source, activeDocumentName()) && panel->autoDisplay()) {
            panels_->setPanelVisible(panel->objectName(), true);
        }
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
    measurementDataPointsMenu_ = menu;
    menu->setObjectName(QStringLiteral("measurementDataPointsMenu"));
    connect(menu, &QMenu::aboutToShow, this, &MenuRegistrar::reloadMeasurementDataPointPresets);
    if (auto* panel = panels_ ? panels_->measurementLogPanel() : nullptr) {
        panels_->setPanelMenuHook(panel->objectName(), [this](QMenu* panelMenu) {
            populateMeasurementLogPanelMenu(panelMenu);
        });
    }
}

void MenuRegistrar::reloadMeasurementDataPointPresets()
{
    auto* menu = measurementDataPointsMenu_.data();
    auto* panel = panels_ ? panels_->measurementLogPanel() : nullptr;
    if (!menu || !panel) {
        return;
    }
    for (auto* item : menu->actions()) {
        if (item->property("measurementPreset").toBool()) {
            delete item;
        }
    }
    auto* custom = commands_->action(command_ids::ImageAnalysisSelectDataPointsCustom);
    custom->setCheckable(true);
    custom->setChecked(panel->activePreset().isEmpty());
    for (const QString& name : panel->presets().keys()) {
        QString label = name;
        label.replace(QLatin1Char('&'), QStringLiteral("&&"));
        auto* preset = menu->addAction(label, panel, [panel, name] { panel->applyPreset(name); });
        preset->setProperty("measurementPreset", true);
        preset->setCheckable(true);
        preset->setChecked(name == panel->activePreset());
    }
}

void MenuRegistrar::populateMeasurementLogPanelMenu(QMenu* menu)
{
    auto* scale = menu->findChild<QMenu*>(QStringLiteral("measurementLogScaleMenu"));
    auto* points = menu->findChild<QMenu*>(QStringLiteral("measurementLogDataPointsMenu"));
    if (!scale || !points) {
        QAction* before = menu->actions().value(0);
        scale = new QMenu(tr("Set Measurement Scale"), menu);
        scale->setObjectName(QStringLiteral("measurementLogScaleMenu"));
        menu->insertMenu(before, scale);
        points = new QMenu(tr("Select Data Points"), menu);
        points->setObjectName(QStringLiteral("measurementLogDataPointsMenu"));
        menu->insertMenu(before, points);
        auto* record = commands_->detachedAction(command_ids::ImageAnalysisRecordMeasurements, menu);
        if (record) {
            connect(record, &QAction::triggered, this, [this] {
                commands_->dispatch(command_ids::ImageAnalysisRecordMeasurements);
            });
            menu->insertAction(before, record);
        }
        menu->insertSeparator(before);
        panels_->measurementLogPanel()->insertPanelActions(menu, before);
    }
    reloadMeasurementScalePresets();
    reloadMeasurementDataPointPresets();
    scale->clear();
    points->clear();
    if (measurementScaleMenu_) {
        scale->addActions(measurementScaleMenu_->actions());
    }
    if (measurementDataPointsMenu_) {
        points->addActions(measurementDataPointsMenu_->actions());
    }
}

} // namespace pictura
