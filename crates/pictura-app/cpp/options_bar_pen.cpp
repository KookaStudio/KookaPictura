// The options bars of the Pen, Freeform Pen, and Path Selection tools.
// Part of OptionsBar; split from options_bar.cpp along the page seam.

#include "options_bar.h"

#include "api/layers_bridge.h"
#include "icons.h"
#include "tool_handler.h"
#include <QtCore/QCoreApplication>

#include "panels/numeric_field.h"
#include "panels/style_preset_button.h"
#include "path_mirror.h"

#include <QtCore/QPointer>
#include <QtCore/QSignalBlocker>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QColorDialog>
#include <QtWidgets/QWidgetAction>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QMenu>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QToolButton>

#include <algorithm>
#include <cmath>
#include <vector>

namespace pictura {

// The Pen and Freeform Pen bars: Mode (Shape / Path / Pixels). The Pen adds
// Auto Add/Delete (on) and Rubber Band (off; CS6 keeps it in a pop-up); the
// Freeform Pen adds Curve Fit (2 px) and a Magnetic option. Both carry the
// Kooka-extension Mirror combo (#691). The Path Selection bar offers Path
// Operations, alignment/distribution and Show Bounding Box (off).
QWidget* OptionsBar::buildPenPage(ToolId id)
{
    auto* page = new QWidget(stack_);
    auto* layout = new QHBoxLayout(page);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->addWidget(toolButton(id, page));

    const PenOptions initial = controller_ ? pen_->get() : PenOptions{};
    const auto update = [this](auto edit) {
        if (controller_) {
            PenOptions o = pen_->get();
            edit(o);
            pen_->set(o);
        }
    };
    const bool selectionTool = id == ToolId::PathSelection || id == ToolId::DirectSelection;
    if (!selectionTool) {
        auto* mode = new QComboBox(page);
        mode->setObjectName(QStringLiteral("optionsPenMode"));
        mode->setToolTip(QCoreApplication::translate("PicturaUi", "Pick tool mode"));
        mode->addItems(
            {QCoreApplication::translate("PicturaUi", "Shape"), QCoreApplication::translate("PicturaUi", "Path"), QCoreApplication::translate("PicturaUi", "Pixels")});
        mode->setCurrentIndex(initial.mode);
        layout->addWidget(mode);
        connect(mode, &QComboBox::currentIndexChanged, this,
                [update](int i) { update([i](PenOptions& o) { o.mode = i; }); });
        auto* mirror = makeMirrorCombo(page, QStringLiteral("optionsPenMirror"), initial.mirrorAxis);
        layout->addWidget(mirror);
        connect(mirror, &QComboBox::currentIndexChanged, this,
                [update](int i) { update([i](PenOptions& o) { o.mirrorAxis = i; }); });
        auto* style = new StylePresetButton(
            QStringLiteral("optionsPenStyle"), initial.stylePreset,
            [update](const QByteArray& preset) {
                update([preset](PenOptions& o) { o.stylePreset = preset; });
            },
            page);
        style->setStyle(initial.stylePreset);
        style->setVisible(initial.mode == 0);
        layout->addWidget(style);
        if (controller_) {
            connect(controller_, &ToolController::penOptionsChanged, page,
                    [this, mode, mirror, style]() {
                        const PenOptions o = pen_->get();
                        const QSignalBlocker block(mode), blockMirror(mirror);
                        mode->setCurrentIndex(o.mode);
                        mirror->setCurrentIndex(o.mirrorAxis);
                        style->setStyle(o.stylePreset);
                        style->setVisible(o.mode == 0);
                    });
        }
    }
    if (!selectionTool) {
        buildPathShapeControls(id, page, layout);
        buildPenComponentCommands(id, page, layout);
        auto* edges = new QCheckBox(tr("Align Edges"), page);
        edges->setObjectName(QStringLiteral("optionsPenAlignEdges"));
        edges->setToolTip(tr("Snap straight edges when drawing a new shape"));
        layout->addWidget(edges);
        connect(edges, &QCheckBox::toggled, page, [this](bool on) {
            if (controller_) {
                ShapeOptions o = shape_->get();
                o.alignEdges = on;
                shape_->set(o);
            }
        });
        const auto syncEdges = [this, edges]() {
            const QSignalBlocker block(edges);
            PictureView* view = controller_ ? controller_->view() : nullptr;
            edges->setVisible(!controller_ || pen_->get().mode == 0);
            edges->setEnabled(view && view->has_document() && paths_active(*view) == -2);
            edges->setChecked(!controller_ || shape_->get().alignEdges);
        };
        syncEdges();
        if (controller_) {
            connect(controller_, &ToolController::penOptionsChanged, page, syncEdges);
            connect(controller_, &ToolController::shapeOptionsChanged, page, syncEdges);
            connect(controller_, &ToolController::pathTransformContextChanged, page, syncEdges);
            connect(controller_, &ToolController::activeToolChanged, page, syncEdges);
        }
    }
    if (selectionTool) {
        auto* scope = new QComboBox(page);
        scope->setObjectName(QStringLiteral("optionsPathScope"));
        scope->addItems({tr("Active Layers"), tr("All Layers")});
        layout->addWidget(scope);
        connect(scope, &QComboBox::currentIndexChanged, page, [update](int i) {
            update([i](PenOptions& o) { o.pathAllLayers = i == 1; });
        });
        auto* constrain = new QCheckBox(tr("Constrain Path Dragging"), page);
        constrain->setObjectName(QStringLiteral("optionsPathConstrainDragging"));
        layout->addWidget(constrain);
        connect(constrain, &QCheckBox::toggled, page, [update](bool on) {
            update([on](PenOptions& o) { o.constrainPathDragging = on; });
        });
        if (id == ToolId::PathSelection) {
            buildPathShapeControls(id, page, layout);
            const auto operations = buildPathOperationsMenu(
                page, QStringLiteral("optionsPathOperations"),
                QStringLiteral("optionsPathOperations"),
                QStringLiteral("optionsMergeShapeComponents"),
                [this]() { return shape_ ? shape_->get().pathOperation : 0; },
                [this](int operation) {
                    if (controller_) {
                        controller_->applySelectedPathOperation(operation);
                    }
                    if (shape_) {
                        ShapeOptions o = shape_->get();
                        o.pathOperation = operation;
                        shape_->set(o);
                    }
                },
                [this]() {
                    PictureView* view = controller_ ? controller_->view() : nullptr;
                    return view && view->has_document()
                        && controller_->activeTool() == ToolId::PathSelection
                        && !controller_->dragging() && !controller_->transformSessionActive()
                        && path_selection_target_editable(*view)
                        && path_subpath_count(*view) >= 2;
                },
                [this]() {
                    if (controller_) controller_->mergeShapeComponents();
                });
            const auto operationActions = operations.menu->actions();
            for (int i = 1; i <= 4; ++i) {
                auto* action = operationActions.at(i);
                connect(operations.menu, &QMenu::aboutToShow, action, [this, action]() {
                    PictureView* view = controller_ ? controller_->view() : nullptr;
                    const bool components = controller_ && controller_->pathSelectedComponentCount() > 0;
                    const int layers = view && !components
                        ? path_selected_shape_layer_operation_state(*view) : 0;
                    action->setEnabled(layers >= 0);
                    action->setToolTip(layers < 0
                        ? tr("Select visible, unlocked shape layers with supported masks in one group")
                        : tr("Apply to selected components or shape layers, or set the operation for drawing"));
                });
            }
            operations.sync(shape_ ? shape_->get().pathOperation : 0);
            if (controller_) {
                connect(controller_, &ToolController::shapeOptionsChanged, page,
                        [sync = operations.sync, this]() {
                            sync(shape_ ? shape_->get().pathOperation : 0);
                        });
            }
            layout->addWidget(operations.button);

            auto* arrange = new QToolButton(page);
            arrange->setObjectName(QStringLiteral("optionsPathArrangement"));
            arrange->setText(tr("Align and Distribute"));
            arrange->setToolButtonStyle(Qt::ToolButtonTextOnly);
            arrange->setPopupMode(QToolButton::InstantPopup);
            auto* arrangeMenu = new QMenu(arrange);
            const QStringList labels = {tr("Align Left"), tr("Align Horizontal Centers"),
                tr("Align Right"), tr("Align Top"), tr("Align Vertical Centers"),
                tr("Align Bottom"), tr("Distribute Horizontal Centers"), tr("Distribute Vertical Centers"),
                tr("Distribute Left Edges"), tr("Distribute Right Edges"),
                tr("Distribute Top Edges"), tr("Distribute Bottom Edges")};
            for (int i = 0; i < labels.size(); ++i) {
                if (i == 6) {
                    arrangeMenu->addSeparator();
                }
                auto* action = arrangeMenu->addAction(labels[i]);
                action->setObjectName(QStringLiteral("optionsPathArrange%1").arg(i));
                connect(arrangeMenu, &QMenu::aboutToShow, action, [this, action, i]() {
                    action->setEnabled(controller_ && controller_->pathSelectedComponentCount() >= (i < 6 ? 2 : 3));
                });
                connect(action, &QAction::triggered, page, [this, i]() {
                    if (controller_) controller_->arrangeSelectedPathComponents(i);
                });
            }
            arrangeMenu->addSeparator();
            auto* edges = arrangeMenu->addAction(tr("Align Edges"));
            edges->setObjectName(QStringLiteral("optionsPathAlignEdges"));
            connect(arrangeMenu, &QMenu::aboutToShow, edges, [this, edges]() {
                edges->setEnabled(controller_ && controller_->pathSelectionCanEditShape()
                    && controller_->pathSelectedComponentCount() > 0);
            });
            connect(edges, &QAction::triggered, page, [this]() {
                if (controller_) controller_->alignSelectedPathEdges();
            });
            arrange->setMenu(arrangeMenu);
            layout->addWidget(arrange);
        }
        auto* display = new QToolButton(page);
        display->setObjectName(QStringLiteral("optionsPathDisplay"));
        display->setIcon(icon(QStringLiteral("view.options")));
        display->setToolTip(tr("Path Options"));
        display->setAccessibleName(tr("Path Options"));
        display->setPopupMode(QToolButton::InstantPopup);
        auto* displayMenu = new QMenu(display);
        auto* box = displayMenu->addAction(tr("Show Bounding Box"));
        box->setObjectName(QStringLiteral("optionsPathShowBoundingBox"));
        box->setCheckable(true);
        connect(box, &QAction::toggled, page, [update](bool on) {
            update([on](PenOptions& o) { o.showBoundingBox = on; });
        });
        auto* color = new QToolButton(displayMenu);
        color->setObjectName(QStringLiteral("optionsPathLineColor"));
        color->setText(tr("Path Color..."));
        color->setToolButtonStyle(Qt::ToolButtonTextOnly);
        auto* colorAction = new QWidgetAction(displayMenu);
        colorAction->setDefaultWidget(color);
        displayMenu->addAction(colorAction);
        connect(color, &QToolButton::clicked, page, [this, page, update]() {
            if (!controller_) return;
            const QColor picked = QColorDialog::getColor(pen_->get().pathLineColor, page, tr("Path Color"));
            if (picked.isValid()) update([picked](PenOptions& o) { o.pathLineColor = picked; });
        });
        auto* width = new NumericField(tr("Thickness:"),
            numericConfig(0.5, 3.0, 0.5, 1, QStringLiteral(" px"), false,
                          QStringLiteral("optionsPathLineWidth")), displayMenu);
        auto* widthAction = new QWidgetAction(displayMenu);
        widthAction->setDefaultWidget(width);
        displayMenu->addAction(widthAction);
        connect(width, &NumericField::valueChanged, page, [update](double v) {
            update([v](PenOptions& o) { o.pathLineWidth = v; });
        });
        display->setMenu(displayMenu);
        layout->addWidget(display);
        const auto sync = [this, scope, constrain, box, width]() {
            const PenOptions o = controller_ ? pen_->get() : PenOptions{};
            const QSignalBlocker a(scope), b(constrain), c(box), d(width);
            scope->setCurrentIndex(o.pathAllLayers ? 1 : 0);
            constrain->setChecked(o.constrainPathDragging);
            box->setChecked(o.showBoundingBox);
            width->setValue(o.pathLineWidth);
        };
        sync();
        if (controller_) connect(controller_, &ToolController::penOptionsChanged, page, sync);
    } else if (id == ToolId::Pen) {
        auto* autoAdd = new QCheckBox(QCoreApplication::translate("PicturaUi", "Auto Add/Delete"), page);
        autoAdd->setObjectName(QStringLiteral("optionsPenAutoAddDelete"));
        autoAdd->setChecked(initial.autoAddDelete);
        layout->addWidget(autoAdd);
        connect(autoAdd, &QCheckBox::toggled, this,
                [update](bool on) { update([on](PenOptions& o) { o.autoAddDelete = on; }); });
        auto* rubber = new QCheckBox(QCoreApplication::translate("PicturaUi", "Rubber Band"), page);
        rubber->setObjectName(QStringLiteral("optionsPenRubberBand"));
        rubber->setChecked(initial.rubberBand);
        auto* gear = new QToolButton(page);
        gear->setIcon(icon(QStringLiteral("view.options")));
        gear->setToolTip(tr("Pen Options"));
        gear->setAccessibleName(tr("Pen Options"));
        gear->setObjectName(QStringLiteral("optionsPenSettings"));
        gear->setPopupMode(QToolButton::InstantPopup);
        auto* settings = new QMenu(gear);
        auto* rubberAction = new QWidgetAction(settings);
        rubberAction->setDefaultWidget(rubber);
        settings->addAction(rubberAction);
        gear->setMenu(settings);
        layout->addWidget(gear);
        if (controller_) {
            connect(controller_, &ToolController::penOptionsChanged, page, [this, rubber, autoAdd]() {
                const QSignalBlocker a(rubber), b(autoAdd);
                rubber->setChecked(pen_->get().rubberBand);
                autoAdd->setChecked(pen_->get().autoAddDelete);
            });
        }
        connect(rubber, &QCheckBox::toggled, this,
                [update](bool on) { update([on](PenOptions& o) { o.rubberBand = on; }); });
    } else {
        auto* fit = new NumericField(
            QCoreApplication::translate("PicturaUi", "Curve Fit:"),
            numericConfig(0.5, 10, 0.5, 1, QStringLiteral(" px"), false,
                          QStringLiteral("optionsFreeformPenCurveFit")),
            page);
        fit->setValue(initial.curveFit);
        layout->addWidget(fit);
        connect(fit, &NumericField::valueChanged, this,
                [update](double v) { update([v](PenOptions& o) { o.curveFit = v; }); });
        auto* magnetic = new QCheckBox(QCoreApplication::translate("PicturaUi", "Magnetic"), page);
        magnetic->setObjectName(QStringLiteral("optionsFreeformPenMagnetic"));
        magnetic->setChecked(initial.magnetic);
        layout->addWidget(magnetic);
        auto* width = new NumericField(QCoreApplication::translate("PicturaUi", "Width"),
            numericConfig(1, 256, 1, 0, QStringLiteral(" px"), true,
                          QStringLiteral("optionsMagneticPenWidth")), page);
        auto* contrast = new NumericField(QCoreApplication::translate("PicturaUi", "Contrast"),
            numericConfig(1, 100, 1, 0, QStringLiteral("%"), true,
                          QStringLiteral("optionsMagneticPenContrast")), page);
        auto* frequency = new NumericField(QCoreApplication::translate("PicturaUi", "Frequency"),
            numericConfig(0, 100, 1, 0, QString(), true,
                          QStringLiteral("optionsMagneticPenFrequency")), page);
        auto* pressure = new QCheckBox(QCoreApplication::translate("PicturaUi", "Pen Pressure"), page);
        pressure->setObjectName(QStringLiteral("optionsMagneticPenPressure"));
        width->setValue(initial.magneticWidth);
        contrast->setValue(initial.magneticContrast);
        frequency->setValue(initial.magneticFrequency);
        pressure->setChecked(initial.magneticPressure);
        for (QWidget* field : QList<QWidget*>{width, contrast, frequency, pressure}) {
            layout->addWidget(field);
            field->setVisible(initial.magnetic);
            connect(magnetic, &QCheckBox::toggled, field, &QWidget::setVisible);
        }
        connect(magnetic, &QCheckBox::toggled, this,
                [update](bool v) { update([v](PenOptions& o) { o.magnetic = v; }); });
        connect(width, &NumericField::valueChanged, this,
                [update](double v) { update([v](PenOptions& o) { o.magneticWidth = qRound(v); }); });
        connect(contrast, &NumericField::valueChanged, this,
                [update](double v) { update([v](PenOptions& o) { o.magneticContrast = qRound(v); }); });
        connect(frequency, &NumericField::valueChanged, this,
                [update](double v) { update([v](PenOptions& o) { o.magneticFrequency = qRound(v); }); });
        connect(pressure, &QCheckBox::toggled, this,
                [update](bool v) { update([v](PenOptions& o) { o.magneticPressure = v; }); });
        if (controller_) {
            connect(controller_, &ToolController::penOptionsChanged, page,
                    [this, magnetic, width, contrast, frequency, pressure]() {
                const PenOptions o = pen_->get();
                const QSignalBlocker a(magnetic), b(width), c(contrast), d(frequency), e(pressure);
                magnetic->setChecked(o.magnetic);
                width->setValue(o.magneticWidth);
                contrast->setValue(o.magneticContrast);
                frequency->setValue(o.magneticFrequency);
                pressure->setChecked(o.magneticPressure);
                width->setVisible(o.magnetic);
                contrast->setVisible(o.magnetic);
                frequency->setVisible(o.magnetic);
                pressure->setVisible(o.magnetic);
            });
        }
    }
    layout->addStretch(1);
    return page;
}

void OptionsBar::buildPenComponentCommands(ToolId id, QWidget* page, QHBoxLayout* layout)
{
    struct Target {
        QPointer<PictureView> view;
        int row = -2;
        QString layer;
        int components = 0;
        quint64 generation = 0;
        int history = -1;
        std::vector<double> outline;
    };
    const auto target = [this, id]() -> Target {
        PictureView* view = controller_ ? controller_->view() : nullptr;
        const ToolHandler* handler = controller_ ? controller_->handlerFor(id) : nullptr;
        if (!view || !view->has_document() || controller_->activeTool() != id
            || pen_->get().mode == 2 || !handler || handler->canToolUndo()
            || controller_->dragging() || controller_->transformSessionActive()
            || path_editing_subpath(*view) >= 0) {
            return {};
        }
        const int row = paths_active(*view);
        if (row != -2) {
            if (!path_selection_target_editable(*view)) {
                return {};
            }
            const auto outline = path_target_outline(*view);
            return {QPointer<PictureView>(view), row, row == -4 ? view->active_layer_path() : QString(),
                    path_subpath_count(*view), view->document_generation(), view->history_index(),
                    {outline.begin(), outline.end()}};
        }
        if (pen_->get().mode != 0 || !path_editable_shape_layer(*view)) {
            return {};
        }
        const auto outline = shape_active_outline(*view);
        const int count = int(std::count_if(outline.begin(), outline.end(),
                                            [](double value) { return std::isnan(value); }));
        return {QPointer<PictureView>(view), row, view->active_layer_path(), count, view->document_generation(),
                view->history_index(), {outline.begin(), outline.end()}};
    };
    const auto handoff = [this, target](bool merge) {
        const Target before = target();
        if (before.components < (merge ? 2 : 1)) {
            return;
        }
        controller_->setActiveTool(ToolId::PathSelection);
        if (!before.view || controller_->activeTool() != ToolId::PathSelection
            || controller_->view() != before.view.data()) {
            return;
        }
        if (before.view->document_generation() != before.generation
            || before.view->history_index() != before.history
            || paths_active(*before.view) != before.row
            || (!before.layer.isEmpty() && before.view->active_layer_path() != before.layer)
            || !path_selection_target_editable(*before.view)) {
            return;
        }
        const auto outline = path_target_outline(*before.view);
        if (outline.size() != before.outline.size()
            || !std::equal(outline.begin(), outline.end(), before.outline.begin(),
                           [](double a, double b) { return a == b || (std::isnan(a) && std::isnan(b)); })) {
            return;
        }
        if (merge) {
            controller_->mergeShapeComponents();
        }
    };
    const auto addMenu = [page, layout](const QString& name, const QString& label, int glyph) {
        auto* button = new QToolButton(page);
        button->setObjectName(name);
        button->setIcon(shapePathMenuIcon(glyph));
        button->setToolTip(label);
        button->setAccessibleName(label);
        button->setPopupMode(QToolButton::InstantPopup);
        auto* menu = new QMenu(button);
        button->setMenu(menu);
        layout->addWidget(button);
        return menu;
    };
    const auto operations = buildPathOperationsMenu(
        page, QStringLiteral("optionsPenPathOperations"),
        QStringLiteral("optionsPenPathOperations"),
        QStringLiteral("optionsPenMergeShapeComponents"),
        [this]() { return shape_ ? shape_->get().pathOperation : 0; },
        [this](int operation) {
            if (shape_) {
                ShapeOptions o = shape_->get();
                o.pathOperation = operation;
                shape_->set(o);
            }
        },
        [target]() { return target().components >= 2; },
        [handoff]() { handoff(true); });
    operations.merge->setToolTip(tr("Switch to Path Selection and merge overlapping components"));
    operations.sync(shape_ ? shape_->get().pathOperation : 0);
    if (controller_) {
        connect(controller_, &ToolController::shapeOptionsChanged, page,
                [sync = operations.sync, this]() {
                    sync(shape_ ? shape_->get().pathOperation : 0);
                });
    }
    layout->addWidget(operations.button);

    auto* arrangement = addMenu(QStringLiteral("optionsPenPathArrangement"), tr("Align and Distribute"), 1);
    auto* select = arrangement->addAction(tr("Select Components to Align or Distribute"));
    select->setObjectName(QStringLiteral("optionsPenSelectComponents"));
    connect(select, &QAction::triggered, page, [handoff]() { handoff(false); });
    connect(arrangement, &QMenu::aboutToShow, page,
            [target, select]() { select->setEnabled(target().components > 0); });
}

} // namespace pictura
