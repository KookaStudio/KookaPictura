// Edit > Transform: Free Transform, the constrained Scale/Rotate and Skew/
// Distort/Perspective sessions, the exact rotations and flips, and Transform
// Again. Lifted out of registerHandlers() to keep menu_registrar.cpp within its
// size budget.

#include "menu_registrar.h"

#include "commands.h"

#include "menu_registrar_internal.h"

#include "document_registry.h"
#include "panel_host.h"
#include "panels/channels_panel.h"
#include "tools.h"

#include "transform_commit.h"

#include "api/document_bridge.h"
#include "api/paint_bridge.h"
#include "api/transform_bridge.h"

#include <QtCore/QEventLoop>
#include <QtCore/QJsonDocument>
#include <QtCore/QtMath>
#include <QtWidgets/QMenu>

#include <cmath>

namespace pictura {

void MenuRegistrar::setTools(ToolController* tools)
{
    disconnect(toolChangedConnection_);
    disconnect(pathContextChangedConnection_);
    disconnect(puppetWarpRecordConnection_);
    tools_ = tools;
    if (tools_) {
        toolChangedConnection_ = connect(tools_, &ToolController::activeToolChanged,
                                         commands_, &CommandRegistry::refresh);
        pathContextChangedConnection_ = connect(tools_, &ToolController::pathTransformContextChanged,
                                                commands_, &CommandRegistry::refresh);
        puppetWarpRecordConnection_ = connect(
            tools_, &ToolController::puppetWarpCommitted, commands_, [this](const QString& params) {
                CommandParams command;
                command.values = QJsonDocument::fromJson(params.toUtf8()).object();
                commands_->recordCommand(command_ids::EditPuppetWarp, command);
            });
    }
    commands_->refresh();
}

void MenuRegistrar::wireTransformMenu()
{
    using PathContext = ToolController::PathTransformContext;
    const auto pathContext = [this]() {
        return tools_ ? tools_->pathTransformContext() : PathContext::None;
    };
    const auto beginPathMode = [this, pathContext](const QString& mode) {
        if (pathContext() != PathContext::Components) {
            return false;
        }
        PictureView* view = activeView();
        if (view && path_transform_active(*view)) {
            return mode == QLatin1String("warp") ? tools_->enterTransformWarp()
                                                 : tools_->setTransformMode(mode);
        }
        return tools_->beginPathTransform(mode);
    };
    const auto canPathMode = [this, pathContext](const QString& mode) {
        if (pathContext() != PathContext::Components) {
            return false;
        }
        PictureView* view = activeView();
        if (view && path_transform_active(*view)) {
            return mode == QLatin1String("warp") ? !transform_warp_active(*view)
                                                 : transform_can_set_mode(*view, mode);
        }
        return tools_->canPathTransform(false);
    };
    const auto transformTarget = [this]() {
        return selectedLayerPaths().size() == 1 ? layerAnchor() : QString();
    };
    const auto transformTargetable = [this, transformTarget]() {
        PictureView* view = activeView();
        const QString path = transformTarget();
        return view && view->has_document() && !path.isEmpty() && !content_aware_active(*view)
            && view->layer_can_free_transform(path);
    };
    const auto modalSession = [this]() {
        return tools_ && tools_->transformPending() && (!activeView() || !content_aware_active(*activeView()));
    };

    const QString contentAwareId = QStringLiteral("edit.content.aware.scale");
    commands_->setHandler(contentAwareId, [this, transformTarget]() {
        auto* channels = panels_ ? panels_->channelsPanel() : nullptr;
        if (channels && !channels->isCompositeChannelActive(activeView())) return;
        if (tools_ && tools_->beginTransformMode(transformTarget(), QStringLiteral("content-aware"))) {
            refresh();
        }
    });
    commands_->setEnabledProvider(contentAwareId, [this, transformTarget]() {
        PictureView* view = activeView();
        const QString path = transformTarget();
        auto* channels = panels_ ? panels_->channelsPanel() : nullptr;
        return view && view->has_document() && !path.isEmpty()
            && (!channels || channels->isCompositeChannelActive(view))
            && content_aware_can_begin(*view, path);
    });

    const auto puppetTargetable = [this]() {
        PictureView* view = activeView();
        return tools_ && tools_->canvas() && view && !tools_->transformPending()
            && puppet_warp_available(*view);
    };
    commands_->setEnabledProvider(command_ids::EditPuppetWarp, puppetTargetable);
    // Modal replay seeds the workspace with the recorded step and waits for
    // the session to end: Apply confirms the edited params, anything else
    // cancels playback.
    commands_->setContextHandler(command_ids::EditPuppetWarp,
                                 [this, puppetTargetable](const CommandContext& context) {
        if (!puppetTargetable() || !tools_->beginPuppetWarp()) {
            return;
        }
        refresh();
        if (context.mode != CommandMode::Modal) {
            return;
        }
        const QString recorded = QString::fromUtf8(
            QJsonDocument(context.params.values).toJson(QJsonDocument::Compact));
        if (!tools_->seedPuppetWarp(recorded)) {
            tools_->cancelPuppetWarp();
            refresh();
            return;
        }
        QEventLoop loop;
        QString confirmed;
        connect(tools_, &ToolController::puppetWarpCommitted, &loop,
                [&confirmed](const QString& params) { confirmed = params; });
        connect(tools_, &ToolController::puppetWarpEnded, &loop, &QEventLoop::quit);
        if (tools_->puppetWarpActive()) {
            loop.exec();
        }
        refresh();
        if (!confirmed.isEmpty() && context.outParams && context.applied) {
            context.outParams->values = QJsonDocument::fromJson(confirmed.toUtf8()).object();
            *context.applied = true;
        }
    });
    commands_->setExecutor(command_ids::EditPuppetWarp, [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document() || (tools_ && tools_->transformPending())) {
            commands_->refuseReplay(QStringLiteral("no eligible Puppet Warp target is active"));
            return false;
        }
        const QString reason = QString(puppet_warp_replay(
            *view, QString::fromUtf8(QJsonDocument(params.values).toJson(QJsonDocument::Compact))));
        if (!reason.isEmpty()) {
            commands_->refuseReplay(reason);
            return false;
        }
        refresh();
        return true;
    });

    commands_->setExecutor(QStringLiteral("edit.transform.current"),
                           [this](const CommandParams& params) {
        PictureView* view = activeView();
        const QString path = layerAnchor();
        if (!view || !view->has_document() || path.isEmpty()
            || view->transform_session_active()) {
            commands_->refuseReplay(tr("Transform needs a current layer"));
            return false;
        }
        if (!view->begin_free_transform(path)) {
            commands_->refuseReplay(tr("The current layer could not be transformed"));
            return false;
        }
        const QString center =
            params.values.value(QStringLiteral("center")).toString(QStringLiteral("center"));
        bool ok = transform_set_pivot_preset(*view, center == QLatin1String("side") ? 7 : 4);
        const double width =
            params.values.value(QStringLiteral("widthPercent")).toDouble(100.0);
        const double height =
            params.values.value(QStringLiteral("heightPercent")).toDouble(100.0);
        if (ok && width != 100.0) {
            ok = transform_set_width(*view, width, false);
        }
        if (ok && height != 100.0) {
            ok = transform_set_height(*view, height, false);
        }
        const double distortX = params.values.value(QStringLiteral("distortX")).toDouble(0.0);
        const double distortY = params.values.value(QStringLiteral("distortY")).toDouble(0.0);
        if (ok && (distortX != 0.0 || distortY != 0.0)) {
            ok = transform_set_skew(
                *view, qRadiansToDegrees(std::atan(distortX / 100.0)),
                qRadiansToDegrees(std::atan(distortY / 100.0)));
        }
        const double translateX =
            params.values.value(QStringLiteral("translateInchesX")).toDouble(0.0);
        const double translateY =
            params.values.value(QStringLiteral("translateInchesY")).toDouble(0.0);
        if (ok && (translateX != 0.0 || translateY != 0.0)) {
            const double ppi = document_ppi(*view);
            const double scale = ppi > 0.0 ? ppi : 72.0;
            ok = transform_set_position(*view, transform_pivot_x(*view) + translateX * scale,
                                        transform_pivot_y(*view) + translateY * scale);
        }
        if (!ok) {
            view->cancel_transform();
            commands_->refuseReplay(tr("The current layer could not be transformed"));
            return false;
        }
        transform_set_history_label(*view, tr("Transform current layer"));
        const bool applied = runTransformCommit(dialogParent(), *view);
        if (!applied && view->transform_session_active()) {
            view->cancel_transform();
        }
        if (applied) {
            refresh();
        } else {
            commands_->refuseReplay(tr("The current layer could not be transformed"));
        }
        return applied;
    });

    commands_->setExecutor(QStringLiteral("edit.transform.translate"),
                           [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            commands_->refuseReplay(tr("Transform needs an active document"));
            return false;
        }
        const int dx = params.values.value(QStringLiteral("x")).toInt();
        const int dy = params.values.value(QStringLiteral("y")).toInt();
        const bool applied = channels_active_index(*view) >= 0
            ? channels_translate_active(*view, dx, dy)
            : view->translate_layer(dx, dy);
        if (applied) {
            refresh();
        } else {
            commands_->refuseReplay(tr("The current target could not be transformed"));
        }
        return applied;
    });

    const struct {
        const char* id;
        const char* mode;
    } pathModes[] = {
        {"edit.transform.path.scale", "scale"},
        {"edit.transform.path.rotate", "rotate"},
        {"edit.transform.path.skew", "skew"},
        {"edit.transform.path.distort", "distort"},
        {"edit.transform.path.perspective", "perspective"},
        {"edit.transform.path.warp", "warp"},
    };
    for (const auto& entry : pathModes) {
        const QString id = QString::fromLatin1(entry.id);
        const QString mode = QString::fromLatin1(entry.mode);
        commands_->setHandler(id, [this, mode]() {
            if (tools_ && tools_->beginPathTransform(mode)) {
                refresh();
            }
        });
        commands_->setEnabledProvider(id, [this]() {
            return tools_ && tools_->canPathTransform(false);
        });
    }
    const auto registerPathAgain = [this](const QString& id, bool points) {
        commands_->setHandler(id, [this, points]() {
            if (tools_ && tools_->repeatPathTransform(points)) {
                refresh();
            }
        });
        commands_->setEnabledProvider(id, [this, points]() {
            PictureView* view = activeView();
            return view && path_transform_has_repeat(*view) && tools_ && tools_->canPathTransform(points, true);
        });
    };
    registerPathAgain(QStringLiteral("edit.transform.path.again"), false);
    registerPathAgain(QStringLiteral("edit.transform.points.again"), true);

    commands_->setLabelProvider(command_ids::EditFreeTransform, [pathContext]() {
        switch (pathContext()) {
        case PathContext::Components: return tr("Free Transform Path");
        case PathContext::Points: return tr("Free Transform Points");
        case PathContext::None: return commandDisplayText(QStringLiteral("Free Transform"));
        }
        return QString();
    });
    commands_->setHandler(command_ids::EditFreeTransform, [this, transformTarget, pathContext]() {
        if (pathContext() != PathContext::None) {
            if (pathContext() == PathContext::Components && tools_->beginPathTransform(QStringLiteral("free"))) {
                refresh();
            }
            return;
        }
        // A pending border transform is not silently replaced: Apply / Don't
        // Apply / Cancel decides, and Cancel keeps the session.
        if (tools_ && tools_->transformPending() && tools_->transformSelectionTarget()
            && !tools_->resolvePendingTransform()) {
            return;
        }
        if (beginFreeTransform(transformTarget())) {
            refresh();
        }
    });
    commands_->setEnabledProvider(command_ids::EditFreeTransform, [this, pathContext, transformTargetable]() {
        const auto context = pathContext();
        return context == PathContext::None ? transformTargetable()
                                            : context == PathContext::Components && tools_->canPathTransform(false);
    });

    const struct {
        const char* id;
        const char* mode;
    } kProjectiveModes[] = {
        {command_ids::EditTransformSkew, "skew"},
        {command_ids::EditTransformDistort, "distort"},
        {command_ids::EditTransformPerspective, "perspective"},
    };
    for (const auto& entry : kProjectiveModes) {
        const QString id = QString::fromLatin1(entry.id);
        const QString mode = QString::fromLatin1(entry.mode);
        // An open session switches mode and keeps its pending transform, as
        // CS6 does (#1297), instead of starting over.
        commands_->setHandler(id, [this, mode, transformTarget, pathContext, beginPathMode]() {
            if (pathContext() != PathContext::None) {
                if (beginPathMode(mode)) {
                    refresh();
                }
                return;
            }
            if (tools_ && tools_->transformSessionActive() && !tools_->transformControlsSession()) {
                if (tools_->setTransformMode(mode)) {
                    refresh();
                }
                return;
            }
            if (beginTransformMode(transformTarget(), mode)) {
                refresh();
            }
        });
        commands_->setEnabledProvider(id, [this, mode, transformTarget, modalSession, pathContext, canPathMode]() {
            if (pathContext() != PathContext::None) {
                return canPathMode(mode);
            }
            PictureView* view = activeView();
            if (view && modalSession()) {
                return transform_can_set_mode(*view, mode);
            }
            const QString path = transformTarget();
            return view && view->has_document() && !path.isEmpty() && !content_aware_active(*view)
                && layer_can_transform_mode(*view, path, mode);
        });
    }

    commands_->setHandler(command_ids::EditTransformWarp, [this, transformTarget, pathContext, beginPathMode]() {
        if (pathContext() != PathContext::None) {
            if (beginPathMode(QStringLiteral("warp"))) {
                refresh();
            }
            return;
        }
        if (tools_ && (!activeView() || !content_aware_active(*activeView())) && tools_->beginWarp(transformTarget())) {
            refresh();
        }
    });
    commands_->setEnabledProvider(
        command_ids::EditTransformWarp,
        [transformTargetable, modalSession, pathContext, canPathMode]() {
            if (pathContext() != PathContext::None) {
                return canPathMode(QStringLiteral("warp"));
            }
            // An open session keeps its own target and enters Warp in place.
            return modalSession() || transformTargetable();
        });

    const struct {
        const char* id;
        const char* mode;
    } kConstrainedModes[] = {
        {command_ids::EditTransformScale, "scale"},
        {command_ids::EditTransformRotate, "rotate"},
    };
    for (const auto& entry : kConstrainedModes) {
        const QString id = QString::fromLatin1(entry.id);
        const QString mode = QString::fromLatin1(entry.mode);
        commands_->setHandler(id, [this, mode, transformTarget, pathContext, beginPathMode]() {
            if (pathContext() != PathContext::None) {
                if (beginPathMode(mode)) {
                    refresh();
                }
                return;
            }
            PictureView* view = activeView();
            if (!view) {
                return;
            }
            if (tools_ && tools_->transformSessionActive() && !tools_->transformControlsSession()) {
                if (tools_->setTransformMode(mode)) {
                    refresh();
                }
                return;
            }
            if (beginTransformMode(transformTarget(), mode)) {
                refresh();
            }
        });
        commands_->setEnabledProvider(id, [this, mode, transformTargetable, modalSession, pathContext, canPathMode]() {
            if (pathContext() != PathContext::None) {
                return canPathMode(mode);
            }
            PictureView* view = activeView();
            if (view && modalSession()) {
                return transform_can_set_mode(*view, mode);
            }
            return transformTargetable();
        });
    }

    const struct {
        const char* id;
        const char* op;
        const char* label;
    } kExactTransforms[] = {
        {command_ids::EditTransformRotate180, "rotate180", "Rotate 180°"},
        {command_ids::EditTransformRotate90Cw, "rotate90cw", "Rotate 90° Clockwise"},
        {command_ids::EditTransformRotate90Ccw, "rotate90ccw", "Rotate 90° Counter Clockwise"},
        {command_ids::EditTransformFlipHorizontal, "flipHorizontal", "Flip Horizontal"},
        {command_ids::EditTransformFlipVertical, "flipVertical", "Flip Vertical"},
    };
    for (const auto& entry : kExactTransforms) {
        const QString id = QString::fromLatin1(entry.id);
        const QString op = QString::fromLatin1(entry.op);
        const QString label = QString::fromUtf8(entry.label);
        commands_->setHandler(id, [this, id, op, label, transformTarget, pathContext]() {
            if (pathContext() != PathContext::None) {
                return;
            }
            PictureView* view = activeView();
            if (!view) {
                return;
            }
            const bool open = tools_ && tools_->transformSessionActive()
                && !tools_->transformControlsSession();
            if (!open && !beginTransformMode(transformTarget(), QString())) {
                return;
            }
            if (!tools_ || !tools_->applyTransformOp(op, !open, label)) {
                if (!open && tools_) {
                    tools_->cancelFreeTransform();
                }
                return;
            }
            refresh();
            if (!open) {
                CommandParams command;
                if (op.startsWith(QStringLiteral("rotate"))) {
                    const int angle = op == QLatin1String("rotate180") ? 180
                                    : op == QLatin1String("rotate90cw") ? 90
                                                                        : -90;
                    command.values.insert(QStringLiteral("angle"), angle);
                } else {
                    command.values.insert(
                        QStringLiteral("axis"),
                        op == QLatin1String("flipHorizontal") ? QStringLiteral("horizontal")
                                                              : QStringLiteral("vertical"));
                }
                commands_->recordCommand(id, command);
            }
        });
        commands_->setEnabledProvider(
            id, [transformTargetable, modalSession, pathContext]() {
                return pathContext() == PathContext::None && (modalSession() || transformTargetable());
            });
        commands_->setExecutor(id, [this, op, label, transformTarget](const CommandParams&) {
            PictureView* view = activeView();
            const QString path = transformTarget();
            if (!view || !view->has_document() || path.isEmpty()) {
                return false;
            }
            if (!view->begin_free_transform(path)) {
                return false;
            }
            if (!transform_apply(*view, op)) {
                view->cancel_transform();
                return false;
            }
            transform_set_history_label(*view, label);
            const bool applied = runTransformCommit(dialogParent(), *view);
            if (!applied && view->transform_session_active()) {
                // Cancelled: this one-shot command opened the session itself.
                view->cancel_transform();
            }
            if (ImageView* canvas = imageView()) {
                if (applied) {
                    canvas->endTransformOverlay();
                } else {
                    canvas->clearTransformPreview();
                }
            }
            if (applied) {
                refresh();
            } else if (edit_refused_for_memory()) {
                showStatus(transformMemoryRefusalMessage(), 6000);
            }
            return applied;
        });
    }

    commands_->setHandler(command_ids::EditTransformAgain, [this, transformTarget, pathContext]() {
        const auto context = pathContext();
        if (context != PathContext::None) {
            if (tools_->repeatPathTransform(context == PathContext::Points)) {
                refresh();
            }
            return;
        }
        PictureView* view = activeView();
        if (!view || !transform_has_repeat(*view)) {
            return;
        }
        if (transform_last_target(*view) == QLatin1String("selection")) {
            // Repeat on the current selection border, not on a layer.
            if (!view->has_selection() || !tools_ || !tools_->beginTransformSelection()) {
                return;
            }
        } else if (!beginTransformMode(transformTarget(), QString())) {
            return;
        }
        if (!tools_ || !tools_->repeatTransform()) {
            if (tools_) {
                tools_->cancelFreeTransform();
            }
            return;
        }
        refresh();
    });
    commands_->setEnabledProvider(
        command_ids::EditTransformAgain,
        [this, transformTargetable, modalSession, pathContext]() {
            PictureView* view = activeView();
            const auto context = pathContext();
            if (context != PathContext::None) {
                return view && path_transform_has_repeat(*view)
                    && tools_->canPathTransform(context == PathContext::Points, true);
            }
            if (!view || modalSession() || !transform_has_repeat(*view)) {
                return false;
            }
            if (transform_last_target(*view) == QLatin1String("selection")) {
                return view->selection_count() > 0;
            }
            return transformTargetable();
        });
}

void MenuRegistrar::buildTransformContextMenu()
{
    auto* menu = commands_->menu({QStringLiteral("Edit"), QStringLiteral("Transform")});
    auto* free = commands_->action(command_ids::EditFreeTransform);
    if (!menu || !free) {
        return;
    }

    for (const QString& name : {QStringLiteral("Transform Path"), QStringLiteral("Transform Points")}) {
        if (auto* legacy = commands_->menu({QStringLiteral("Edit"), name})) {
            legacy->menuAction()->setVisible(false);
        }
    }
    auto* firstExact = commands_->action(command_ids::EditTransformRotate180);
    QList<QAction*> splits;
    for (const QString& text : {tr("Split Warp Horizontally"), tr("Split Warp Vertically"),
                                tr("Split Warp Crosswise"), tr("Remove Warp Split")}) {
        auto* row = new QAction(text, menu);
        row->setEnabled(false);
        splits.append(row);
    }
    const auto update = [this, menu, firstExact, splits]() {
        using PathContext = ToolController::PathTransformContext;
        const auto context = tools_ ? tools_->pathTransformContext() : PathContext::None;
        switch (context) {
        case PathContext::Components: menu->setTitle(tr("Transform Path")); break;
        case PathContext::Points: menu->setTitle(tr("Transform Points")); break;
        case PathContext::None: menu->setTitle(commandDisplayText(QStringLiteral("Transform"))); break;
        }
        const bool hasSplitRows = menu->actions().contains(splits.front());
        if (context == PathContext::Components && !hasSplitRows) {
            menu->insertActions(firstExact, splits);
        } else if (context != PathContext::Components && hasSplitRows) {
            for (QAction* row : splits) {
                menu->removeAction(row);
            }
        }
    };
    connect(free, &QAction::changed, menu, update);
    if (auto* edit = commands_->menu({QStringLiteral("Edit")})) {
        connect(edit, &QMenu::aboutToShow, menu, update);
    }
    update();
}

} // namespace pictura
