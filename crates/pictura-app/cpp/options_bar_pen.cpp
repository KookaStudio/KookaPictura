// The options bars of the Pen, Freeform Pen, and Path Selection tools.
// Part of OptionsBar; split from options_bar.cpp along the page seam.

#include "options_bar.h"

#include "api/layers_bridge.h"
#include "icons.h"
#include <QtCore/QCoreApplication>

#include "panels/numeric_field.h"
#include "panels/style_preset_button.h"
#include "path_mirror.h"

#include <QtCore/QSignalBlocker>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QColorDialog>
#include <QtWidgets/QWidgetAction>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QMenu>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QToolButton>

namespace pictura {

// The Pen and Freeform Pen bars: Mode (Shape / Path / Pixels). The Pen adds
// Auto Add/Delete (on) and Rubber Band (off; CS6 keeps it in a pop-up); the
// Freeform Pen adds Curve Fit (2 px) and a Magnetic option. Both carry the
// Kooka-extension Mirror combo (#691). The Path Selection bar offers Merge
// Shape Components and Show Bounding Box (off).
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
            buildPathShapeControls(page, layout);
            auto* operations = new QToolButton(page);
            operations->setObjectName(QStringLiteral("optionsPathOperations"));
            operations->setText(tr("Path Operations"));
            operations->setToolButtonStyle(Qt::ToolButtonTextOnly);
            operations->setPopupMode(QToolButton::InstantPopup);
            auto* menu = new QMenu(operations);
            auto* merge = menu->addAction(tr("Merge Shape Components"));
            merge->setObjectName(QStringLiteral("optionsMergeShapeComponents"));
            connect(menu, &QMenu::aboutToShow, page, [this, merge]() {
                const auto* view = controller_ ? controller_->view() : nullptr;
                merge->setEnabled(view && path_subpath_count(*view) >= 2);
            });
            connect(merge, &QAction::triggered, page, [this]() {
                if (controller_) controller_->mergeShapeComponents();
            });
            operations->setMenu(menu);
            layout->addWidget(operations);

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
        layout->addWidget(rubber);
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

} // namespace pictura
