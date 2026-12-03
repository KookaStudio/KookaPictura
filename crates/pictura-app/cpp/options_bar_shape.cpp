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
#include "options_bar.h"
#include <QtCore/QCoreApplication>
#include "preset_store.h"

#include "color_picker_dialog.h"
#include "gradient_fill_dialog.h"
#include "icons.h"
#include "panels/numeric_field.h"
#include "panels/swatches_panel.h"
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
#include <QtWidgets/QApplication>
#include <QtWidgets/QButtonGroup>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMenu>
#include <QtWidgets/QRadioButton>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QStyleOptionComboBox>
#include <QtWidgets/QStylePainter>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidgetAction>

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <memory>
#include <vector>

namespace pictura {

namespace {

class StrokeStyleButton final : public QToolButton {
public:
    using QToolButton::QToolButton;

    QSize sizeHint() const override
    {
        QStyleOptionComboBox option;
        option.initFrom(this);
        return style()->sizeFromContents(QStyle::CT_ComboBox, &option, iconSize(), this);
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QStylePainter painter(this);
        QStyleOptionComboBox option;
        option.initFrom(this);
        option.currentIcon = icon();
        option.iconSize = iconSize();
        if (isDown()) option.state |= QStyle::State_Sunken;
        painter.drawComplexControl(QStyle::CC_ComboBox, option);
        painter.drawControl(QStyle::CE_ComboBoxLabel, option);
    }
};

QIcon strokeLineIcon(const QPalette& palette, int kind)
{
    QPixmap pixmap(46, 14);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    const Qt::PenStyle styles[] = {Qt::SolidLine, Qt::DashLine, Qt::DotLine};
    painter.setPen(QPen(palette.color(QPalette::ButtonText), 1.5, styles[qBound(0, kind, 2)]));
    painter.drawLine(1, 7, pixmap.width() - 2, 7);
    return QIcon(pixmap);
}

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
    const QColor ink = QApplication::palette().color(QPalette::ButtonText);
    QPixmap pixmap(18, 18);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(ink, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    if (which == 0) {
        painter.drawRect(2, 2, 9, 9);
        painter.drawRect(7, 7, 9, 9);
    } else if (which == 1) {
        painter.drawLine(2, 2, 2, 16);
        painter.fillRect(4, 4, 10, 3, ink);
        painter.fillRect(4, 10, 6, 3, ink);
    } else if (which == 2) {
        painter.drawLine(2, 8, 9, 12);
        painter.drawLine(9, 12, 16, 8);
        painter.drawLine(2, 12, 9, 16);
        painter.drawLine(9, 16, 16, 12);
        const QPointF diamond[] = {{2, 5}, {9, 1}, {16, 5}, {9, 9}};
        painter.drawPolygon(diamond, 4);
    } else if (which == 3) {
        painter.drawRoundedRect(QRectF(3, 3, 12, 12), 1.5, 1.5);
    } else {
        if (which == 5) {
            painter.translate(18, 0);
            painter.rotate(90);
        }
        painter.drawLine(1, 3, 1, 15);
        painter.drawLine(17, 3, 17, 15);
        painter.drawRoundedRect(QRectF(6, 4, 6, 10), 1, 1);
    }
    return QIcon(pixmap);
}

namespace {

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

// A white silhouette for the dark picker, as CS6 draws its shapes.
QIcon pickerIcon(int index, int size)
{
    QImage image = shape_custom_preview(index, size);
    image.invertPixels(QImage::InvertRgb);
    return QIcon(QPixmap::fromImage(image));
}

} // namespace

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

    buildShapeAppearance(page, layout, update, *syncs);

    // W / link / H: the active shape layer's size; disabled without one.
    auto* width = new NumericField(QCoreApplication::translate("PicturaUi", "W:"),
                                   numericConfig(0.01, 300000, 1, 2, QStringLiteral(" px"), false,
                                                 QStringLiteral("optionsShapeWidth")),
                                   page);
    auto* link = new QToolButton(page);
    link->setObjectName(QStringLiteral("optionsShapeLinkSize"));
    link->setIcon(icon(QStringLiteral("layers.link2")));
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

    auto* pathOps = new QToolButton(page);
    pathOps->setObjectName(QStringLiteral("optionsShapePathOperations"));
    pathOps->setIcon(shapePathMenuIcon(0));
    pathOps->setToolTip(QCoreApplication::translate("PicturaUi", "Path operations"));
    pathOps->setPopupMode(QToolButton::InstantPopup);
    auto* pathOpsMenu = new QMenu(pathOps);
    auto* pathOpsGroup = new QActionGroup(pathOpsMenu);
    pathOpsGroup->setExclusive(true);
    const QStringList operations = {
        QCoreApplication::translate("PicturaUi", "New Shape"),
        QCoreApplication::translate("PicturaUi", "Combine Shapes"),
        QCoreApplication::translate("PicturaUi", "Subtract From Shape Area"),
        QCoreApplication::translate("PicturaUi", "Intersect Shape Areas"),
        QCoreApplication::translate("PicturaUi", "Exclude Overlapping Shape Areas"),
    };
    QList<QAction*> operationActions;
    for (int i = 0; i < operations.size(); ++i) {
        QAction* action = pathOpsMenu->addAction(operations[i]);
        action->setObjectName(QStringLiteral("optionsShapePathOperations%1").arg(i));
        action->setCheckable(true);
        action->setData(i);
        pathOpsGroup->addAction(action);
        operationActions.push_back(action);
        connect(action, &QAction::triggered, this,
                [update, i]() { update([i](ShapeOptions& o) { o.pathOperation = i; }); });
    }
    pathOps->setMenu(pathOpsMenu);
    layout->addWidget(pathOps);
    layout->addWidget(disabledMenuButton(page, 1, QStringLiteral("optionsShapePathAlignment"),
                                         QCoreApplication::translate("PicturaUi", "Path alignment")));
    layout->addWidget(disabledMenuButton(page, 2, QStringLiteral("optionsShapePathArrangement"),
                                         QCoreApplication::translate("PicturaUi", "Path arrangement")));
    syncs->push_back([operationActions](const ShapeOptions& o) {
        if (QAction* action = operationActions.value(o.pathOperation)) {
            action->setChecked(true);
        }
    });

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
    link->setIcon(icon(QStringLiteral("layers.link2")));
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
        button->setAccessibleName(label->text());
        button->setToolTip(label->text());
        auto* panel = new QWidget(menu);
        panel->setMinimumWidth(254);
        auto* contents = new QVBoxLayout(panel);
        auto* sources = new QHBoxLayout;
        contents->addLayout(sources);
        const auto tile = [button, panel, menu, sources](const QString& name, const QString& text,
                                                          const QIcon& glyph, bool closes = true) {
            auto* action = new QAction(glyph, text, menu);
            action->setObjectName(button->objectName() + name);
            auto* item = new QToolButton(panel);
            item->setDefaultAction(action);
            item->setObjectName(action->objectName() + QStringLiteral("Tile"));
            item->setIconSize(QSize(22, 16));
            item->setToolTip(text);
            item->setAccessibleName(text);
            sources->addWidget(item);
            if (closes) QObject::connect(action, &QAction::triggered, menu, &QMenu::close);
            return action;
        };
        auto* none = tile(QStringLiteral("None"), tr("No Color"), swatchIcon(false, Qt::white));
        auto* paletteMode = tile(QStringLiteral("Palette"), tr("Solid Color"),
                                 swatchIcon(true, panel->palette().color(QPalette::Mid)), false);
        auto* gradient = tile(QStringLiteral("Gradient"), tr("Gradient..."), appearanceIcon(true, 2, {}));
        auto* pattern = tile(QStringLiteral("Pattern"), tr("Pattern..."), appearanceIcon(true, 3, {}));
        sources->addStretch();
        auto* solid = tile(QStringLiteral("Solid"), tr("Choose Color..."), icon(QStringLiteral("tool.eyedropper")));
        if (solid->icon().isNull()) solid->setIcon(swatchIcon(true, QColor(0x33, 0x80, 0xcf)));
        auto* palette = new QWidget(panel);
        auto* paletteLayout = new QVBoxLayout(palette);
        paletteLayout->setContentsMargins(0, 0, 0, 0);
        contents->addWidget(palette);
        auto* recentLabel = new QLabel(tr("Recent Colors"), palette);
        auto* recent = new SwatchGrid(palette);
        paletteLayout->addWidget(recentLabel);
        paletteLayout->addWidget(recent);
        auto* scroll = new QScrollArea(palette);
        scroll->setWidgetResizable(true);
        scroll->setMinimumHeight(155);
        auto* groups = new QWidget(scroll);
        auto* groupLayout = new QVBoxLayout(groups);
        const auto addGroup = [groups, groupLayout](const QString& title, const QList<Swatch>& colors,
                                                     bool expanded) {
            auto* heading = new QToolButton(groups);
            heading->setText(title);
            heading->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
            heading->setCheckable(true);
            heading->setChecked(expanded);
            heading->setArrowType(expanded ? Qt::DownArrow : Qt::RightArrow);
            auto* grid = new SwatchGrid(groups);
            grid->setSwatches(colors);
            grid->setVisible(expanded);
            QObject::connect(heading, &QToolButton::toggled, grid, [grid, heading](bool open) {
                grid->setVisible(open);
                heading->setArrowType(open ? Qt::DownArrow : Qt::RightArrow);
            });
            groupLayout->addWidget(heading);
            groupLayout->addWidget(grid);
            return grid;
        };
        const auto swatches = SwatchGrid::defaultSwatches();
        const qsizetype band = swatches.size() / 4;
        const auto plainSwatches = [](std::initializer_list<QColor> colors) {
            QList<Swatch> list;
            for (const QColor& color : colors) list.push_back({color, color.name()});
            return list;
        };
        QList<SwatchGrid*> grids{recent};
        grids.push_back(addGroup(tr("RGB"), plainSwatches({Qt::red, Qt::green, Qt::blue}), false));
        grids.push_back(addGroup(tr("CMYK"), plainSwatches({Qt::cyan, Qt::magenta, Qt::yellow, Qt::black}), false));
        grids.push_back(addGroup(tr("Grayscale"), swatches.sliced(band * 3, band), false));
        grids.push_back(addGroup(tr("Light"), swatches.sliced(band, band), false));
        grids.push_back(addGroup(tr("Pure"), swatches.sliced(0, band), true));
        grids.push_back(addGroup(tr("Dark"), swatches.sliced(band * 2, band), false));
        groupLayout->addStretch();
        scroll->setWidget(groups);
        paletteLayout->addWidget(scroll);
        addForm(menu, panel);
        button->setMenu(menu);
        const auto applySolid = [this, fill, update](const QColor& picked) {
            recentShapeColors_.removeAll(picked);
            recentShapeColors_.prepend(picked);
            if (recentShapeColors_.size() > 12) recentShapeColors_.removeLast();
            update([fill, picked](ShapeOptions& o) {
                (fill ? o.fillEnabled : o.strokeEnabled) = true;
                (fill ? o.fillKind : o.strokeKind) = 1;
                (fill ? o.fillColor : o.strokeColor) = picked;
            });
        };
        connect(menu, &QMenu::aboutToShow, panel, [this, recent, recentLabel]() {
            QList<Swatch> swatches;
            for (const QColor& color : recentShapeColors_) swatches.push_back({color, color.name()});
            recent->setSwatches(swatches);
            recent->setVisible(!swatches.isEmpty());
            recentLabel->setVisible(!swatches.isEmpty());
        });
        connect(paletteMode, &QAction::triggered, palette, [palette]() { palette->show(); });
        for (auto* grid : grids) {
            connect(grid, &SwatchGrid::foregroundPicked, menu, [menu, applySolid](const QColor& picked) {
                menu->close();
                applySolid(picked);
            });
        }
        connect(none, &QAction::triggered, this, [update, fill]() {
            update([fill](ShapeOptions& o) { (fill ? o.fillEnabled : o.strokeEnabled) = false; });
        });
        connect(solid, &QAction::triggered, this, [this, fill, button, current, read, unchanged, applySolid]() {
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
            applySolid(picked);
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

    auto* type = new StrokeStyleButton(page);
    type->setObjectName(QStringLiteral("optionsShapeStrokeType"));
    type->setIconSize(QSize(46, 14));
    type->setAccessibleName(tr("Stroke Options"));
    type->setToolTip(tr("Stroke Options"));
    type->setPopupMode(QToolButton::InstantPopup);
    auto* menu = new QMenu(type);
    auto* form = new QWidget(menu);
    auto* body = new QVBoxLayout(form);
    form->setMinimumWidth(218);
    body->addWidget(new QLabel(tr("Stroke Options"), form));
    auto* line = new QListWidget(form);
    line->setObjectName(QStringLiteral("optionsShapeStrokeLine"));
    line->setIconSize(QSize(46, 14));
    line->setFixedHeight(94);
    const QStringList styles = {tr("Solid"), tr("Dashed"), tr("Dotted")};
    for (int i = 0; i < styles.size(); ++i) {
        auto* item = new QListWidgetItem(strokeLineIcon(form->palette(), i), styles.at(i), line);
        item->setSizeHint(QSize(160, 28));
    }
    body->addWidget(line);
    auto* grid = new QFormLayout;
    body->addLayout(grid);
    auto* align = new QComboBox(form);
    align->setObjectName(QStringLiteral("optionsShapeStrokeAlign"));
    align->addItems({QCoreApplication::translate("PicturaUi", "Inside"), QCoreApplication::translate("PicturaUi", "Center"), QCoreApplication::translate("PicturaUi", "Outside")});
    grid->addRow(QCoreApplication::translate("PicturaUi", "Align:"), align);
    auto* caps = new QComboBox(form);
    caps->setObjectName(QStringLiteral("optionsShapeStrokeCaps"));
    caps->addItems({tr("Butt"), tr("Round"), tr("Square")});
    auto* corners = new QComboBox(form);
    corners->setObjectName(QStringLiteral("optionsShapeStrokeCorners"));
    corners->addItems({tr("Miter"), tr("Round"), tr("Bevel")});
    caps->setEnabled(false);
    corners->setEnabled(false);
    grid->addRow(tr("Caps"), caps);
    grid->addRow(tr("Corners"), corners);
    addForm(menu, form);
    type->setMenu(menu);
    layout->addWidget(type);
    connect(align, &QComboBox::currentIndexChanged, this,
            [update](int i) { update([i](ShapeOptions& o) { o.strokeAlign = i; }); });
    connect(line, &QListWidget::currentRowChanged, this,
            [update](int i) { if (i >= 0) update([i](ShapeOptions& o) { o.strokeLine = i; }); });
    syncs.push_back([strokeWidth, type, align, line, read](const ShapeOptions& o) {
        const bool activeShape = bool(read) && o.activeWidth > 0.0 && o.activeHeight > 0.0;
        strokeWidth->setEnabled(!activeShape || o.strokeEnabled);
        type->setEnabled(!activeShape || o.strokeEnabled);
        strokeWidth->setValue(o.strokeWidth);
        align->setCurrentIndex(o.strokeAlign);
        line->setCurrentRow(o.strokeLine);
        type->setIcon(strokeLineIcon(type->palette(), o.strokeLine));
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
        if (id != ToolId::CustomShape) {
            labels.push_back(QCoreApplication::translate("PicturaUi", "Proportional"));
        }
        for (int i = 0; i < labels.size(); ++i) {
            auto* radio = new QRadioButton(labels[i], form);
            radio->setObjectName(QStringLiteral("optionsShapeGeometry%1").arg(i));
            group->addButton(radio, i);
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
        syncs.push_back([group, fixedW, fixedH, proportionW, proportionH, fromCenter, snap](const ShapeOptions& o) {
            if (QAbstractButton* b = group->button(o.geometry)) {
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

// The Custom Shape picker: a button showing the chosen shape that opens a grid
// of the shapes beside the picker's gear menu (Reset Shapes; loading, saving,
// and replacing shape sets are listed, disabled).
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
    rebuild();
    connect(&store, &PresetStore::changed, list, [rebuild](int type) {
        if (type == int(PresetType::CustomShapes)) { rebuild(); }
    });
    auto* gear = new QToolButton(panel);
    gear->setObjectName(QStringLiteral("optionsShapeCustomGear"));
    gear->setIcon(icon(QStringLiteral("view.options")));
    gear->setPopupMode(QToolButton::InstantPopup);
    auto* gearMenu = new QMenu(gear);
    QAction* reset = gearMenu->addAction(QCoreApplication::translate("PicturaUi", "Reset Shapes..."));
    reset->setObjectName(QStringLiteral("optionsShapeCustomReset"));
    for (const QString& unsupported : {QCoreApplication::translate("PicturaUi", "Load Shapes..."),
                                       QCoreApplication::translate("PicturaUi", "Save Shapes..."),
                                       QCoreApplication::translate("PicturaUi", "Replace Shapes...")}) {
        gearMenu->addAction(unsupported)->setEnabled(false);
    }
    gear->setMenu(gearMenu);
    grid->addWidget(list, 0, 0);
    grid->addWidget(gear, 0, 1, Qt::AlignTop);
    addForm(menu, panel);
    button->setMenu(menu);
    connect(list, &QListWidget::currentRowChanged, this, [update, list, menu](int row) {
        if (row >= 0) {
            const int index = list->item(row)->data(Qt::UserRole).toInt();
            const QByteArray preset = list->item(row)->data(Qt::UserRole + 1).toByteArray();
            update([index, preset](ShapeOptions& o) { o.custom = qMax(0, index); o.customPreset = preset; });
            menu->close();
        }
    });
    connect(reset, &QAction::triggered, this,
            [update, &store]() {
                if (store.reset(PresetType::CustomShapes, false)) {
                    update([](ShapeOptions& o) { o.custom = 0; o.customPreset.clear(); });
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
