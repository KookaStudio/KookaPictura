#include "properties_pixel_layer.h"

#include "angle_dial.h"
#include "icons.h"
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

QToolButton* sectionHeader(QWidget* parent, const QString& title, const QString& name,
                           QWidget* content)
{
    auto* header = new QToolButton(parent);
    header->setObjectName(name);
    header->setText(title);
    header->setCheckable(true);
    header->setChecked(true);
    header->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    header->setIcon(icon(QStringLiteral("chevron.down")));
    header->setAutoRaise(true);
    header->setFocusPolicy(Qt::NoFocus);
    QFont bold = header->font();
    bold.setBold(true);
    header->setFont(bold);
    QObject::connect(header, &QToolButton::toggled, content, [content, header](bool on) {
        content->setVisible(on);
        header->setIcon(icon(on ? QStringLiteral("chevron.down")
                                : QStringLiteral("chevron.up")));
    });
    return header;
}

// The full-width shaded band a section's toggle sits in.
QWidget* sectionBand(QWidget* parent, QToolButton* header)
{
    auto* band = new QWidget(parent);
    band->setObjectName(QStringLiteral("propertiesSectionBand"));
    band->setAttribute(Qt::WA_StyledBackground, true);
    auto* row = new QHBoxLayout(band);
    row->setContentsMargins(2, 1, 2, 1);
    row->addWidget(header);
    row->addStretch(1);
    return band;
}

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

// The box round the layer's visible pixels, which is what Free Transform
// scales; the stored buffer keeps transparent padding after a rotation, so
// reading it would overstate W/H and scale typed sizes by the wrong ratio.
transform_api::LayerRect visibleRect(const PictureView& view, const QString& path)
{
    const transform_api::LayerRect content = transform_api::contentRect(view, path);
    return content.valid ? content : transform_api::layerRect(view, path);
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
    button->setIconSize(QSize(16, 16));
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
    transformLayout->setContentsMargins(4, 4, 8, 6);
    transformLayout->setHorizontalSpacing(8);
    transformLayout->setVerticalSpacing(3);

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
    // No label: the dial above it names the field.
    angle_ = new NumericField(QString(),
                              pixelConfig(QStringLiteral("propertiesTransformAngle"), -360.0,
                                          360.0, 1, QStringLiteral("\u00B0")),
                              transformContent_);

    mirrorH_ = alignButton(transformContent_, QStringLiteral("propertiesTransformMirrorH"),
                           QStringLiteral("image.flipHorizontal"),
                           QCoreApplication::translate("PicturaUi", "Flip Horizontal"));
    mirrorV_ = alignButton(transformContent_, QStringLiteral("propertiesTransformMirrorV"),
                           QStringLiteral("image.flipVertical"),
                           QCoreApplication::translate("PicturaUi", "Flip Vertical"));

    dial_ = new AngleDial(transformContent_);
    dial_->setObjectName(QStringLiteral("propertiesTransformDial"));
    dial_->setToolTip(QCoreApplication::translate("PicturaUi", "Angle"));
    angle_->setToolTip(QCoreApplication::translate("PicturaUi", "Angle"));

    // One compact block: W/H, then X/Y, then the angle dial with its field
    // centred under it; the flips sit under H. Fields keep their natural width
    // (left-aligned) and the spare width goes to a trailing column, so each
    // value box hugs its label.
    transformLayout->addWidget(lock_, 0, 0, 2, 1, Qt::AlignVCenter);
    // The dial shares the W/X row, which grows to its height; W and X sit on
    // that row's floor so the W-H gap stays even, and the angle box shares the
    // H/Y row, so H, Y, and the angle box are one baseline.
    transformLayout->addWidget(width_, 0, 1, Qt::AlignLeft | Qt::AlignBottom);
    transformLayout->addWidget(height_, 1, 1, Qt::AlignLeft);
    transformLayout->addWidget(x_, 0, 2, Qt::AlignLeft | Qt::AlignBottom);
    transformLayout->addWidget(y_, 1, 2, Qt::AlignLeft);
    transformLayout->addWidget(dial_, 0, 3, Qt::AlignHCenter | Qt::AlignBottom);
    transformLayout->addWidget(angle_, 1, 3, Qt::AlignHCenter);
    auto* mirrorRow = new QHBoxLayout();
    mirrorRow->setContentsMargins(0, 2, 0, 0);
    mirrorRow->setSpacing(2);
    mirrorRow->addWidget(mirrorH_);
    mirrorRow->addWidget(mirrorV_);
    mirrorRow->addStretch(1);
    transformLayout->addLayout(mirrorRow, 2, 1, 1, 2);
    transformLayout->setColumnStretch(4, 1);

    transformHeader_ = sectionHeader(this, QCoreApplication::translate("PicturaUi", "Transform"),
                                     QStringLiteral("propertiesTransformHeader"),
                                     transformContent_);
    layout->addWidget(sectionBand(this, transformHeader_));
    layout->addWidget(transformContent_);

    alignContent_ = new QWidget(this);
    alignContent_->setObjectName(QStringLiteral("propertiesSectionBody"));
    auto* alignLayout = new QGridLayout(alignContent_);
    alignLayout->setContentsMargins(8, 4, 8, 6);
    alignLayout->setHorizontalSpacing(14);
    alignLayout->setVerticalSpacing(3);
    const auto buttonRow = [this](const char* const* icons, const char* const* labels,
                                  const QString& prefix, std::vector<QToolButton*>& into,
                                  void (PropertiesPixelLayer::*signal)(int)) {
        auto* row = new QHBoxLayout();
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(1);
        for (int edge = 0; edge < 6; ++edge) {
            auto* button = alignButton(alignContent_, prefix.arg(edge),
                                       QString::fromLatin1(icons[edge]),
                                       QCoreApplication::translate("PicturaUi", labels[edge]));
            connect(button, &QToolButton::clicked, this,
                    [this, edge, signal]() { emit(this->*signal)(edge); });
            into.push_back(button);
            row->addWidget(button);
            // A hairline gap splits the vertical trio from the horizontal one.
            if (edge == 2) {
                row->addSpacing(6);
            }
        }
        return row;
    };
    alignLayout->addWidget(caption(alignContent_,
                                   QCoreApplication::translate("PicturaUi", "Align")),
                           0, 0);
    alignLayout->addLayout(buttonRow(kAlignIcons, kAlignLabels,
                                     QStringLiteral("propertiesAlign%1"), alignButtons_,
                                     &PropertiesPixelLayer::alignRequested),
                           1, 0);
    alignLayout->addWidget(caption(alignContent_,
                                   QCoreApplication::translate("PicturaUi", "Distribute")),
                           0, 1);
    alignLayout->addLayout(buttonRow(kDistributeIcons, kDistributeLabels,
                                     QStringLiteral("propertiesDistribute%1"),
                                     distributeButtons_,
                                     &PropertiesPixelLayer::distributeRequested),
                           1, 1);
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
    alignLayout->addLayout(alignToRow, 2, 0, 1, 2);
    alignLayout->setColumnStretch(2, 1);

    alignHeader_ = sectionHeader(this,
                                 QCoreApplication::translate("PicturaUi", "Align and distribute"),
                                 QStringLiteral("propertiesAlignHeader"), alignContent_);
    layout->addWidget(sectionBand(this, alignHeader_));
    layout->addWidget(alignContent_);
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
    wireField(x_, [this](double value) { tools_->setTransformPosition(value, y_->value()); });
    wireField(y_, [this](double value) { tools_->setTransformPosition(x_->value(), value); });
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
    const transform_api::LayerRect rect = visibleRect(*view_, path_);
    if (!rect.valid || rect.width() <= 0 || rect.height() <= 0) {
        return false;
    }
    if (!tools_->beginFreeTransform(path_)) {
        return false;
    }
    sessionOwned_ = true;
    originalSize_ = QSize(rect.width(), rect.height());
    baseAngle_ = rememberedAngle();
    tools_->setTransformPivotPreset(0);
    return true;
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
    tools_->commitFreeTransform();
    rememberAngle(angle);
    syncFields();
    emit changed();
}

// A committed rotation is baked into the pixels, so the panel remembers the
// angle it left each layer at, keyed by the visible box's size: undo brings
// back an earlier size and with it the earlier angle, a move keeps it, and an
// edit made elsewhere (a size the panel never produced) reads as 0.
double PropertiesPixelLayer::rememberedAngle() const
{
    const transform_api::LayerRect rect = visibleRect(*view_, path_);
    if (!rect.valid) {
        return 0.0;
    }
    const QSize size(rect.width(), rect.height());
    for (auto it = angles_.rbegin(); it != angles_.rend(); ++it) {
        if (it->view == view_ && it->path == path_ && it->size == size) {
            return it->angle;
        }
    }
    return 0.0;
}

void PropertiesPixelLayer::rememberAngle(double angle)
{
    const transform_api::LayerRect rect = visibleRect(*view_, path_);
    if (!rect.valid) {
        return;
    }
    const QSize size(rect.width(), rect.height());
    angles_.erase(std::remove_if(angles_.begin(), angles_.end(),
                                 [&](const AngleMemo& memo) {
                                     return memo.view == view_ && memo.path == path_
                                         && memo.size == size;
                                 }),
                  angles_.end());
    angles_.push_back({view_, path_, size, angle});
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
    if (!tools_->applyTransformOp(op, true, label)) {
        if (tools_->transformSessionActive()) {
            tools_->cancelFreeTransform();
        }
        syncFields();
        return;
    }
    // A mirror turns a rotation the other way round.
    rememberAngle(wrapAngle(-baseAngle_));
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
        x = transform_pivot_x(*view_);
        y = transform_pivot_y(*view_);
        angle = wrapAngle(baseAngle_ + transform_angle_degrees(*view_));
    } else {
        const transform_api::LayerRect rect = visibleRect(*view_, path_);
        if (!rect.valid) {
            return;
        }
        width = rect.width();
        height = rect.height();
        x = rect.left;
        y = rect.top;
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
