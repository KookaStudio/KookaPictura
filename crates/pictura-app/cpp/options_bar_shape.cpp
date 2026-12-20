// The options bar of the shape tools (Rectangle, Rounded Rectangle, Ellipse,
// Polygon, Line, Custom Shape), laid out as CS6's: Mode, Fill, Stroke (width
// and type), W / link / H, the path operation / alignment / arrangement
// menus, the geometry gear, the tool's own field (Radius, Sides, Weight, or
// the Shape picker), and Align Edges. Part of OptionsBar; split from
// options_bar.cpp along the page seam.
//
// Every tool has its own page, so each page re-reads the shared ShapeOptions
// on `shapeOptionsChanged` (an edit on another page, or the active shape layer
// mirrored by the tool).
//
// ponytail: width units are pixels rather than points, and the path alignment /
// arrangement menus are disabled stubs.

#include "options_bar.h"
#include "path_mirror.h"
#include <QtCore/QCoreApplication>
#include "preset_store.h"
#include "preset_manager.h"

#include "color_picker_dialog.h"
#include "gradient_fill_dialog.h"
#include "icons.h"
#include "panels/numeric_field.h"
#include "panels/style_preset_button.h"
#include "pattern_fill_dialog.h"

#include "api/layers_bridge.h"

#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QPointer>
#include <QtCore/QSignalBlocker>
#include <QtCore/QStringList>
#include <QtGui/QLinearGradient>
#include <QtGui/QActionGroup>
#include <QtGui/QPainter>
#include <QtGui/QPixmap>
#include <QtWidgets/QButtonGroup>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QRadioButton>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidgetAction>

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

namespace pictura {

namespace {

// A Fill / Stroke swatch: the colour, or white with a red slash for None.
QIcon swatchIcon(bool on, const QColor& color)
{
    QPixmap pixmap(22, 16);
    pixmap.fill(on ? color : QColor(Qt::white));
    QPainter painter(&pixmap);
    if (!on) {
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setPen(QPen(QColor(0xd0, 0x20, 0x20), 2));
        painter.drawLine(2, 14, 20, 2);
    }
    painter.setPen(QColor(0x40, 0x40, 0x40));
    painter.drawRect(0, 0, 21, 15);
    return QIcon(pixmap);
}

// A Fill / Stroke swatch for a solid, gradient, or pattern source.
QIcon appearanceIcon(bool on, int kind, const QColor& color)
{
    if (!on) {
        return swatchIcon(false, color);
    }
    if (kind == 2) {
        QPixmap pixmap(22, 16);
        QPainter painter(&pixmap);
        QLinearGradient gradient(0, 0, 22, 0);
        gradient.setColorAt(0.0, Qt::black);
        gradient.setColorAt(1.0, Qt::white);
        painter.fillRect(0, 0, 22, 16, gradient);
        painter.setPen(QColor(0x40, 0x40, 0x40));
        painter.drawRect(0, 0, 21, 15);
        return QIcon(pixmap);
    }
    if (kind == 3) {
        QPixmap pixmap(22, 16);
        pixmap.fill(Qt::white);
        QPainter painter(&pixmap);
        painter.fillRect(0, 0, 11, 8, QColor(0x80, 0x80, 0x80));
        painter.fillRect(11, 8, 11, 8, QColor(0x80, 0x80, 0x80));
        painter.setPen(QColor(0x40, 0x40, 0x40));
        painter.drawRect(0, 0, 21, 15);
        return QIcon(pixmap);
    }
    return swatchIcon(true, color);
}

} // namespace

// The three path-menu glyphs, drawn rather than shipped: combined squares,
// aligned bars, and stacked squares.
QIcon shapePathMenuIcon(int which)
{
    const QColor ink(0xd0, 0xd0, 0xd0);
    QPixmap pixmap(18, 18);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setPen(QPen(ink, 1.2));
    if (which == 0) {
        painter.drawRect(2, 2, 9, 9);
        painter.drawRect(7, 7, 9, 9);
    } else if (which == 1) {
        painter.drawLine(2, 2, 2, 16);
        painter.fillRect(4, 4, 10, 3, ink);
        painter.fillRect(4, 10, 6, 3, ink);
    } else {
        painter.drawRect(5, 1, 10, 7);
        painter.drawRect(3, 5, 10, 7);
        painter.drawRect(1, 9, 10, 7);
    }
    return QIcon(pixmap);
}

namespace {

// The five Path Operations glyphs plus Merge, drawn rather than shipped.
QIcon shapePathOperationIcon(int operation)
{
    const QColor ink(0xd0, 0xd0, 0xd0);
    QPixmap pixmap(18, 18);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(QPen(ink, 1.2));
    switch (operation) {
    case 0: // New Layer
        painter.drawRect(4, 4, 10, 10);
        break;
    case 1: // Combine Shapes
        painter.drawRect(2, 2, 9, 9);
        painter.drawRect(7, 7, 9, 9);
        break;
    case 2: { // Subtract Front Shape
        painter.drawRect(2, 2, 10, 10);
        QPen dashed(ink, 1.2);
        dashed.setStyle(Qt::DashLine);
        painter.setPen(dashed);
        painter.drawRect(7, 7, 9, 9);
        break;
    }
    case 3: // Intersect Shape Areas
        painter.drawRect(2, 2, 9, 9);
        painter.drawRect(7, 7, 9, 9);
        painter.fillRect(7, 7, 4, 4, ink);
        break;
    case 4: // Exclude Overlapping Shapes
        painter.drawRect(2, 2, 9, 9);
        painter.drawRect(7, 7, 9, 9);
        painter.fillRect(2, 2, 5, 9, ink);
        painter.fillRect(11, 7, 5, 9, ink);
        break;
    default: // Merge Shape Components
        painter.fillRect(3, 3, 8, 8, ink);
        painter.fillRect(7, 7, 8, 8, ink);
        painter.drawRect(3, 3, 12, 12);
        break;
    }
    return QIcon(pixmap);
}

QToolButton* disabledMenuButton(QWidget* page, int glyph, const QString& name,
                                const QString& what)
{
    auto* button = new QToolButton(page);
    button->setObjectName(name);
    button->setIcon(shapePathMenuIcon(glyph));
    button->setEnabled(false);
    button->setToolTip(QCoreApplication::translate("PicturaUi", "%1: not implemented yet").arg(what));
    return button;
}

void addForm(QMenu* menu, QWidget* form)
{
    auto* action = new QWidgetAction(menu);
    action->setDefaultWidget(form);
    menu->addAction(action);
}

::rust::Vec<double> customShapeSize(const QByteArray& preset)
{
    const ::rust::Slice<const std::uint8_t> bytes(
        reinterpret_cast<const std::uint8_t*>(preset.constData()), size_t(preset.size()));
    return shape_custom_size(bytes);
}

QIcon pickerIcon(int index, int size)
{
    return QIcon(QPixmap::fromImage(shape_custom_preview(index, size)));
}

} // namespace

OptionsBar::PathOperationsMenu OptionsBar::buildPathOperationsMenu(
    QWidget* page, const QString& buttonName, const QString& actionPrefix,
    const QString& mergeActionName, std::function<int()> current,
    std::function<void(int)> select, std::function<bool()> canMerge,
    std::function<void()> merge)
{
    auto* button = new QToolButton(page);
    button->setObjectName(buttonName);
    button->setToolTip(QCoreApplication::translate("PicturaUi", "Path operations"));
    button->setAccessibleName(QCoreApplication::translate("PicturaUi", "Path operations"));
    button->setPopupMode(QToolButton::InstantPopup);
    auto* menu = new QMenu(button);
    auto* group = new QActionGroup(menu);
    group->setExclusive(true);
    struct Entry {
        const char* label;
        const char* tip;
    };
    const Entry entries[] = {
        {"New Layer", "Create a new shape layer or path when drawing"},
        {"Combine Shapes", "Combine the new outline with the active shape or path"},
        {"Subtract Front Shape", "Subtract the new outline from the active shape or path"},
        {"Intersect Shape Areas", "Keep only the overlap with the active shape or path"},
        {"Exclude Overlapping Shapes", "Keep both outlines except their overlap"},
    };
    QList<QAction*> actions;
    for (int i = 0; i < 5; ++i) {
        QAction* action = menu->addAction(shapePathOperationIcon(i),
            QCoreApplication::translate("PicturaUi", entries[i].label));
        action->setObjectName(actionPrefix + QString::number(i));
        action->setToolTip(QCoreApplication::translate("PicturaUi", entries[i].tip));
        action->setCheckable(true);
        action->setData(i);
        group->addAction(action);
        actions.push_back(action);
    }
    menu->addSeparator();
    QAction* mergeAction = menu->addAction(shapePathOperationIcon(5),
        QCoreApplication::translate("PicturaUi", "Merge Shape Components"));
    mergeAction->setObjectName(mergeActionName);
    mergeAction->setToolTip(QCoreApplication::translate("PicturaUi",
        "Merge overlapping components of the active path"));
    const auto sync = [button, actions](int operation) {
        const int index = std::clamp(operation, 0, 4);
        for (int i = 0; i < actions.size(); ++i) {
            if (QAction* action = actions.value(i)) {
                action->setChecked(i == index);
            }
        }
        button->setIcon(shapePathOperationIcon(index));
    };
    for (QAction* action : actions) {
        const int operation = action->data().toInt();
        connect(action, &QAction::triggered, page, [select, sync, operation]() {
            if (select) {
                select(operation);
            }
            sync(operation);
        });
    }
    connect(mergeAction, &QAction::triggered, page, [merge]() {
        if (merge) {
            merge();
        }
    });
    connect(menu, &QMenu::aboutToShow, page, [sync, current, canMerge, mergeAction]() {
        sync(current ? current() : 0);
        if (canMerge) {
            mergeAction->setEnabled(canMerge());
        }
    });
    button->setMenu(menu);
    PathOperationsMenu out;
    out.button = button;
    out.menu = menu;
    out.merge = mergeAction;
    out.sync = sync;
    return out;
}

// The page: see the file comment.
QWidget* OptionsBar::buildShapePage(ToolId id)
{
    auto* page = new QWidget(stack_);
    auto* layout = new QHBoxLayout(page);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->addWidget(toolButton(id, page));

    const ShapeOptions initial = controller_ ? shape_->get() : ShapeOptions{};
    const ShapeUpdate update = [this](const std::function<void(ShapeOptions&)>& edit) {
        if (controller_) {
            ShapeOptions o = shape_->get();
            edit(o);
            shape_->set(o);
        }
    };
    // Re-reads, run with the page's signals blocked on every shapeOptionsChanged.
    auto syncs = std::make_shared<ShapeSyncs>();

    auto* mode = new QComboBox(page);
    mode->setObjectName(QStringLiteral("optionsShapeMode"));
    mode->setToolTip(QCoreApplication::translate("PicturaUi", "Pick tool mode"));
    mode->addItems({QCoreApplication::translate("PicturaUi", "Shape"), QCoreApplication::translate("PicturaUi", "Path"), QCoreApplication::translate("PicturaUi", "Pixels")});
    layout->addWidget(mode);
    connect(mode, &QComboBox::currentIndexChanged, this,
            [update](int i) { update([i](ShapeOptions& o) { o.mode = i; }); });
    syncs->push_back([mode](const ShapeOptions& o) { mode->setCurrentIndex(o.mode); });

    auto* mirror = makeMirrorCombo(page, QStringLiteral("optionsShapeMirror"), initial.mirrorAxis);
    layout->addWidget(mirror);
    connect(mirror, &QComboBox::currentIndexChanged, this,
            [update](int i) { update([i](ShapeOptions& o) { o.mirrorAxis = i; }); });
    syncs->push_back([mirror](const ShapeOptions& o) { mirror->setCurrentIndex(o.mirrorAxis); });

    buildShapeAppearance(page, layout, update, *syncs);

    // W / link / H: the active shape layer's size; disabled without one.
    auto* width = new NumericField(QCoreApplication::translate("PicturaUi", "W:"),
                                   numericConfig(0.01, 300000, 1, 2, QStringLiteral(" px"), false,
                                                 QStringLiteral("optionsShapeWidth")),
                                   page);
    auto* link = new QToolButton(page);
    link->setObjectName(QStringLiteral("optionsShapeLinkSize"));
    link->setIcon(icon(QStringLiteral("layers.link")));
    link->setCheckable(true);
    link->setToolTip(QCoreApplication::translate("PicturaUi", "Link shape width and height"));
    auto* height = new NumericField(QCoreApplication::translate("PicturaUi", "H:"),
                                    numericConfig(0.01, 300000, 1, 2, QStringLiteral(" px"), false,
                                                  QStringLiteral("optionsShapeHeight")),
                                    page);
    layout->addWidget(width);
    layout->addWidget(link);
    layout->addWidget(height);
    connect(link, &QToolButton::toggled, this,
            [update](bool on) { update([on](ShapeOptions& o) { o.linkSize = on; }); });
    connect(width, &NumericField::valueCommitted, this, [update](double w) {
        update([w](ShapeOptions& o) {
            if (o.linkSize && o.activeWidth > 0.0) {
                o.activeHeight *= w / o.activeWidth;
            }
            o.activeWidth = w;
        });
    });
    connect(height, &NumericField::valueCommitted, this, [update](double h) {
        update([h](ShapeOptions& o) {
            if (o.linkSize && o.activeHeight > 0.0) {
                o.activeWidth *= h / o.activeHeight;
            }
            o.activeHeight = h;
        });
    });
    syncs->push_back([width, height, link](const ShapeOptions& o) {
        const bool active = o.activeWidth > 0.0;
        width->setEnabled(active);
        height->setEnabled(active);
        link->setChecked(o.linkSize);
        width->setValue(active ? o.activeWidth : 0.0);
        height->setValue(active ? o.activeHeight : 0.0);
    });

    const auto pathOps = buildPathOperationsMenu(
        page, QStringLiteral("optionsShapePathOperations"),
        QStringLiteral("optionsShapePathOperations"),
        QStringLiteral("optionsShapeMergeShapeComponents"),
        [this]() { return shape_ ? shape_->get().pathOperation : 0; },
        [update](int operation) {
            update([operation](ShapeOptions& o) { o.pathOperation = operation; });
        },
        [this, id]() {
            PictureView* view = controller_ ? controller_->view() : nullptr;
            if (!view || !view->has_document() || controller_->activeTool() != id
                || controller_->dragging() || controller_->transformSessionActive() || !shape_) {
                return false;
            }
            const int mode = shape_->get().mode;
            if (mode == 2) {
                return false;
            }
            if (mode == 1) {
                if (!path_selection_target_editable(*view)) {
                    return false;
                }
                const auto outline = path_target_outline(*view);
                return std::count_if(outline.begin(), outline.end(),
                                     [](double value) { return std::isnan(value); }) >= 2;
            }
            if (!path_editable_shape_layer(*view)) {
                return false;
            }
            const auto outline = shape_active_outline(*view);
            return std::count_if(outline.begin(), outline.end(),
                                 [](double value) { return std::isnan(value); }) >= 2;
        },
        [this]() {
            if (controller_) {
                controller_->mergeShapeComponents();
            }
        });
    layout->addWidget(pathOps.button);
    layout->addWidget(disabledMenuButton(page, 1, QStringLiteral("optionsShapePathAlignment"),
                                         QCoreApplication::translate("PicturaUi", "Path alignment")));
    layout->addWidget(disabledMenuButton(page, 2, QStringLiteral("optionsShapePathArrangement"),
                                         QCoreApplication::translate("PicturaUi", "Path arrangement")));
    syncs->push_back([sync = pathOps.sync](const ShapeOptions& o) { sync(o.pathOperation); });

    layout->addWidget(id == ToolId::Line ? buildArrowheadsButton(page, initial, update)
                                         : buildShapeGeometryButton(id, page, update, *syncs));

    if (id == ToolId::RoundedRectangle) {
        auto* radius = new NumericField(
            QCoreApplication::translate("PicturaUi", "Radius:"),
            numericConfig(0, 1000, 1, 0, QStringLiteral(" px"), true,
                          QStringLiteral("optionsShapeRadius")),
            page);
        radius->setValue(initial.radius);
        layout->addWidget(radius);
        connect(radius, &NumericField::valueChanged, this,
                [update](double v) { update([v](ShapeOptions& o) { o.radius = v; }); });
    } else if (id == ToolId::Polygon) {
        auto* sides = new NumericField(
            QCoreApplication::translate("PicturaUi", "Sides:"),
            numericConfig(3, 100, 1, 0, QString(), true, QStringLiteral("optionsShapeSides")),
            page);
        sides->setValue(initial.sides);
        layout->addWidget(sides);
        connect(sides, &NumericField::valueChanged, this,
                [update](double v) { update([v](ShapeOptions& o) { o.sides = qRound(v); }); });
    } else if (id == ToolId::Line) {
        auto* weight = new NumericField(
            QCoreApplication::translate("PicturaUi", "Weight:"),
            numericConfig(1, 1000, 1, 0, QStringLiteral(" px"), true,
                          QStringLiteral("optionsShapeWeight")),
            page);
        weight->setValue(initial.weight);
        layout->addWidget(weight);
        connect(weight, &NumericField::valueChanged, this,
                [update](double v) { update([v](ShapeOptions& o) { o.weight = v; }); });
    } else if (id == ToolId::CustomShape) {
        layout->addWidget(new QLabel(QCoreApplication::translate("PicturaUi", "Shape:"), page));
        layout->addWidget(buildShapePicker(page, update, *syncs));
    }

    // Fill Pixels mode: the paint blend, opacity, and anti-aliasing CS6 shows
    // only while the mode selector is on Pixels.
    auto* pixelsMode = new QComboBox(page);
    pixelsMode->setObjectName(QStringLiteral("optionsShapePixelsMode"));
    pixelsMode->setToolTip(QCoreApplication::translate("PicturaUi", "Set the fill blend mode"));
    pixelsMode->addItem(QCoreApplication::translate("PicturaUi", "Normal"), 0);
    pixelsMode->addItem(QCoreApplication::translate("PicturaUi", "Dissolve"), 1);
    pixelsMode->addItem(QCoreApplication::translate("PicturaUi", "Behind"), 2);
    pixelsMode->addItem(QCoreApplication::translate("PicturaUi", "Clear"), 3);
    pixelsMode->addItem(QCoreApplication::translate("PicturaUi", "Multiply"), 4);
    layout->addWidget(pixelsMode);
    auto* pixelsOpacity = new NumericField(
        QCoreApplication::translate("PicturaUi", "Opacity:"),
        numericConfig(0, 100, 1, 0, QStringLiteral("%"), true,
                      QStringLiteral("optionsShapePixelsOpacity")),
        page);
    layout->addWidget(pixelsOpacity);
    auto* pixelsAntialias =
        new QCheckBox(QCoreApplication::translate("PicturaUi", "Anti-aliased"), page);
    pixelsAntialias->setObjectName(QStringLiteral("optionsShapePixelsAntialias"));
    layout->addWidget(pixelsAntialias);
    connect(pixelsMode, &QComboBox::currentIndexChanged, this,
            [update, pixelsMode](int) {
                update([pixelsMode](ShapeOptions& o) { o.paintMode = pixelsMode->currentData().toInt(); });
            });
    connect(pixelsOpacity, &NumericField::valueChanged, this,
            [update](double v) { update([v](ShapeOptions& o) { o.paintOpacity = qRound(v); }); });
    connect(pixelsAntialias, &QCheckBox::toggled, this,
            [update](bool on) { update([on](ShapeOptions& o) { o.paintAntialias = on; }); });
    syncs->push_back([pixelsMode, pixelsOpacity, pixelsAntialias](const ShapeOptions& o) {
        const bool pixels = o.mode == 2;
        pixelsMode->setVisible(pixels);
        pixelsOpacity->setVisible(pixels);
        pixelsAntialias->setVisible(pixels);
        pixelsMode->setCurrentIndex(pixelsMode->findData(o.paintMode));
        pixelsOpacity->setValue(o.paintOpacity);
        pixelsAntialias->setChecked(o.paintAntialias);
    });

    auto* alignEdges = new QCheckBox(QCoreApplication::translate("PicturaUi", "Align Edges"), page);
    alignEdges->setObjectName(QStringLiteral("optionsShapeAlignEdges"));
    alignEdges->setToolTip(QCoreApplication::translate("PicturaUi", "Snap straight horizontal and vertical edges to pixels"));
    layout->addWidget(alignEdges);
    connect(alignEdges, &QCheckBox::toggled, this,
            [update](bool on) { update([on](ShapeOptions& o) { o.alignEdges = on; }); });
    syncs->push_back(
        [alignEdges](const ShapeOptions& o) { alignEdges->setChecked(o.alignEdges); });

    auto* style = new StylePresetButton(
        QStringLiteral("optionsShapeStyle"), initial.stylePreset,
        [update](const QByteArray& preset) {
            update([preset](ShapeOptions& o) { o.stylePreset = preset; });
        },
        page);
    layout->addWidget(style);
    syncs->push_back([style](const ShapeOptions& o) {
        style->setStyle(o.stylePreset);
        style->setVisible(o.mode == 0);
    });
    layout->addStretch(1);

    const auto syncAll = [this, page, syncs]() {
        const ShapeOptions o = controller_ ? shape_->get() : ShapeOptions{};
        std::vector<std::unique_ptr<QSignalBlocker>> blocks;
        for (QObject* child : page->findChildren<QObject*>()) {
            blocks.push_back(std::make_unique<QSignalBlocker>(child));
        }
        for (const auto& sync : *syncs) {
            sync(o);
        }
    };
    syncAll();
    if (controller_) {
        connect(controller_, &ToolController::shapeOptionsChanged, page, syncAll);
        connect(controller_, &ToolController::colorsChanged, page, syncAll);
    }
    return page;
}

ShapeOptions readShapeLayerOptions(const PictureView& view, ShapeOptions o)
{
    o.activeWidth = o.activeHeight = 0.0;
    const auto info = shape_active(view);
    if (info.size() != 8) return o;
    o.activeWidth = info[0];
    o.activeHeight = info[1];
    const QJsonObject root = QJsonDocument::fromJson(shape_active_style(view).toUtf8()).object();
    const QJsonObject fill = root.value(QStringLiteral("fill")).toObject();
    const int fk = fill.value(QStringLiteral("kind")).toInt(1);
    o.fillEnabled = fk != 0;
    o.fillKind = qMax(1, fk);
    if (fk == 1) o.fillColor = QColor::fromRgba(QRgb(quint32(fill.value(QStringLiteral("color")).toDouble())));
    o.fillGradient = fill.value(QStringLiteral("gradient")).toString();
    o.fillPattern = fill.value(QStringLiteral("pattern")).toString();
    const QJsonObject stroke = root.value(QStringLiteral("stroke")).toObject();
    const int sk = stroke.value(QStringLiteral("kind")).toInt(1);
    o.strokeEnabled = sk != 0;
    o.strokeKind = qMax(1, sk);
    if (sk == 1) o.strokeColor = QColor::fromRgba(QRgb(quint32(stroke.value(QStringLiteral("color")).toDouble())));
    o.strokeGradient = stroke.value(QStringLiteral("gradient")).toString();
    o.strokePattern = stroke.value(QStringLiteral("pattern")).toString();
    o.strokeWidth = stroke.value(QStringLiteral("width")).toDouble(3.0);
    o.strokeAlign = stroke.value(QStringLiteral("align")).toInt(1);
    o.strokeLine = stroke.value(QStringLiteral("line")).toInt(0);
    return o;
}

void OptionsBar::buildPathShapeControls(ToolId id, QWidget* page, QHBoxLayout* layout)
{
    auto* group = new QWidget(page);
    auto* row = new QHBoxLayout(group);
    row->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(group);
    const bool drawing = id == ToolId::Pen || id == ToolId::FreeformPen;
    const auto canEdit = [this, drawing, id]() {
        PictureView* view = controller_ ? controller_->view() : nullptr;
        if (!view || controller_->activeTool() != id || !view->has_document()) {
            return false;
        }
        if (!drawing) {
            return controller_->pathSelectionCanEditShape();
        }
        return pen_->get().mode == 0 && paths_active(*view) == -2
            && path_selection_target_editable(*view) && !controller_->dragging()
            && !controller_->transformSessionActive();
    };
    const auto layer = [this, drawing, canEdit]() -> PictureView* {
        PictureView* view = canEdit() ? controller_->view() : nullptr;
        return view && (!drawing || path_editable_shape_layer(*view)) ? view : nullptr;
    };
    const auto read = [this, layer]() {
        ShapeOptions o = controller_ ? shape_->get() : ShapeOptions{};
        o.activeWidth = o.activeHeight = 0.0;
        PictureView* view = layer();
        return view ? readShapeLayerOptions(*view, o) : o;
    };
    const ShapeUpdate update = [this, read, layer, canEdit, drawing](const std::function<void(ShapeOptions&)>& edit) {
        if (!canEdit()) {
            return;
        }
        PictureView* view = layer();
        if (!view) {
            ShapeOptions defaults = shape_->get();
            edit(defaults);
            shape_->set(defaults);
            return;
        }
        const ShapeOptions before = read();
        if (!drawing && (before.activeWidth <= 0.0 || before.activeHeight <= 0.0)) {
            return;
        }
        ShapeOptions after = before;
        edit(after);
        if (before.linkSize != after.linkSize) {
            ShapeOptions stored = shape_->get();
            stored.linkSize = after.linkSize;
            shape_->set(stored);
        }
        if (before.fillEnabled != after.fillEnabled || before.fillKind != after.fillKind
            || before.fillColor != after.fillColor || before.fillGradient != after.fillGradient
            || before.fillPattern != after.fillPattern) {
            const QByteArray gradient = after.fillGradient.toUtf8(), pattern = after.fillPattern.toUtf8();
            shape_set_active_fill_style(*view, after.fillEnabled ? after.fillKind : 0,
                after.fillColor.rgba(), ::rust::Str(gradient.constData(), size_t(gradient.size())),
                ::rust::Str(pattern.constData(), size_t(pattern.size())));
        }
        if (before.strokeEnabled != after.strokeEnabled || before.strokeKind != after.strokeKind
            || before.strokeColor != after.strokeColor || before.strokeGradient != after.strokeGradient
            || before.strokePattern != after.strokePattern || before.strokeWidth != after.strokeWidth
            || before.strokeAlign != after.strokeAlign || before.strokeLine != after.strokeLine) {
            const QByteArray gradient = after.strokeGradient.toUtf8(), pattern = after.strokePattern.toUtf8();
            shape_set_active_stroke_style(*view, after.strokeEnabled ? after.strokeKind : 0,
                after.strokeColor.rgba(), ::rust::Str(gradient.constData(), size_t(gradient.size())),
                ::rust::Str(pattern.constData(), size_t(pattern.size())), after.strokeWidth,
                after.strokeAlign, after.strokeLine);
        }
        if (before.activeWidth != after.activeWidth || before.activeHeight != after.activeHeight)
            shape_resize_active(*view, after.activeWidth, after.activeHeight);
    };
    auto syncs = std::make_shared<ShapeSyncs>();
    buildShapeAppearance(group, row, update, *syncs, read, canEdit);
    auto* width = new NumericField(tr("W:"), numericConfig(0.01, 300000, 1, 2,
        QStringLiteral(" px"), false, QStringLiteral("optionsShapeWidth")), group);
    auto* link = new QToolButton(group);
    link->setObjectName(QStringLiteral("optionsShapeLinkSize"));
    link->setIcon(icon(QStringLiteral("layers.link")));
    link->setCheckable(true);
    auto* height = new NumericField(tr("H:"), numericConfig(0.01, 300000, 1, 2,
        QStringLiteral(" px"), false, QStringLiteral("optionsShapeHeight")), group);
    row->addWidget(width); row->addWidget(link); row->addWidget(height);
    connect(link, &QToolButton::toggled, page, [update](bool on) {
        update([on](ShapeOptions& o) { o.linkSize = on; });
    });
    connect(width, &NumericField::valueCommitted, page, [update](double w) {
        update([w](ShapeOptions& o) { if (o.linkSize && o.activeWidth > 0) o.activeHeight *= w / o.activeWidth; o.activeWidth = w; });
    });
    connect(height, &NumericField::valueCommitted, page, [update](double h) {
        update([h](ShapeOptions& o) { if (o.linkSize && o.activeHeight > 0) o.activeWidth *= h / o.activeHeight; o.activeHeight = h; });
    });
    syncs->push_back([width, height, link](const ShapeOptions& o) {
        link->setChecked(o.linkSize);
        width->setValue(o.activeWidth);
        height->setValue(o.activeHeight);
    });
    const auto sync = [this, group, syncs, read, canEdit, drawing, width, height, link]() {
        const ShapeOptions o = read();
        const bool dimensions = o.activeWidth > 0.0 && o.activeHeight > 0.0;
        group->setVisible(!drawing || !controller_ || pen_->get().mode == 0);
        group->setEnabled(canEdit() && (drawing || dimensions));
        width->setEnabled(dimensions);
        height->setEnabled(dimensions);
        link->setEnabled(dimensions);
        if (drawing) {
            group->setToolTip(dimensions ? tr("Edit the selected shape")
                                         : tr("Appearance for the next shape"));
        }
        std::vector<std::unique_ptr<QSignalBlocker>> blocks;
        for (QObject* child : group->findChildren<QObject*>())
            blocks.push_back(std::make_unique<QSignalBlocker>(child));
        for (const auto& fn : *syncs) fn(o);
    };
    sync();
    if (controller_) {
        connect(controller_, &ToolController::pathTransformContextChanged, page, sync);
        connect(controller_, &ToolController::shapeOptionsChanged, page, sync);
        connect(controller_, &ToolController::activeToolChanged, page, [sync](ToolId) { sync(); });
        if (drawing) {
            connect(controller_, &ToolController::penOptionsChanged, page, sync);
            connect(controller_, &ToolController::toolSessionChanged, page, sync);
            connect(controller_, &ToolController::colorsChanged, page, sync);
        }
    }
}

// Fill and Stroke swatches, the stroke width, and the stroke type pop-up
// (line type and Align).
void OptionsBar::buildShapeAppearance(QWidget* page, QHBoxLayout* layout,
                                      const ShapeUpdate& update, ShapeSyncs& syncs,
                                      const std::function<ShapeOptions()>& read,
                                      const std::function<bool()>& canEdit)
{
    const auto current = read ? read : [this]() { return controller_ ? shape_->get() : ShapeOptions{}; };
    const auto unchanged = [this, canEdit](PictureView* view) -> std::function<bool()> {
        if (!canEdit) return []() { return true; };
        if (!view || !controller_) return []() { return false; };
        const QPointer<PictureView> guarded(view);
        const auto generation = view->document_generation();
        const int history = view->history_index();
        const ToolId tool = controller_->activeTool();
        const QString path = view->active_layer_path();
        const int row = paths_active(*view);
        const QString key = path_selection_target_key(*view);
        const QString style = shape_active_style(*view);
        const auto raw = shape_active_outline(*view);
        const std::vector<double> outline(raw.begin(), raw.end());
        return [this, canEdit, guarded, generation, history, tool, path, row, key, style, outline]() {
            if (!guarded || !controller_ || controller_->view() != guarded.data()
                || guarded->document_generation() != generation || guarded->history_index() != history
                || controller_->activeTool() != tool || guarded->active_layer_path() != path
                || paths_active(*guarded) != row || path_selection_target_key(*guarded) != key
                || shape_active_style(*guarded) != style || !canEdit()) {
                return false;
            }
            const auto current = shape_active_outline(*guarded);
            return current.size() == outline.size()
                && std::equal(current.begin(), current.end(), outline.begin(),
                              [](double a, double b) { return a == b || (std::isnan(a) && std::isnan(b)); });
        };
    };
    const auto swatch = [this, page, layout, update, current, read, unchanged](bool fill) {
        auto* label =
            new QLabel(fill ? QCoreApplication::translate("PicturaUi", "Fill:") : QCoreApplication::translate("PicturaUi", "Stroke:"), page);
        auto* button = new QToolButton(page);
        button->setObjectName(fill ? QStringLiteral("optionsShapeFill")
                                   : QStringLiteral("optionsShapeStroke"));
        button->setPopupMode(QToolButton::InstantPopup);
        button->setIconSize(QSize(22, 16));
        auto* menu = new QMenu(button);
        QAction* none = menu->addAction(QCoreApplication::translate("PicturaUi", "No Color"));
        none->setObjectName(button->objectName() + QStringLiteral("None"));
        QAction* solid = menu->addAction(QCoreApplication::translate("PicturaUi", "Solid Color..."));
        solid->setObjectName(button->objectName() + QStringLiteral("Solid"));
        QAction* gradient = menu->addAction(QCoreApplication::translate("PicturaUi", "Gradient..."));
        gradient->setObjectName(button->objectName() + QStringLiteral("Gradient"));
        QAction* pattern = menu->addAction(QCoreApplication::translate("PicturaUi", "Pattern..."));
        pattern->setObjectName(button->objectName() + QStringLiteral("Pattern"));
        button->setMenu(menu);
        connect(none, &QAction::triggered, this, [update, fill]() {
            update([fill](ShapeOptions& o) { (fill ? o.fillEnabled : o.strokeEnabled) = false; });
        });
        connect(solid, &QAction::triggered, this, [this, update, fill, button, current, read, unchanged]() {
            PictureView* target = read && controller_ ? controller_->view() : nullptr;
            const auto validTarget = unchanged(target);
            const ShapeOptions o = current();
            QColor start = o.strokeColor;
            if (fill) {
                start = o.fillColor.isValid() || !controller_ ? o.fillColor
                                                               : controller_->foreground();
            }
            const QColor picked = ColorPickerDialog::getColor(
                start, button,
                fill ? QCoreApplication::translate("PicturaUi", "Fill Color") : QCoreApplication::translate("PicturaUi", "Stroke Color"));
            if (!picked.isValid() || !validTarget()) {
                return;
            }
            update([fill, picked](ShapeOptions& s) {
                if (fill) {
                    s.fillEnabled = true;
                    s.fillKind = 1;
                    s.fillColor = picked;
                } else {
                    s.strokeEnabled = true;
                    s.strokeKind = 1;
                    s.strokeColor = picked;
                }
            });
        });
        connect(gradient, &QAction::triggered, this, [this, update, fill, button, current, read, unchanged]() {
            PictureView* target = read && controller_ ? controller_->view() : nullptr;
            const auto validTarget = unchanged(target);
            const ShapeOptions o = current();
            QString payload;
            const QString initial = fill ? o.fillGradient : o.strokeGradient;
            if (!GradientFillDialog::getFill(initial, button, &payload)
                || !validTarget()) {
                return;
            }
            update([fill, payload](ShapeOptions& s) {
                if (fill) {
                    s.fillEnabled = true;
                    s.fillKind = 2;
                    s.fillGradient = payload;
                } else {
                    s.strokeEnabled = true;
                    s.strokeKind = 2;
                    s.strokeGradient = payload;
                }
            });
        });
        connect(pattern, &QAction::triggered, this, [this, update, fill, button, current, read, unchanged]() {
            PictureView* view = controller_ ? controller_->view() : nullptr;
            if (!view) {
                return;
            }
            const auto validTarget = unchanged(read ? view : nullptr);
            const ShapeOptions o = current();
            QString payload;
            const QString initial = fill ? o.fillPattern : o.strokePattern;
            if (!PatternFillDialog::getFill(*view, initial, button, &payload)
                || !validTarget()) {
                return;
            }
            update([fill, payload](ShapeOptions& s) {
                if (fill) {
                    s.fillEnabled = true;
                    s.fillKind = 3;
                    s.fillPattern = payload;
                } else {
                    s.strokeEnabled = true;
                    s.strokeKind = 3;
                    s.strokePattern = payload;
                }
            });
        });
        layout->addWidget(label);
        layout->addWidget(button);
        return button;
    };
    QToolButton* fill = swatch(true);
    QToolButton* stroke = swatch(false);
    syncs.push_back([this, fill, stroke](const ShapeOptions& o) {
        QColor fillColor = o.fillColor;
        if (!fillColor.isValid()) {
            fillColor = controller_ ? controller_->foreground() : QColor(Qt::black);
        }
        fill->setIcon(appearanceIcon(o.fillEnabled, o.fillKind, fillColor));
        stroke->setIcon(appearanceIcon(o.strokeEnabled, o.strokeKind, o.strokeColor));
    });

    auto* strokeWidth = new NumericField(
        QString(),
        numericConfig(1, 250, 1, 0, QStringLiteral(" px"), true,
                      QStringLiteral("optionsShapeStrokeWidth")),
        page);
    strokeWidth->setToolTip(QCoreApplication::translate("PicturaUi", "Set shape stroke width"));
    layout->addWidget(strokeWidth);
    connect(strokeWidth, &NumericField::valueChanged, this,
            [update](double v) { update([v](ShapeOptions& o) { o.strokeWidth = v; }); });

    auto* type = new QToolButton(page);
    type->setObjectName(QStringLiteral("optionsShapeStrokeType"));
    type->setText(QStringLiteral("——"));
    type->setToolTip(QCoreApplication::translate("PicturaUi", "Set shape stroke type"));
    type->setPopupMode(QToolButton::InstantPopup);
    auto* menu = new QMenu(type);
    auto* form = new QWidget(menu);
    auto* grid = new QFormLayout(form);
    auto* line = new QComboBox(form);
    line->setObjectName(QStringLiteral("optionsShapeStrokeLine"));
    line->addItems({QCoreApplication::translate("PicturaUi", "Solid"), QCoreApplication::translate("PicturaUi", "Dashed"), QCoreApplication::translate("PicturaUi", "Dotted")});
    auto* align = new QComboBox(form);
    align->setObjectName(QStringLiteral("optionsShapeStrokeAlign"));
    align->addItems({QCoreApplication::translate("PicturaUi", "Inside"), QCoreApplication::translate("PicturaUi", "Center"), QCoreApplication::translate("PicturaUi", "Outside")});
    grid->addRow(QCoreApplication::translate("PicturaUi", "Line:"), line);
    grid->addRow(QCoreApplication::translate("PicturaUi", "Align:"), align);
    addForm(menu, form);
    type->setMenu(menu);
    layout->addWidget(type);
    connect(align, &QComboBox::currentIndexChanged, this,
            [update](int i) { update([i](ShapeOptions& o) { o.strokeAlign = i; }); });
    connect(line, &QComboBox::currentIndexChanged, this,
            [update](int i) { update([i](ShapeOptions& o) { o.strokeLine = i; }); });
    syncs.push_back([strokeWidth, type, align, line, read](const ShapeOptions& o) {
        const bool activeShape = bool(read) && o.activeWidth > 0.0 && o.activeHeight > 0.0;
        strokeWidth->setEnabled(!activeShape || o.strokeEnabled);
        type->setEnabled(!activeShape || o.strokeEnabled);
        strokeWidth->setValue(o.strokeWidth);
        align->setCurrentIndex(o.strokeAlign);
        line->setCurrentIndex(o.strokeLine);
    });
}

// The geometry gear: Unconstrained / Square, Circle, or Defined Proportions /
// Fixed Size (W, H) and From Center for the box tools; the star and smoothing
// for the Polygon.
QToolButton* OptionsBar::buildShapeGeometryButton(ToolId id, QWidget* page,
                                                  const ShapeUpdate& update, ShapeSyncs& syncs)
{
    auto* button = new QToolButton(page);
    button->setObjectName(QStringLiteral("optionsShapeGeometry"));
    button->setIcon(icon(QStringLiteral("view.options")));
    button->setToolTip(QCoreApplication::translate("PicturaUi", "Set additional shape and path options"));
    button->setPopupMode(QToolButton::InstantPopup);
    auto* menu = new QMenu(button);
    auto* form = new QWidget(menu);
    auto* box = new QVBoxLayout(form);
    if (id == ToolId::Polygon) {
        auto* smoothCorners = new QCheckBox(QCoreApplication::translate("PicturaUi", "Smooth Corners"), form);
        smoothCorners->setObjectName(QStringLiteral("optionsShapeSmoothCorners"));
        auto* star = new QCheckBox(QCoreApplication::translate("PicturaUi", "Star"), form);
        star->setObjectName(QStringLiteral("optionsShapeStar"));
        auto* indent = new NumericField(
            QCoreApplication::translate("PicturaUi", "Indent Sides By:"),
            numericConfig(1, 99, 1, 0, QStringLiteral("%"), true,
                          QStringLiteral("optionsShapeIndent")),
            form);
        auto* smoothIndents = new QCheckBox(QCoreApplication::translate("PicturaUi", "Smooth Indents"), form);
        smoothIndents->setObjectName(QStringLiteral("optionsShapeSmoothIndents"));
        box->addWidget(smoothCorners);
        box->addWidget(star);
        box->addWidget(indent);
        box->addWidget(smoothIndents);
        connect(smoothCorners, &QCheckBox::toggled, this,
                [update](bool on) { update([on](ShapeOptions& o) { o.smoothCorners = on; }); });
        connect(star, &QCheckBox::toggled, this,
                [update](bool on) { update([on](ShapeOptions& o) { o.star = on; }); });
        connect(indent, &NumericField::valueChanged, this,
                [update](double v) { update([v](ShapeOptions& o) { o.indent = v; }); });
        connect(smoothIndents, &QCheckBox::toggled, this,
                [update](bool on) { update([on](ShapeOptions& o) { o.smoothIndents = on; }); });
        syncs.push_back([smoothCorners, star, indent, smoothIndents](const ShapeOptions& o) {
            smoothCorners->setChecked(o.smoothCorners);
            star->setChecked(o.star);
            indent->setValue(o.indent);
            indent->setEnabled(o.star);
            smoothIndents->setChecked(o.smoothIndents);
            smoothIndents->setEnabled(o.star);
        });
    } else {
        QString constrained = QCoreApplication::translate("PicturaUi", "Square");
        if (id == ToolId::Ellipse) {
            constrained = QCoreApplication::translate("PicturaUi", "Circle");
        } else if (id == ToolId::CustomShape) {
            constrained = QCoreApplication::translate("PicturaUi", "Defined Proportions");
        }
        auto* group = new QButtonGroup(form);
        QStringList labels = {QCoreApplication::translate("PicturaUi", "Unconstrained"), constrained,
                              QCoreApplication::translate("PicturaUi", "Fixed Size")};
        labels.push_back(QCoreApplication::translate("PicturaUi", "Proportional"));
        if (id == ToolId::CustomShape) {
            labels.push_back(QCoreApplication::translate("PicturaUi", "Defined Size"));
        }
        for (int i = 0; i < labels.size(); ++i) {
            auto* radio = new QRadioButton(labels[i], form);
            radio->setObjectName(QStringLiteral("optionsShapeGeometry%1").arg(i));
            group->addButton(radio, i);
            if (id == ToolId::CustomShape && i == 4) {
                radio->setEnabled(false);
            }
            box->addWidget(radio);
        }
        auto* size = new QHBoxLayout;
        auto* fixedW = new NumericField(
            QCoreApplication::translate("PicturaUi", "W:"),
            numericConfig(0.01, 300000, 1, 2, QStringLiteral(" px"), false,
                          QStringLiteral("optionsShapeFixedWidth")),
            form);
        auto* fixedH = new NumericField(
            QCoreApplication::translate("PicturaUi", "H:"),
            numericConfig(0.01, 300000, 1, 2, QStringLiteral(" px"), false,
                          QStringLiteral("optionsShapeFixedHeight")),
            form);
        size->addWidget(fixedW);
        size->addWidget(fixedH);
        box->addLayout(size);
        auto* ratio = new QHBoxLayout;
        auto* proportionW = new NumericField(
            QCoreApplication::translate("PicturaUi", "W:"),
            numericConfig(0.01, 1000, 1, 2, QString(), true,
                          QStringLiteral("optionsShapeProportionWidth")),
            form);
        auto* proportionH = new NumericField(
            QCoreApplication::translate("PicturaUi", "H:"),
            numericConfig(0.01, 1000, 1, 2, QString(), true,
                          QStringLiteral("optionsShapeProportionHeight")),
            form);
        ratio->addWidget(proportionW);
        ratio->addWidget(proportionH);
        box->addLayout(ratio);
        auto* fromCenter = new QCheckBox(QCoreApplication::translate("PicturaUi", "From Center"), form);
        fromCenter->setObjectName(QStringLiteral("optionsShapeFromCenter"));
        box->addWidget(fromCenter);
        QCheckBox* snap = nullptr;
        if (id == ToolId::Rectangle || id == ToolId::RoundedRectangle) {
            snap = new QCheckBox(QCoreApplication::translate("PicturaUi", "Snap To Pixels"), form);
            snap->setObjectName(QStringLiteral("optionsShapeSnapToPixels"));
            box->addWidget(snap);
            connect(snap, &QCheckBox::toggled, this,
                    [update](bool on) { update([on](ShapeOptions& o) { o.snapToPixels = on; }); });
        }
        connect(group, &QButtonGroup::idClicked, this,
                [update](int i) { update([i](ShapeOptions& o) { o.geometry = i; }); });
        connect(fixedW, &NumericField::valueChanged, this,
                [update](double v) { update([v](ShapeOptions& o) { o.fixedWidth = v; }); });
        connect(fixedH, &NumericField::valueChanged, this,
                [update](double v) { update([v](ShapeOptions& o) { o.fixedHeight = v; }); });
        connect(proportionW, &NumericField::valueChanged, this,
                [update](double v) { update([v](ShapeOptions& o) { o.proportionWidth = v; }); });
        connect(proportionH, &NumericField::valueChanged, this,
                [update](double v) { update([v](ShapeOptions& o) { o.proportionHeight = v; }); });
        connect(fromCenter, &QCheckBox::toggled, this,
                [update](bool on) { update([on](ShapeOptions& o) { o.fromCenter = on; }); });
        syncs.push_back([group, fixedW, fixedH, proportionW, proportionH, fromCenter, snap, id](const ShapeOptions& o) {
            const bool knownSize = id == ToolId::CustomShape && customShapeSize(o.customPreset).size() == 2;
            if (id == ToolId::CustomShape) {
                if (auto* defined = group->button(4)) defined->setEnabled(knownSize);
            }
            const int geometry = o.geometry == 4 && !knownSize ? 0 : o.geometry;
            if (QAbstractButton* b = group->button(geometry)) {
                b->setChecked(true);
            }
            fixedW->setValue(o.fixedWidth);
            fixedH->setValue(o.fixedHeight);
            fixedW->setEnabled(o.geometry == 2);
            fixedH->setEnabled(o.geometry == 2);
            proportionW->setValue(o.proportionWidth);
            proportionH->setValue(o.proportionHeight);
            proportionW->setEnabled(o.geometry == 3);
            proportionH->setEnabled(o.geometry == 3);
            fromCenter->setChecked(o.fromCenter);
            if (snap) {
                snap->setChecked(o.snapToPixels);
            }
        });
    }
    addForm(menu, form);
    button->setMenu(menu);
    return button;
}

// The Custom Shape picker and its shared library actions.
QToolButton* OptionsBar::buildShapePicker(QWidget* page, const ShapeUpdate& update,
                                          ShapeSyncs& syncs)
{
    auto* button = new QToolButton(page);
    button->setObjectName(QStringLiteral("optionsShapeCustom"));
    button->setToolTip(QCoreApplication::translate("PicturaUi", "Click to open Custom Shape picker"));
    button->setIconSize(QSize(24, 24));
    button->setPopupMode(QToolButton::InstantPopup);
    auto* menu = new QMenu(button);
    auto* panel = new QWidget(menu);
    auto* grid = new QGridLayout(panel);
    auto* list = new QListWidget(panel);
    list->setObjectName(QStringLiteral("optionsShapeCustomGrid"));
    list->setViewMode(QListView::IconMode);
    list->setIconSize(QSize(32, 32));
    list->setGridSize(QSize(40, 40));
    list->setResizeMode(QListView::Adjust);
    list->setMovement(QListView::Static);
    list->setMinimumSize(250, 130);
    auto& store = PresetStore::current();
    const auto rebuild = [list, &store] {
        const QSignalBlocker block(list);
        list->clear();
        for (const auto& row : store.rows(PresetType::CustomShapes)) {
            const int index = row.values.value(QStringLiteral("index")).toInt(-1);
            auto* item = new QListWidgetItem(index < 0 ? QIcon(QPixmap::fromImage(row.preview))
                                                       : pickerIcon(index, 64), QString(), list);
            item->setToolTip(row.name);
            item->setData(Qt::UserRole, index);
            if (index < 0) { item->setData(Qt::UserRole + 1, row.native); }
        }
    };
    const auto reconcile = [this, rebuild, list, button, update] {
        rebuild();
        if (!shape_) return;
        const ShapeOptions current = shape_->get();
        for (int row = 0; row < list->count(); ++row) {
            const auto* item = list->item(row);
            const auto data = item->data(Qt::UserRole + 1).toByteArray();
            if ((!data.isEmpty() && data == current.customPreset)
                || (data.isEmpty() && current.customPreset.isEmpty()
                    && item->data(Qt::UserRole).toInt() == current.custom)) {
                if (current.geometry == 4 && customShapeSize(data).size() != 2) {
                    update([](ShapeOptions& o) { o.geometry = 0; });
                }
                const QSignalBlocker block(list);
                list->setCurrentRow(row);
                button->setIcon(item->icon());
                return;
            }
        }
        if (list->count() == 0) {
            button->setIcon(QIcon());
            update([](ShapeOptions& o) {
                o.custom = -1;
                o.customPreset.clear();
                if (o.geometry == 4) o.geometry = 0;
            });
        } else {
            const auto* item = list->item(0);
            const int index = item->data(Qt::UserRole).toInt();
            const QByteArray preset = item->data(Qt::UserRole + 1).toByteArray();
            update([index, preset](ShapeOptions& o) {
                o.custom = qMax(0, index); o.customPreset = preset;
                if (o.geometry == 4 && customShapeSize(preset).size() != 2) o.geometry = 0;
            });
        }
    };
    reconcile();
    connect(&store, &PresetStore::changed, list, [reconcile](int type) {
        if (type == int(PresetType::CustomShapes)) reconcile();
    });
    auto* gear = new QToolButton(panel);
    gear->setObjectName(QStringLiteral("optionsShapeCustomGear"));
    gear->setIcon(icon(QStringLiteral("view.options")));
    gear->setPopupMode(QToolButton::InstantPopup);
    auto* gearMenu = new QMenu(gear);
    QAction* reset = gearMenu->addAction(QCoreApplication::translate("PicturaUi", "Reset Shapes..."));
    reset->setObjectName(QStringLiteral("optionsShapeCustomReset"));
    const auto libraryAction = [this, gearMenu, menu](const QString& label, const QString& name,
                                                       const QString& action) {
        QAction* item = gearMenu->addAction(label);
        item->setObjectName(name);
        connect(item, &QAction::triggered, this, [this, menu, action] {
            menu->close();
            if (action == QStringLiteral("load")) pickCustomShapeLibrary(window(), false);
            else if (action == QStringLiteral("replace")) pickCustomShapeLibrary(window(), true);
            else if (action == QStringLiteral("save")) saveCustomShapeLibrary(window());
            else openPresetManager(window(), PresetType::CustomShapes);
        });
    };
    libraryAction(tr("Load Shapes..."), QStringLiteral("optionsShapeCustomLoad"), QStringLiteral("load"));
    libraryAction(tr("Save Shapes..."), QStringLiteral("optionsShapeCustomSave"), QStringLiteral("save"));
    libraryAction(tr("Replace Shapes..."), QStringLiteral("optionsShapeCustomReplace"), QStringLiteral("replace"));
    libraryAction(tr("Preset Manager..."), QStringLiteral("optionsShapeCustomManager"), {});
    gear->setMenu(gearMenu);
    grid->addWidget(list, 0, 0);
    grid->addWidget(gear, 0, 1, Qt::AlignTop);
    addForm(menu, panel);
    button->setMenu(menu);
    connect(list, &QListWidget::currentRowChanged, this, [update, list, menu](int row) {
        if (row >= 0) {
            const int index = list->item(row)->data(Qt::UserRole).toInt();
            const QByteArray preset = list->item(row)->data(Qt::UserRole + 1).toByteArray();
            update([index, preset](ShapeOptions& o) {
                o.custom = qMax(0, index); o.customPreset = preset;
                if (o.geometry == 4 && customShapeSize(preset).size() != 2) o.geometry = 0;
            });
            menu->close();
        }
    });
    connect(reset, &QAction::triggered, this,
            [this, update, &store]() {
                if (QMessageBox::question(window(), tr("Reset Shapes"), tr("Restore the default shapes?"))
                    != QMessageBox::Yes) {
                    return;
                }
                QString error;
                if (store.reset(PresetType::CustomShapes, false, &error)) {
                    update([](ShapeOptions& o) { o.custom = 0; o.customPreset.clear(); });
                } else {
                    QMessageBox::warning(window(), tr("Reset Shapes"), error);
                }
            });
    syncs.push_back([button, list](const ShapeOptions& o) {
        for (int row = 0; row < list->count(); ++row) {
            const auto* item = list->item(row);
            const auto data = item->data(Qt::UserRole + 1).toByteArray();
            if ((!data.isEmpty() && data == o.customPreset)
                || (data.isEmpty() && o.customPreset.isEmpty() && item->data(Qt::UserRole).toInt() == o.custom)) {
                list->setCurrentRow(row);
                button->setIcon(item->icon());
                return;
            }
        }
        list->setCurrentRow(-1);
        button->setIcon(QIcon());
    });
    return button;
}

// The Line's arrowheads: Start / End and their Width, Length (both % of the
// weight), and Concavity, under the Line's geometry gear.
QToolButton* OptionsBar::buildArrowheadsButton(QWidget* page, const ShapeOptions& initial,
                                               const ShapeUpdate& update)
{
    auto* button = new QToolButton(page);
    button->setObjectName(QStringLiteral("optionsShapeArrowheads"));
    button->setIcon(icon(QStringLiteral("view.options")));
    button->setToolTip(QCoreApplication::translate("PicturaUi", "Arrowheads"));
    button->setPopupMode(QToolButton::InstantPopup);
    auto* menu = new QMenu(button);
    auto* form = new QWidget(menu);
    auto* layout = new QFormLayout(form);
    layout->addRow(new QLabel(QCoreApplication::translate("PicturaUi", "Arrowheads"), form));
    auto* start = new QCheckBox(QCoreApplication::translate("PicturaUi", "Start"), form);
    start->setObjectName(QStringLiteral("optionsShapeArrowStart"));
    start->setChecked(initial.arrowStart);
    auto* end = new QCheckBox(QCoreApplication::translate("PicturaUi", "End"), form);
    end->setObjectName(QStringLiteral("optionsShapeArrowEnd"));
    end->setChecked(initial.arrowEnd);
    layout->addRow(start);
    layout->addRow(end);
    connect(start, &QCheckBox::toggled, this,
            [update](bool on) { update([on](ShapeOptions& o) { o.arrowStart = on; }); });
    connect(end, &QCheckBox::toggled, this,
            [update](bool on) { update([on](ShapeOptions& o) { o.arrowEnd = on; }); });
    const auto field = [&](const QString& label, double lo, double hi, double value,
                           const QString& name, double ShapeOptions::*member) {
        auto* f = new NumericField(
            label, numericConfig(lo, hi, 1, 0, QStringLiteral("%"), true, name), form);
        f->setValue(value);
        layout->addRow(f);
        connect(f, &NumericField::valueChanged, this, [update, member](double v) {
            update([v, member](ShapeOptions& o) { o.*member = v; });
        });
    };
    field(QCoreApplication::translate("PicturaUi", "Width:"), 10, 1000, initial.arrowWidth,
          QStringLiteral("optionsShapeArrowWidth"), &ShapeOptions::arrowWidth);
    field(QCoreApplication::translate("PicturaUi", "Length:"), 10, 5000, initial.arrowLength,
          QStringLiteral("optionsShapeArrowLength"), &ShapeOptions::arrowLength);
    field(QCoreApplication::translate("PicturaUi", "Concavity:"), -50, 50, initial.arrowConcavity,
          QStringLiteral("optionsShapeArrowConcavity"), &ShapeOptions::arrowConcavity);
    addForm(menu, form);
    button->setMenu(menu);
    return button;
}

} // namespace pictura
