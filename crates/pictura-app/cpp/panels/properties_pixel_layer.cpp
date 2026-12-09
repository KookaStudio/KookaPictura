#include "properties_pixel_layer.h"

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
#include <QtWidgets/QFrame>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>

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
    layout->setSpacing(6);

    transformContent_ = new QWidget(this);
    auto* transformLayout = new QGridLayout(transformContent_);
    transformLayout->setContentsMargins(0, 0, 0, 0);
    transformLayout->setHorizontalSpacing(4);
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
    angle_ = new NumericField(QStringLiteral("Angle"),
                              pixelConfig(QStringLiteral("propertiesTransformAngle"), -360.0,
                                          360.0, 1, QStringLiteral("\u00B0")),
                              transformContent_);

    mirrorH_ = alignButton(transformContent_, QStringLiteral("propertiesTransformMirrorH"),
                           QStringLiteral("image.flipHorizontal"),
                           QCoreApplication::translate("PicturaUi", "Flip Horizontal"));
    mirrorV_ = alignButton(transformContent_, QStringLiteral("propertiesTransformMirrorV"),
                           QStringLiteral("image.flipVertical"),
                           QCoreApplication::translate("PicturaUi", "Flip Vertical"));

    transformLayout->addWidget(lock_, 0, 0, 2, 1);
    // Left-aligned in their stretched columns: a field's label takes any
    // spare width, which would push the value box away from its label.
    transformLayout->addWidget(width_, 0, 1, Qt::AlignLeft);
    transformLayout->addWidget(x_, 0, 2, Qt::AlignLeft);
    transformLayout->addWidget(height_, 1, 1, Qt::AlignLeft);
    transformLayout->addWidget(y_, 1, 2, Qt::AlignLeft);
    transformLayout->addWidget(angle_, 2, 1, Qt::AlignLeft);
    auto* mirrorRow = new QHBoxLayout();
    mirrorRow->setContentsMargins(0, 0, 0, 0);
    mirrorRow->addWidget(mirrorH_);
    mirrorRow->addWidget(mirrorV_);
    transformLayout->addLayout(mirrorRow, 2, 2);
    transformLayout->setColumnStretch(1, 1);
    transformLayout->setColumnStretch(2, 1);

    transformHeader_ = sectionHeader(this, QCoreApplication::translate("PicturaUi", "Transform"),
                                     QStringLiteral("propertiesTransformHeader"),
                                     transformContent_);
    layout->addWidget(transformHeader_);
    layout->addWidget(transformContent_);

    alignContent_ = new QWidget(this);
    auto* alignLayout = new QHBoxLayout(alignContent_);
    alignLayout->setContentsMargins(0, 0, 0, 0);
    auto* alignLeft = new QVBoxLayout();
    alignLeft->setContentsMargins(0, 0, 0, 0);
    alignLeft->addWidget(new QLabel(QCoreApplication::translate("PicturaUi", "Align:"),
                                    alignContent_));
    auto* alignRow = new QHBoxLayout();
    alignRow->setContentsMargins(0, 0, 0, 0);
    alignRow->setSpacing(2);
    for (int edge = 0; edge < 6; ++edge) {
        auto* button = alignButton(
            alignContent_, QStringLiteral("propertiesAlign%1").arg(edge),
            QString::fromLatin1(kAlignIcons[edge]),
            QCoreApplication::translate("PicturaUi", kAlignLabels[edge]));
        connect(button, &QToolButton::clicked, this, [this, edge]() { emit alignRequested(edge); });
        alignButtons_.push_back(button);
        alignRow->addWidget(button);
    }
    alignRow->addStretch(1);
    alignLeft->addLayout(alignRow);
    auto* separator = new QFrame(alignContent_);
    separator->setFrameShape(QFrame::HLine);
    separator->setFrameShadow(QFrame::Sunken);
    alignLeft->addWidget(separator);
    alignLeft->addWidget(new QLabel(QCoreApplication::translate("PicturaUi", "Distribute:"),
                                    alignContent_));
    auto* distributeRow = new QHBoxLayout();
    distributeRow->setContentsMargins(0, 0, 0, 0);
    distributeRow->setSpacing(2);
    for (int edge = 0; edge < 6; ++edge) {
        auto* button = alignButton(
            alignContent_, QStringLiteral("propertiesDistribute%1").arg(edge),
            QString::fromLatin1(kDistributeIcons[edge]),
            QCoreApplication::translate("PicturaUi", kDistributeLabels[edge]));
        connect(button, &QToolButton::clicked, this,
                [this, edge]() { emit distributeRequested(edge); });
        distributeButtons_.push_back(button);
        distributeRow->addWidget(button);
    }
    distributeRow->addStretch(1);
    alignLeft->addLayout(distributeRow);
    alignLayout->addLayout(alignLeft, 1);

    auto* vertical = new QFrame(alignContent_);
    vertical->setFrameShape(QFrame::VLine);
    vertical->setFrameShadow(QFrame::Sunken);
    alignLayout->addWidget(vertical);

    auto* alignRight = new QVBoxLayout();
    alignRight->setContentsMargins(0, 0, 0, 0);
    alignRight->addWidget(new QLabel(QCoreApplication::translate("PicturaUi", "Align To:"),
                                     alignContent_));
    alignTo_ = new QComboBox(alignContent_);
    alignTo_->setObjectName(QStringLiteral("propertiesAlignTo"));
    alignTo_->addItem(QCoreApplication::translate("PicturaUi", "Selection"), 0);
    alignTo_->addItem(QCoreApplication::translate("PicturaUi", "Canvas"), 1);
    alignRight->addWidget(alignTo_);
    alignRight->addStretch(1);
    alignLayout->addLayout(alignRight);

    alignHeader_ = sectionHeader(this,
                                 QCoreApplication::translate("PicturaUi", "Align and distribute"),
                                 QStringLiteral("propertiesAlignHeader"), alignContent_);
    layout->addWidget(alignHeader_);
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
    wireField(angle_, [this](double value) { tools_->setTransformAngle(value); });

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
    const transform_api::LayerRect rect = transform_api::layerRect(*view_, path_);
    if (!rect.valid || rect.width() <= 0 || rect.height() <= 0) {
        return false;
    }
    if (!tools_->beginFreeTransform(path_)) {
        return false;
    }
    sessionOwned_ = true;
    originalSize_ = QSize(rect.width(), rect.height());
    tools_->setTransformPivotPreset(0);
    return true;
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
    tools_->commitFreeTransform();
    emit changed();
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
    emit changed();
}

void PropertiesPixelLayer::syncFields(NumericField* except)
{
    if (!view_ || path_.isEmpty()) {
        for (QWidget* field : {static_cast<QWidget*>(width_), static_cast<QWidget*>(height_),
                               static_cast<QWidget*>(x_), static_cast<QWidget*>(y_),
                               static_cast<QWidget*>(angle_)}) {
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
        angle = transform_angle_degrees(*view_);
    } else {
        const transform_api::LayerRect rect = transform_api::layerRect(*view_, path_);
        if (!rect.valid) {
            return;
        }
        width = rect.width();
        height = rect.height();
        x = rect.left;
        y = rect.top;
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
    syncing_ = false;

    const bool otherSession =
        tools_ && tools_->transformSessionActive() && !sessionOwned_;
    const bool can = !otherSession && (session || view_->layer_can_free_transform(path_));
    for (QWidget* field : {static_cast<QWidget*>(width_), static_cast<QWidget*>(height_),
                           static_cast<QWidget*>(x_), static_cast<QWidget*>(y_),
                           static_cast<QWidget*>(angle_)}) {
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
