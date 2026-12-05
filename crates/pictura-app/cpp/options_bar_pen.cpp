// The options bars of the Pen, Freeform Pen, and Path Selection tools.
// Part of OptionsBar; split from options_bar.cpp along the page seam.

#include "options_bar.h"

#include "api/layers_bridge.h"
#include "icons.h"
#include "tool_handler.h"
#include <QtCore/QCoreApplication>

#include "panels/numeric_field.h"

#include <QtCore/QPointer>
#include <QtCore/QSignalBlocker>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QColorDialog>
#include <QtWidgets/QWidgetAction>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QMenu>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QToolButton>

#include <algorithm>
#include <cmath>
#include <vector>

namespace pictura {

namespace {

enum class PathOperation { NewLayer, Combine, Subtract, Intersect, Exclude, Merge };

QIcon pathOperationGlyph(PathOperation operation)
{
    const QColor ink = QApplication::palette().color(QPalette::ButtonText);
    QPixmap pixmap(28, 18);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    const QPen stroke(ink, 1.3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    painter.setPen(stroke);
    painter.translate(10, 0);
    if (operation == PathOperation::NewLayer) {
        painter.drawRoundedRect(QRectF(4, 4, 10, 10), 1.0, 1.0);
    } else {
        QPainterPath back, front;
        back.addRect(QRectF(2, 2, 10, 10));
        front.addRect(QRectF(6, 6, 10, 10));
        QPainterPath result = back.united(front);
        if (operation == PathOperation::Subtract) {
            result = back.subtracted(front);
        } else if (operation == PathOperation::Intersect) {
            result = back.intersected(front);
        } else if (operation == PathOperation::Exclude) {
            result = result.subtracted(back.intersected(front));
        }
        QColor fill = ink;
        fill.setAlphaF(0.35);
        painter.fillPath(result, fill);
        if (operation != PathOperation::Combine && operation != PathOperation::Merge) {
            painter.setPen(QPen(fill, 1.3));
            painter.drawPath(back);
            painter.drawPath(front);
            painter.setPen(stroke);
        }
        painter.drawPath(result);
        if (operation == PathOperation::Merge) {
            painter.drawLine(QPointF(6, 9), QPointF(12, 9));
            painter.drawLine(QPointF(9, 6), QPointF(9, 12));
        }
    }
    painter.end();
    QIcon icon(pixmap);
    // A styled Qt menu uses the icon's On state for a checked row with an icon.
    if (operation != PathOperation::Merge) {
        QPainter checked(&pixmap);
        checked.setRenderHint(QPainter::Antialiasing);
        checked.setPen(stroke);
        const QPointF tick[] = {{1, 9}, {4, 12}, {9, 6}};
        checked.drawPolyline(tick, 3);
        checked.end();
        icon.addPixmap(pixmap, QIcon::Normal, QIcon::On);
    }
    return icon;
}

QMenu* optionsMenu(QWidget* page, QHBoxLayout* layout, const QString& name,
                   const QString& label, const QIcon& glyph)
{
    auto* button = new QToolButton(page);
    button->setObjectName(name);
    button->setIcon(glyph);
    button->setToolTip(label);
    button->setAccessibleName(label);
    button->setPopupMode(QToolButton::InstantPopup);
    auto* menu = new QMenu(button);
    button->setMenu(menu);
    layout->addWidget(button);
    return menu;
}

void addMenuPanel(QMenu* menu, QWidget* panel)
{
    auto* action = new QWidgetAction(menu);
    action->setDefaultWidget(panel);
    menu->addAction(action);
}

} // namespace

QList<QAction*> addDrawingPathOperations(QMenu& menu)
{
    menu.setObjectName(QStringLiteral("pathOperationsMenu"));
    const QStringList labels{
        QCoreApplication::translate("PicturaUi", "New Layer"),
        QCoreApplication::translate("PicturaUi", "Combine Shapes"),
        QCoreApplication::translate("PicturaUi", "Subtract Front Shape"),
        QCoreApplication::translate("PicturaUi", "Intersect Shape Areas"),
        QCoreApplication::translate("PicturaUi", "Exclude Overlapping Shapes"),
    };
    QList<QAction*> actions;
    for (int i = 0; i < labels.size(); ++i) {
        actions.append(menu.addAction(pathOperationGlyph(static_cast<PathOperation>(i)), labels[i]));
    }
    return actions;
}

QAction* addMergeShapeComponents(QMenu& menu)
{
    menu.addSeparator();
    return menu.addAction(pathOperationGlyph(PathOperation::Merge),
        QCoreApplication::translate("PicturaUi", "Merge Shape Components"));
}

void OptionsBar::buildPathDisplayMenu(QWidget* page, QHBoxLayout* layout, bool drawing)
{
    const auto title = tr("Path Options");
    auto* menu = optionsMenu(page, layout,
        drawing ? QStringLiteral("optionsPenSettings") : QStringLiteral("optionsPathDisplay"),
        title, icon(QStringLiteral("view.options")));
    auto* panel = new QWidget(menu);
    auto* grid = new QGridLayout(panel);
    grid->addWidget(new QLabel(title, panel), 0, 0, 1, 2);
    auto* sample = new QLabel(panel);
    sample->setObjectName(QStringLiteral("optionsPathLineSample"));
    sample->setFrameShape(QFrame::StyledPanel);
    grid->addWidget(sample, 1, 0, 2, 1);
    auto* width = new NumericField(tr("Thickness"),
        numericConfig(0.5, 3.0, 0.5, 1, QStringLiteral(" px"), true,
                      QStringLiteral("optionsPathLineWidth")), panel);
    grid->addWidget(width, 1, 1);
    auto* color = new QToolButton(panel);
    color->setObjectName(QStringLiteral("optionsPathLineColor"));
    color->setAccessibleName(tr("Path Color"));
    color->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    color->setPopupMode(QToolButton::InstantPopup);
    auto* colors = new QMenu(color);
    auto* reset = colors->addAction(tr("Default"));
    auto* custom = colors->addAction(tr("Choose Color..."));
    color->setMenu(colors);
    grid->addWidget(color, 2, 1);
    auto* toggle = new QCheckBox(drawing
        ? QCoreApplication::translate("PicturaUi", "Rubber Band") : tr("Show Bounding Box"), panel);
    toggle->setObjectName(drawing ? QStringLiteral("optionsPenRubberBand")
                                  : QStringLiteral("optionsPathBoundingBoxToggle"));
    if (!drawing) {
        auto* box = new QAction(toggle->text(), menu);
        box->setObjectName(QStringLiteral("optionsPathShowBoundingBox"));
        box->setCheckable(true);
        connect(box, &QAction::toggled, toggle, &QCheckBox::setChecked);
        connect(toggle, &QCheckBox::toggled, box, &QAction::setChecked);
        const auto syncBox = [this, box]() {
            const QSignalBlocker block(box);
            box->setChecked(controller_ && pen_->get().showBoundingBox);
        };
        syncBox();
        if (controller_) connect(controller_, &ToolController::penOptionsChanged, box, syncBox);
    }
    grid->addWidget(toggle, 3, 0, 1, 2);
    addMenuPanel(menu, panel);

    const auto edit = [this](auto change) {
        if (!controller_) return;
        PenOptions o = pen_->get();
        change(o);
        pen_->set(o);
    };
    connect(width, &NumericField::valueChanged, panel, [edit](double value) {
        edit([value](PenOptions& o) { o.pathLineWidth = value; });
    });
    connect(toggle, &QCheckBox::toggled, panel, [drawing, edit](bool checked) {
        edit([drawing, checked](PenOptions& o) {
            (drawing ? o.rubberBand : o.showBoundingBox) = checked;
        });
    });
    connect(reset, &QAction::triggered, panel, [edit]() {
        edit([](PenOptions& o) { o.pathLineColor = PenOptions{}.pathLineColor; });
    });
    connect(custom, &QAction::triggered, panel, [this, page, menu, edit]() {
        if (!controller_) return;
        menu->close();
        const QColor picked = QColorDialog::getColor(pen_->get().pathLineColor, page, tr("Path Color"));
        if (picked.isValid()) edit([picked](PenOptions& o) { o.pathLineColor = picked; });
    });

    const auto sync = [this, sample, width, color, toggle, drawing]() {
        const PenOptions o = controller_ ? pen_->get() : PenOptions{};
        const QSignalBlocker blockWidth(width), blockToggle(toggle);
        width->setValue(o.pathLineWidth);
        toggle->setChecked(drawing ? o.rubberBand : o.showBoundingBox);
        QPixmap preview(42, 34);
        preview.fill(Qt::transparent);
        QPainter painter(&preview);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(o.pathLineColor, o.pathLineWidth));
        painter.drawLine(4, 17, 38, 17);
        painter.end();
        sample->setPixmap(preview);
        QPixmap swatch(14, 14);
        swatch.fill(o.pathLineColor);
        color->setIcon(QIcon(swatch));
        color->setText(o.pathLineColor == PenOptions{}.pathLineColor ? tr("Default") : tr("Custom"));
    };
    sync();
    if (controller_) connect(controller_, &ToolController::penOptionsChanged, panel, sync);
}

// The Pen and Freeform Pen bars: Mode (Shape / Path / Pixels). The Pen adds
// Auto Add/Delete (on) and Rubber Band (off; CS6 keeps it in a pop-up); the
// Freeform Pen adds Curve Fit (2 px) and a Magnetic option. The Path
// Selection bar offers Merge Shape Components and Show Bounding Box (off).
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
        if (controller_) {
            connect(controller_, &ToolController::penOptionsChanged, page, [this, mode]() {
                const QSignalBlocker block(mode);
                mode->setCurrentIndex(pen_->get().mode);
            });
        }
    }
    QCheckBox* drawAlignEdges = nullptr;
    if (!selectionTool) {
        buildPathShapeControls(id, page, layout);
        buildPenComponentCommands(id, page, layout);
        auto* edges = new QCheckBox(tr("Align Edges"), page);
        edges->setObjectName(QStringLiteral("optionsPenAlignEdges"));
        edges->setToolTip(tr("Snap straight edges when drawing a new shape"));
        drawAlignEdges = edges;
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
            auto* menu = optionsMenu(page, layout, QStringLiteral("optionsPathOperations"),
                                     tr("Path Operations"), shapePathMenuIcon(0));
            const auto operations = addDrawingPathOperations(*menu);
            for (int i = 0; i < operations.size(); ++i) {
                auto* operation = operations.at(i);
                operation->setObjectName(QStringLiteral("optionsPathOperation%1").arg(i));
                operation->setEnabled(false);
                operation->setCheckable(i != 0);
                if (i != 0) {
                    connect(operation, &QAction::triggered, page, [this, i]() {
                        if (controller_) controller_->changeSelectedPathOperation(i);
                    });
                }
            }
            auto* merge = addMergeShapeComponents(*menu);
            merge->setObjectName(QStringLiteral("optionsMergeShapeComponents"));
            connect(menu, &QMenu::aboutToShow, page, [this, merge, operations]() {
                const auto* view = controller_ ? controller_->view() : nullptr;
                const bool canEdit = controller_ && controller_->pathSelectedComponentCount() > 0;
                const int current = canEdit ? controller_->selectedPathOperation() : -1;
                for (int i = 1; i < operations.size(); ++i) {
                    operations.at(i)->setEnabled(canEdit);
                    operations.at(i)->setChecked(i == current);
                }
                merge->setEnabled(view && path_selection_target_editable(*view)
                    && path_subpath_count(*view) >= 2);
            });
            connect(merge, &QAction::triggered, page, [this]() {
                if (controller_) controller_->mergeShapeComponents();
            });
            auto* arrangeMenu = optionsMenu(page, layout, QStringLiteral("optionsPathArrangement"),
                                               tr("Align and Distribute"), shapePathMenuIcon(1));
            addPathArrangementPanel(arrangeMenu);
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
            auto* stack = optionsMenu(page, layout, QStringLiteral("optionsPathStack"),
                                      tr("Path Stacking"), shapePathMenuIcon(2));
            addPathStackActions(stack);
        }
        buildPathDisplayMenu(page, layout, false);
        const auto sync = [this, scope, constrain]() {
            const PenOptions o = controller_ ? pen_->get() : PenOptions{};
            const QSignalBlocker a(scope), b(constrain);
            scope->setCurrentIndex(o.pathAllLayers ? 1 : 0);
            constrain->setChecked(o.constrainPathDragging);
        };
        sync();
        if (controller_) connect(controller_, &ToolController::penOptionsChanged, page, sync);
    } else if (id == ToolId::Pen) {
        buildPathDisplayMenu(page, layout, true);
        auto* autoAdd = new QCheckBox(QCoreApplication::translate("PicturaUi", "Auto Add/Delete"), page);
        autoAdd->setObjectName(QStringLiteral("optionsPenAutoAddDelete"));
        autoAdd->setChecked(initial.autoAddDelete);
        layout->addWidget(autoAdd);
        connect(autoAdd, &QCheckBox::toggled, this,
                [update](bool on) { update([on](PenOptions& o) { o.autoAddDelete = on; }); });
        if (controller_) {
            connect(controller_, &ToolController::penOptionsChanged, page, [this, autoAdd]() {
                const QSignalBlocker block(autoAdd);
                autoAdd->setChecked(pen_->get().autoAddDelete);
            });
        }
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
    if (drawAlignEdges) layout->addWidget(drawAlignEdges);
    layout->addStretch(1);
    return page;
}

void OptionsBar::addPathArrangementPanel(QMenu* menu)
{
    auto* panel = new QWidget(menu);
    auto* grid = new QGridLayout(panel);
    grid->addWidget(new QLabel(tr("Align"), panel), 0, 0, 1, 6);
    grid->addWidget(new QLabel(tr("Distribute"), panel), 2, 0, 1, 6);
    grid->addWidget(new QLabel(tr("Distribute Spacing"), panel), 4, 0, 1, 4);
    grid->addWidget(new QLabel(tr("Align To"), panel), 4, 4, 1, 2);
    const QStringList labels = {tr("Align Left"), tr("Align Horizontal Centers"), tr("Align Right"),
        tr("Align Top"), tr("Align Vertical Centers"), tr("Align Bottom"),
        tr("Distribute Horizontal Centers"), tr("Distribute Vertical Centers"),
        tr("Distribute Left Edges"), tr("Distribute Right Edges"),
        tr("Distribute Top Edges"), tr("Distribute Bottom Edges"),
        tr("Horizontal Spacing"), tr("Vertical Spacing")};
    const char* const icons[] = {"layer.alignLeft", "layer.alignHorizontalCenter", "layer.alignRight",
        "layer.alignTop", "layer.alignVerticalCenter", "layer.alignBottom",
        "layer.distributeHorizontalCenter", "layer.distributeVerticalCenter",
        "layer.distributeLeft", "layer.distributeRight", "layer.distributeTop",
        "layer.distributeBottom"};
    const int operations[] = {0, 1, 2, 3, 4, 5, 8, 6, 9, 10, 7, 11, 16, 17};
    for (int item = 0; item < labels.size(); ++item) {
        const int operation = operations[item];
        const bool spacing = operation >= 16;
        const QIcon glyph = spacing ? shapePathMenuIcon(4 + operation - 16)
                                    : icon(QString::fromLatin1(icons[operation]));
        auto* action = new QAction(glyph, labels.at(spacing ? 12 + operation - 16 : operation), menu);
        action->setObjectName(QStringLiteral("optionsPathArrange%1").arg(operation));
        auto* button = new QToolButton(panel);
        button->setDefaultAction(action);
        button->setToolTip(action->text());
        button->setAccessibleName(action->text());
        grid->addWidget(button, 1 + 2 * (item / 6), item % 6);
        connect(menu, &QMenu::aboutToShow, action, [this, action, operation]() {
            action->setEnabled(controller_ && controller_->pathSelectedComponentCount()
                >= (operation < 6 ? 2 : 3));
        });
        connect(action, &QAction::triggered, menu, [this, menu, operation]() {
            menu->close();
            if (controller_) controller_->arrangeSelectedPathComponents(operation);
        });
    }
    auto* alignTo = new QComboBox(panel);
    alignTo->setObjectName(QStringLiteral("optionsPathAlignTo"));
    alignTo->addItem(tr("Selection"));
    alignTo->setAccessibleName(tr("Align To"));
    grid->addWidget(alignTo, 5, 4, 1, 2);
    addMenuPanel(menu, panel);
}

void OptionsBar::addPathStackActions(QMenu* menu)
{
    const QStringList labels = {tr("Bring Shape To Front"), tr("Bring Shape Forward"),
                                tr("Send Shape Backward"), tr("Send Shape To Back")};
    for (int i = 0; i < labels.size(); ++i) {
        auto* action = menu->addAction(shapePathMenuIcon(2), labels.at(i));
        action->setObjectName(QStringLiteral("optionsPathStack%1").arg(i));
        connect(menu, &QMenu::aboutToShow, action, [this, action]() {
            const auto* view = controller_ ? controller_->view() : nullptr;
            const int count = controller_ ? controller_->pathSelectedComponentCount() : 0;
            action->setEnabled(view && count > 0 && count < path_subpath_count(*view));
        });
        connect(action, &QAction::triggered, menu, [this, i]() {
            if (controller_) controller_->arrangeSelectedPathComponents(12 + i);
        });
    }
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
    auto* operations = optionsMenu(page, layout, QStringLiteral("optionsPenPathOperations"),
                                   tr("Path Operations"), shapePathMenuIcon(0));
    const auto drawingActions = addDrawingPathOperations(*operations);
    for (int i = 0; i < drawingActions.size(); ++i) {
        auto* action = drawingActions.at(i);
        action->setObjectName(QStringLiteral("optionsPenOperation%1").arg(i));
        action->setCheckable(true);
        connect(action, &QAction::triggered, page, [this, i]() {
            if (controller_) {
                PenOptions options = pen_->get();
                options.pathOperation = i;
                pen_->set(options);
            }
        });
    }
    const auto syncOperations = [this, drawingActions]() {
        const PenOptions options = pen_->get();
        for (int i = 0; i < drawingActions.size(); ++i) {
            drawingActions.at(i)->setChecked(i == options.pathOperation);
            drawingActions.at(i)->setEnabled(options.mode != 2);
        }
    };
    syncOperations();
    if (controller_) {
        connect(controller_, &ToolController::penOptionsChanged, page, syncOperations);
    }
    auto* merge = addMergeShapeComponents(*operations);
    merge->setObjectName(QStringLiteral("optionsPenMergeShapeComponents"));
    merge->setToolTip(tr("Switch to Path Selection and merge overlapping components"));
    connect(merge, &QAction::triggered, page, [handoff]() { handoff(true); });
    connect(operations, &QMenu::aboutToShow, page,
            [target, merge]() { merge->setEnabled(target().components >= 2); });

    auto* arrangement = optionsMenu(page, layout, QStringLiteral("optionsPenPathArrangement"),
                                    tr("Align and Distribute"), shapePathMenuIcon(1));
    addPathArrangementPanel(arrangement);
    auto* select = arrangement->addAction(tr("Select Components to Align or Distribute"));
    select->setObjectName(QStringLiteral("optionsPenSelectComponents"));
    connect(select, &QAction::triggered, page, [handoff]() { handoff(false); });
    connect(arrangement, &QMenu::aboutToShow, page,
            [target, select]() { select->setEnabled(target().components > 0); });
    auto* stack = optionsMenu(page, layout, QStringLiteral("optionsPenPathStack"),
                              tr("Path Stacking"), shapePathMenuIcon(2));
    addPathStackActions(stack);
    auto* selectStack = stack->addAction(tr("Select Components to Arrange"));
    connect(selectStack, &QAction::triggered, page, [handoff]() { handoff(false); });
    connect(stack, &QMenu::aboutToShow, page,
            [target, selectStack]() { selectStack->setEnabled(target().components > 0); });
}

} // namespace pictura
