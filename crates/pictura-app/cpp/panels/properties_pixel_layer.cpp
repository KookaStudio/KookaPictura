#include "properties_pixel_layer.h"

#include "angle_dial.h"
#include "icons.h"
#include "properties_section.h"
#include "numeric_field.h"
#include "tool_options.h"
#include "tools.h"

#include "api/layers_bridge.h"
#include "api/transform_api.h"
#include "api/transform_bridge.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QSignalBlocker>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace pictura {

namespace {

// Menu order, which is also the engine's edge index (0 Top ... 5 Right).
constexpr const char* kAlignIcons[] = {
    "layer.alignTop",   "layer.alignVerticalCenter",   "layer.alignBottom",
    "layer.alignLeft",  "layer.alignHorizontalCenter", "layer.alignRight",
};
constexpr const char* kDistributeIcons[] = {
    "layer.distributeTop",   "layer.distributeVerticalCenter",   "layer.distributeBottom",
    "layer.distributeLeft",  "layer.distributeHorizontalCenter", "layer.distributeRight",
};
constexpr const char* kAlignLabels[] = {
    QT_TRANSLATE_NOOP("PicturaUi", "Align top edges"),
    QT_TRANSLATE_NOOP("PicturaUi", "Align vertical centers"),
    QT_TRANSLATE_NOOP("PicturaUi", "Align bottom edges"),
    QT_TRANSLATE_NOOP("PicturaUi", "Align left edges"),
    QT_TRANSLATE_NOOP("PicturaUi", "Align horizontal centers"),
    QT_TRANSLATE_NOOP("PicturaUi", "Align right edges"),
};
constexpr const char* kDistributeLabels[] = {
    QT_TRANSLATE_NOOP("PicturaUi", "Distribute top edges"),
    QT_TRANSLATE_NOOP("PicturaUi", "Distribute vertical centers"),
    QT_TRANSLATE_NOOP("PicturaUi", "Distribute bottom edges"),
    QT_TRANSLATE_NOOP("PicturaUi", "Distribute left edges"),
    QT_TRANSLATE_NOOP("PicturaUi", "Distribute horizontal centers"),
    QT_TRANSLATE_NOOP("PicturaUi", "Distribute right edges"),
};

QLabel* caption(QWidget* parent, const QString& text)
{
    auto* label = new QLabel(text, parent);
    label->setProperty("propertiesCaption", true);
    return label;
}

NumericFieldConfig pixelConfig(const QString& name, double minimum, double maximum,
                               int decimals, const QString& suffix)
{
    NumericFieldConfig config;
    config.minimum = minimum;
    config.maximum = maximum;
    config.step = 1.0;
    config.page = 10.0;
    config.decimals = decimals;
    config.suffix = suffix;
    config.popup = false;
    config.namePrefix = name;
    config.objectName = name;
    return config;
}

// The box a Free Transform session on the layer starts from (what the Move
// tool's controls box hugs): idle readouts match the session's own box for
// every layer kind, and never the padding a rotation leaves in the buffer.
QRectF idleBox(const PictureView& view, const QString& path)
{
    const ::rust::Vec<int32_t> box = controls_box_extents(view, path);
    if (box.size() == 4) {
        return QRectF(QPointF(box[0], box[1]), QPointF(box[2], box[3]));
    }
    const transform_api::LayerRect rect = transform_api::layerRect(view, path);
    return rect.valid ? QRectF(QPointF(rect.left, rect.top), QPointF(rect.right, rect.bottom))
                      : QRectF();
}

// The dial measures counter-clockwise with 90° up and shows where the layer's
// top points; the transform angle is clockwise. Same mapping as Rotate View.
double dialFromAngle(double angle) { return 90.0 - angle; }

// Into (-180, 180].
double wrapAngle(double degrees)
{
    const double angle = std::fmod(std::fmod(degrees + 180.0, 360.0) + 360.0, 360.0) - 180.0;
    return angle == -180.0 ? 180.0 : angle;
}

double angleFromDial(double dial) { return wrapAngle(90.0 - dial); }

// Enough for a long undo stack across a few layers; the oldest drops first.
constexpr std::size_t kAngleMemoLimit = 256;

QToolButton* alignButton(QWidget* parent, const QString& name, const QString& iconId,
                         const QString& tip)
{
    auto* button = new QToolButton(parent);
    button->setObjectName(name);
    button->setIcon(icon(iconId));
    button->setIconSize(QSize(18, 18));
    button->setAutoRaise(true);
    button->setFocusPolicy(Qt::NoFocus);
    button->setToolTip(tip);
    return button;
}

} // namespace

PropertiesPixelLayer::PropertiesPixelLayer(QWidget* parent)
    : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    transformContent_ = new QWidget(this);
    transformContent_->setObjectName(QStringLiteral("propertiesSectionBody"));
    auto* transformLayout = new QGridLayout(transformContent_);
    transformLayout->setContentsMargins(9, 6, 8, 10);
    transformLayout->setHorizontalSpacing(8);
    transformLayout->setVerticalSpacing(6);

    lock_ = new QToolButton(transformContent_);
    lock_->setObjectName(QStringLiteral("propertiesTransformLock"));
    lock_->setIcon(icon(QStringLiteral("layers.unlink2")));
    lock_->setCheckable(true);
    lock_->setAutoRaise(true);
    lock_->setFocusPolicy(Qt::NoFocus);
    lock_->setToolTip(QCoreApplication::translate("PicturaUi", "Maintain aspect ratio"));
    connect(lock_, &QToolButton::toggled, this, [this](bool on) {
        lock_->setIcon(icon(on ? QStringLiteral("layers.link")
                               : QStringLiteral("layers.unlink2")));
    });

    width_ = new NumericField(QStringLiteral("W"),
                              pixelConfig(QStringLiteral("propertiesTransformWidth"), 1.0,
                                          300000.0, 0, QStringLiteral(" px")),
                              transformContent_);
    height_ = new NumericField(QStringLiteral("H"),
                               pixelConfig(QStringLiteral("propertiesTransformHeight"), 1.0,
                                           300000.0, 0, QStringLiteral(" px")),
                               transformContent_);
    x_ = new NumericField(QStringLiteral("X"),
                          pixelConfig(QStringLiteral("propertiesTransformX"), -1000000.0,
                                      1000000.0, 0, QStringLiteral(" px")),
                          transformContent_);
    y_ = new NumericField(QStringLiteral("Y"),
                          pixelConfig(QStringLiteral("propertiesTransformY"), -1000000.0,
                                      1000000.0, 0, QStringLiteral(" px")),
                          transformContent_);
    angle_ = new NumericField(QString(),
                              pixelConfig(QStringLiteral("propertiesTransformAngle"), -360.0,
                                          360.0, 1, QStringLiteral("\u00B0")),
                              transformContent_);

    mirrorH_ = alignButton(transformContent_, QStringLiteral("propertiesTransformMirrorH"),
                           QStringLiteral("properties.mirrorH"),
                           QCoreApplication::translate("PicturaUi", "Flip Horizontal"));
    mirrorV_ = alignButton(transformContent_, QStringLiteral("propertiesTransformMirrorV"),
                           QStringLiteral("properties.mirrorV"),
                           QCoreApplication::translate("PicturaUi", "Flip Vertical"));

    dial_ = new AngleDial(transformContent_);
    dial_->setObjectName(QStringLiteral("propertiesTransformDial"));
    dial_->setToolTip(QCoreApplication::translate("PicturaUi", "Angle"));
    angle_->setToolTip(QCoreApplication::translate("PicturaUi", "Angle"));

    transformLayout->addWidget(lock_, 0, 0, 2, 1, Qt::AlignVCenter);
    transformLayout->addWidget(width_, 0, 1, Qt::AlignRight);
    transformLayout->addWidget(height_, 1, 1, Qt::AlignRight);
    transformLayout->addWidget(x_, 0, 2, Qt::AlignLeft);
    transformLayout->addWidget(y_, 1, 2, Qt::AlignLeft);
    auto* angleRow = new QHBoxLayout();
    dial_->setFixedSize(21, 21);
    angleRow->setSpacing(3);
    angleRow->addWidget(dial_);
    angleRow->addWidget(angle_);
    transformLayout->addLayout(angleRow, 2, 1);
    auto* mirrorRow = new QHBoxLayout();
    mirrorRow->setSpacing(2);
    mirrorRow->addStretch();
    mirrorRow->addWidget(mirrorH_);
    mirrorRow->addWidget(mirrorV_);
    transformLayout->addLayout(mirrorRow, 2, 2);
    transformLayout->setColumnStretch(3, 1);

    transformHeader_ = sectionHeader(this, QCoreApplication::translate("PicturaUi", "Transform"),
                                     QStringLiteral("propertiesTransformHeader"),
                                     transformContent_);
    layout->addWidget(sectionBand(this, transformHeader_));
    layout->addWidget(transformContent_);

    alignContent_ = new QWidget(this);
    alignContent_->setObjectName(QStringLiteral("propertiesSectionBody"));
    auto* alignLayout = new QGridLayout(alignContent_);
    alignLayout->setContentsMargins(10, 5, 8, 6);
    alignLayout->setHorizontalSpacing(14);
    alignLayout->setVerticalSpacing(3);
    const auto buttonRow = [this](const char* const* icons, const char* const* labels,
                                  const QString& prefix, std::vector<QToolButton*>& into,
                                  void (PropertiesPixelLayer::*signal)(int)) {
        auto* row = new QHBoxLayout();
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(1);
        into.resize(6);
        for (int edge : {3, 4, 5, 0, 1, 2}) {
            auto* button = alignButton(alignContent_, prefix.arg(edge),
                                       QString::fromLatin1(icons[edge]),
                                       QCoreApplication::translate("PicturaUi", labels[edge]));
            connect(button, &QToolButton::clicked, this,
                    [this, edge, signal]() { emit(this->*signal)(edge); });
            into[edge] = button;
            button->setFixedSize(27, 24);
            row->addWidget(button);
            // A hairline gap splits the vertical trio from the horizontal one.
            if (edge == 5) {
                row->addSpacing(6);
            }
        }
        return row;
    };
    alignLayout->addWidget(caption(alignContent_, tr("Align:")), 0, 0);
    alignLayout->addLayout(buttonRow(kAlignIcons, kAlignLabels,
                                     QStringLiteral("propertiesAlign%1"), alignButtons_,
                                     &PropertiesPixelLayer::alignRequested),
                           1, 0);
    auto* more = new QToolButton(alignContent_);
    more->setObjectName(QStringLiteral("propertiesMoreAlignment"));
    more->setIcon(icon(QStringLiteral("ellipsis")));
    more->setAccessibleName(tr("Distribute and Align To"));
    more->setToolTip(tr("Distribute and Align To"));
    more->setAutoRaise(true);
    more->setCheckable(true);
    alignLayout->addWidget(more, 2, 0, Qt::AlignRight);
    auto* extra = new QWidget(alignContent_);
    auto* details = new QVBoxLayout(extra);
    details->setContentsMargins(0, 0, 0, 0);
    details->addWidget(caption(extra, tr("Distribute:")));
    details->addLayout(buttonRow(kDistributeIcons, kDistributeLabels,
                                 QStringLiteral("propertiesDistribute%1"), distributeButtons_,
                                 &PropertiesPixelLayer::distributeRequested));
    alignLayout->addWidget(extra, 3, 0);
    extra->hide();
    connect(more, &QToolButton::toggled, extra, &QWidget::setVisible);
    alignTo_ = new QComboBox(alignContent_);
    alignTo_->setObjectName(QStringLiteral("propertiesAlignTo"));
    alignTo_->addItem(QCoreApplication::translate("PicturaUi", "Selection"), 0);
    alignTo_->addItem(QCoreApplication::translate("PicturaUi", "Canvas"), 1);
    auto* alignToRow = new QHBoxLayout();
    alignToRow->setContentsMargins(0, 4, 0, 0);
    alignToRow->setSpacing(6);
    alignToRow->addWidget(caption(alignContent_,
                                  QCoreApplication::translate("PicturaUi", "Align To")));
    alignToRow->addWidget(alignTo_);
    alignToRow->addStretch(1);
    details->addLayout(alignToRow);
    alignLayout->setColumnStretch(1, 1);

    alignHeader_ = sectionHeader(this,
                                 QCoreApplication::translate("PicturaUi", "Align and Distribute"),
                                 QStringLiteral("propertiesAlignHeader"), alignContent_);
    layout->addWidget(sectionBand(this, alignHeader_));
    layout->addWidget(alignContent_);

    auto* actions = new QWidget(this);
    auto* actionsLayout = new QVBoxLayout(actions);
    actionsLayout->setContentsMargins(10, 4, 10, 8);
    actionsLayout->setSpacing(6);
    auto* header = sectionHeader(this, tr("Quick Actions"), QStringLiteral("propertiesPixelActionsHeader"), actions);
    layout->addWidget(sectionBand(this, header));
    layout->addWidget(actions);
    for (const QString& name : {tr("Remove Background"), tr("Select Subject")}) {
        auto* button = new QPushButton(name, actions);
        button->setEnabled(false);
        button->setToolTip(tr("Automatic subject detection is unavailable. Use View More for manual tools."));
        button->setFixedWidth(190);
        actionsLayout->addWidget(button);
    }
    auto* viewMore = new QPushButton(tr("View More"), actions);
    viewMore->setObjectName(QStringLiteral("propertiesPixelViewMore"));
    viewMore->setFixedWidth(190);
    viewMore->setFlat(true);
    QFont font = viewMore->font();
    font.setUnderline(true);
    viewMore->setFont(font);
    actionsLayout->addWidget(viewMore);
    auto* alternatives = new QWidget(actions);
    auto* toolLayout = new QVBoxLayout(alternatives);
    toolLayout->setContentsMargins(0, 0, 0, 0);
    const auto toolButton = [this, alternatives, toolLayout](const QString& label, ToolId id) {
        auto* button = new QPushButton(label, alternatives);
        button->setFixedWidth(190);
        toolLayout->addWidget(button);
        connect(button, &QPushButton::clicked, this, [this, id]() {
            if (tools_) tools_->setActiveTool(id);
        });
        return button;
    };
    quickSelection_ = toolButton(tr("Quick Selection"), ToolId::QuickSelection);
    quickSelection_->setObjectName(QStringLiteral("propertiesQuickSelection"));
    backgroundEraser_ = toolButton(tr("Background Eraser"), ToolId::BackgroundEraser);
    actionsLayout->addWidget(alternatives);
    alternatives->hide();
    connect(viewMore, &QPushButton::clicked, this, [viewMore, alternatives]() {
        const bool expand = alternatives->isHidden();
        alternatives->setVisible(expand);
        viewMore->setText(expand ? tr("View Less") : tr("View More"));
    });
    layout->addStretch(1);

    connect(alignTo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        if (tools_) {
            if (auto* move = tools_->optionsFor<MoveGroup>(ToolId::Move)) {
                MoveOptions options = move->get();
                options.alignTo = alignTo_->currentData().toInt();
                move->set(options);
            }
        }
        syncAlignEnablement();
    });

    const auto wireField = [this](NumericField* field, auto apply) {
        connect(field, &NumericField::valueChanged, this, [this, field, apply](double value) {
            if (syncing_) {
                return;
            }
            if (!ensureSession()) {
                syncFields();
                return;
            }
            apply(value);
            syncFields(field);
        });
        connect(field, &NumericField::valueCommitted, this,
                [this](double) { commitSession(); });
    };
    wireField(width_, [this](double value) {
        const double pct =
            originalSize_.width() > 0 ? value / originalSize_.width() * 100.0 : 100.0;
        tools_->setTransformWidth(pct, lock_->isChecked());
    });
    wireField(height_, [this](double value) {
        const double pct =
            originalSize_.height() > 0 ? value / originalSize_.height() * 100.0 : 100.0;
        tools_->setTransformHeight(pct, lock_->isChecked());
    });
    // X/Y show the box's left/top, not the reference point, so a typed value
    // moves the session by its difference from what the field showed.
    wireField(x_, [this](double value) {
        tools_->setTransformPosition(transform_pivot_x(*view_) + value - sessionBox().left(),
                                     transform_pivot_y(*view_));
    });
    wireField(y_, [this](double value) {
        tools_->setTransformPosition(transform_pivot_x(*view_),
                                     transform_pivot_y(*view_) + value - sessionBox().top());
    });
    wireField(angle_, [this](double value) { rotateAboutCentre(value - baseAngle_); });
    connect(dial_, &AngleDial::angleChanged, this, [this](double dial) {
        if (syncing_) {
            return;
        }
        if (!ensureSession()) {
            syncFields();
            return;
        }
        rotateAboutCentre(angleFromDial(dial) - baseAngle_);
        syncFields();
    });
    connect(dial_, &AngleDial::released, this, [this]() { commitSession(); });

    connect(mirrorH_, &QToolButton::clicked, this, [this]() {
        applyOp(QStringLiteral("flipHorizontal"),
                QCoreApplication::translate("PicturaUi", "Flip Horizontal"));
    });
    connect(mirrorV_, &QToolButton::clicked, this, [this]() {
        applyOp(QStringLiteral("flipVertical"),
                QCoreApplication::translate("PicturaUi", "Flip Vertical"));
    });
}

void PropertiesPixelLayer::setTools(ToolController* tools)
{
    tools_ = tools;
    if (tools_) {
        connect(tools_, &ToolController::moveOptionsChanged, this,
                &PropertiesPixelLayer::refresh, Qt::UniqueConnection);
    }
}

void PropertiesPixelLayer::setTarget(PictureView* view, const QString& path)
{
    if (view != view_ || path != path_) {
        if (sessionOwned_ && tools_ && tools_->transformSessionActive()) {
            tools_->cancelFreeTransform();
        }
        sessionOwned_ = false;
        if (view) {
            connect(view, &QObject::destroyed, this, &PropertiesPixelLayer::forgetView,
                    Qt::UniqueConnection);
        }
        view_ = view;
        path_ = path;
    }
    refresh();
}

void PropertiesPixelLayer::clear()
{
    if (sessionOwned_ && tools_ && tools_->transformSessionActive()) {
        tools_->cancelFreeTransform();
    }
    sessionOwned_ = false;
    view_ = nullptr;
    path_.clear();
    syncFields();
}

bool PropertiesPixelLayer::ensureSession()
{
    if (!view_ || path_.isEmpty() || !tools_) {
        return false;
    }
    if (tools_->transformSessionActive()) {
        return sessionOwned_;
    }
    if (!view_->layer_can_free_transform(path_)) {
        return false;
    }
    const double base = rememberedAngle();
    if (!tools_->beginFreeTransform(path_)) {
        return false;
    }
    const QRectF box = sessionBox();
    if (box.width() <= 0 || box.height() <= 0) {
        tools_->cancelFreeTransform();
        return false;
    }
    sessionOwned_ = true;
    originalSize_ = box.size();
    baseAngle_ = base;
    tools_->setTransformPivotPreset(0);
    return true;
}

// A closed document's readings go with it, so a new view at the same address
// never inherits them.
void PropertiesPixelLayer::forgetView(QObject* view)
{
    angles_.erase(std::remove_if(angles_.begin(), angles_.end(),
                                 [view](const AngleMemo& memo) {
                                     return static_cast<const QObject*>(memo.view)
                                         == view;
                                 }),
                  angles_.end());
}

QRectF PropertiesPixelLayer::sessionBox() const
{
    return view_ ? transform_api::quad(*view_).corners.boundingRect() : QRectF();
}

// The session's reference point stays on the top-left corner so X/Y read the
// layer's origin; a rotation turns about the centre, as Photoshop's panel does,
// instead of swinging the layer round its corner (often off the canvas).
void PropertiesPixelLayer::rotateAboutCentre(double degrees)
{
    tools_->setTransformPivotPreset(4);
    tools_->setTransformAngle(degrees);
    tools_->setTransformPivotPreset(0);
}

void PropertiesPixelLayer::commitSession()
{
    if (!sessionOwned_ || !view_ || !tools_) {
        sessionOwned_ = false;
        return;
    }
    if (!tools_->transformSessionActive()) {
        sessionOwned_ = false;
        syncFields();
        return;
    }
    transform_set_history_label(*view_,
                                QCoreApplication::translate("PicturaUi", "Transform"));
    sessionOwned_ = false;
    const double angle = wrapAngle(baseAngle_ + transform_angle_degrees(*view_));
    const int before = view_->history_index();
    tools_->commitFreeTransform();
    // A cancelled progress window or a refused memory gate leaves no step.
    if (view_->history_index() > before) {
        rememberAngle(angle);
    }
    syncFields();
    emit changed();
}

// A committed rotation is baked into the pixels, so the panel remembers the
// angle it left a layer at against the history step that commit made: the
// step's index and label, and the box it left. A reading holds while that step
// is in the past of the current state and the box is unchanged, so undo past
// it, a branch that replaced it, or an edit elsewhere that moved the box reads
// as 0 instead of a stale angle. Without a layer identity a reorder can still
// carry a reading to the layer that takes the path, if its box matches too.
double PropertiesPixelLayer::rememberedAngle() const
{
    const int now = view_->history_index();
    const QRectF box = idleBox(*view_, path_);
    const AngleMemo* best = nullptr;
    for (const AngleMemo& memo : angles_) {
        if (memo.view == view_ && memo.path == path_ && memo.step <= now
            && memo.box == box && view_->history_label(memo.step) == memo.label
            && (!best || memo.step > best->step)) {
            best = &memo;
        }
    }
    return best ? best->angle : 0.0;
}

void PropertiesPixelLayer::rememberAngle(double angle)
{
    const int step = view_->history_index();
    const PictureView* view = view_;
    // Steps at or past this one belong to a branch the new step replaced.
    angles_.erase(std::remove_if(angles_.begin(), angles_.end(),
                                 [view, step](const AngleMemo& memo) {
                                     return memo.view == view && memo.step >= step;
                                 }),
                  angles_.end());
    angles_.push_back({view_, path_, step, view_->history_label(step),
                       idleBox(*view_, path_), angle});
    if (angles_.size() > kAngleMemoLimit) {
        angles_.erase(angles_.begin());
    }
}

void PropertiesPixelLayer::applyOp(const QString& op, const QString& label)
{
    if (!ensureSession()) {
        syncFields();
        return;
    }
    sessionOwned_ = false;
    const int before = view_->history_index();
    if (!tools_->applyTransformOp(op, true, label)) {
        if (tools_->transformSessionActive()) {
            tools_->cancelFreeTransform();
        }
        syncFields();
        return;
    }
    // A mirror turns a rotation the other way round.
    if (view_->history_index() > before) {
        rememberAngle(wrapAngle(-baseAngle_));
    }
    syncFields();
    emit changed();
}

void PropertiesPixelLayer::syncFields(NumericField* except)
{
    if (!view_ || path_.isEmpty()) {
        for (QWidget* field : {static_cast<QWidget*>(width_), static_cast<QWidget*>(height_),
                               static_cast<QWidget*>(x_), static_cast<QWidget*>(y_),
                               static_cast<QWidget*>(angle_), static_cast<QWidget*>(dial_)}) {
            field->setEnabled(false);
        }
        if (lock_) {
            lock_->setEnabled(false);
        }
        if (mirrorH_) {
            mirrorH_->setEnabled(false);
        }
        if (mirrorV_) {
            mirrorV_->setEnabled(false);
        }
        return;
    }

    const bool session = sessionOwned_ && tools_ && tools_->transformSessionActive();
    double width = 0.0;
    double height = 0.0;
    double x = 0.0;
    double y = 0.0;
    double angle = 0.0;
    if (session) {
        width = originalSize_.width() * transform_width_pct(*view_) / 100.0;
        height = originalSize_.height() * transform_height_pct(*view_) / 100.0;
        const QRectF box = sessionBox();
        x = box.left();
        y = box.top();
        angle = wrapAngle(baseAngle_ + transform_angle_degrees(*view_));
    } else {
        const QRectF box = idleBox(*view_, path_);
        if (box.isEmpty()) {
            return;
        }
        width = box.width();
        height = box.height();
        x = box.left();
        y = box.top();
        angle = rememberedAngle();
    }

    syncing_ = true;
    if (width_ != except) {
        width_->setValue(width);
    }
    if (height_ != except) {
        height_->setValue(height);
    }
    if (x_ != except) {
        x_->setValue(x);
    }
    if (y_ != except) {
        y_->setValue(y);
    }
    if (angle_ != except) {
        angle_->setValue(angle);
    }
    dial_->setAngle(dialFromAngle(angle));
    syncing_ = false;

    const bool otherSession =
        tools_ && tools_->transformSessionActive() && !sessionOwned_;
    const bool can = !otherSession && (session || view_->layer_can_free_transform(path_));
    for (QWidget* field : {static_cast<QWidget*>(width_), static_cast<QWidget*>(height_),
                           static_cast<QWidget*>(x_), static_cast<QWidget*>(y_),
                           static_cast<QWidget*>(angle_), static_cast<QWidget*>(dial_)}) {
        field->setEnabled(can);
    }
    lock_->setEnabled(can);
    mirrorH_->setEnabled(can);
    mirrorV_->setEnabled(can);
}

int PropertiesPixelLayer::currentAlignTo() const
{
    if (tools_) {
        if (auto* move = tools_->optionsFor<MoveGroup>(ToolId::Move)) {
            return move->get().alignTo;
        }
    }
    return alignTo_ ? alignTo_->currentData().toInt() : 0;
}

void PropertiesPixelLayer::syncAlignEnablement()
{
    quickSelection_->setEnabled(tools_ && view_ && toolAllowedForDocument(ToolId::QuickSelection, view_));
    backgroundEraser_->setEnabled(tools_ && view_ && toolAllowedForDocument(ToolId::BackgroundEraser, view_));
    const int alignTo = currentAlignTo();
    if (alignTo_ && alignTo_->currentData().toInt() != alignTo) {
        const QSignalBlocker block(alignTo_);
        const int index = alignTo_->findData(alignTo);
        if (index >= 0) {
            alignTo_->setCurrentIndex(index);
        }
    }
    bool align = false;
    bool distribute = false;
    if (view_) {
        const QStringList paths = selected_layer_paths(*view_);
        align = align_can(*view_, paths, true, alignTo);
        distribute = distribute_can(*view_, paths);
    }
    for (QToolButton* button : alignButtons_) {
        button->setEnabled(align);
    }
    for (QToolButton* button : distributeButtons_) {
        button->setEnabled(distribute);
    }
}

void PropertiesPixelLayer::refresh()
{
    syncFields();
    syncAlignEnablement();
}

QToolButton* PropertiesPixelLayer::alignButtonForTest(int edge) const
{
    return edge >= 0 && edge < int(alignButtons_.size()) ? alignButtons_[edge] : nullptr;
}

QToolButton* PropertiesPixelLayer::distributeButtonForTest(int edge) const
{
    return edge >= 0 && edge < int(distributeButtons_.size()) ? distributeButtons_[edge]
                                                              : nullptr;
}

} // namespace pictura

#include "moc_properties_pixel_layer.cpp"
