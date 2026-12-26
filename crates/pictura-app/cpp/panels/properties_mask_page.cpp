#include "properties_mask_page.h"

#include "memory_refusal.h"

#include "icons.h"
#include "ramp_slider.h"
#include "command_ids.h"
#include <QtCore/QSignalBlocker>
#include <QtWidgets/QFrame>
#include "numeric_field.h"

#include "api/document_bridge.h"
#include "api/layers_bridge.h"
#include "api/selection_bridge.h"

#include <QtCore/QCoreApplication>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

namespace {

QToolButton* footerButton(QWidget* parent, const QString& iconId, const QString& tip,
                          const QString& name)
{
    auto* button = new QToolButton(parent);
    button->setObjectName(name);
    button->setIcon(icon(iconId));
    button->setToolTip(tip);
    button->setAutoRaise(true);
    button->setAccessibleName(tip);
    button->setFocusPolicy(Qt::TabFocus);
    button->setIconSize(QSize(20, 20));
    button->setFixedSize(24, 24);
    return button;
}

NumericField* densityField(QWidget* parent, const QString& name)
{
    return new NumericField(QCoreApplication::translate("PicturaUi", "Density"),
                            NumericFieldConfig{0.0, 100.0, 1.0, 10.0, 0, QStringLiteral("%"), false,
                                               name, name},
                            parent);
}

NumericField* featherField(QWidget* parent, const QString& name)
{
    return new NumericField(QCoreApplication::translate("PicturaUi", "Feather"),
                            NumericFieldConfig{0.0, 250.0, 0.1, 1.0, 1, QStringLiteral(" px"),
                                               false, name, name},
                            parent);
}

double densityPercent(int byte)
{
    return qRound(byte * 100.0 / 255.0);
}

int densityByte(int current, double percent)
{
    if (current >= 0 && densityPercent(current) == percent) {
        return current;
    }
    return qRound(percent * 255.0 / 100.0);
}

} // namespace

PropertiesMaskPage::PropertiesMaskPage(QWidget* parent)
    : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    layout->setSpacing(0);
    auto* selector = new QHBoxLayout;
    selector->setContentsMargins(11, 7, 9, 8);
    selector->setSpacing(4);
    thumbnail_ = new QLabel(this);
    thumbnail_->setObjectName(QStringLiteral("propertiesMaskThumbnail"));
    thumbnail_->setFixedSize(26, 32);
    thumbnail_->setFrameShape(QFrame::Box);
    thumbnail_->setAlignment(Qt::AlignCenter);
    title_ = new QLabel(this);
    title_->setObjectName(QStringLiteral("propertiesMaskTitle"));
    title_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    selector->addWidget(thumbnail_);
    selector->addWidget(title_, 1);
    layerTab_ = footerButton(this, QStringLiteral("layers.mask"), tr("Layer Mask"),
                             QStringLiteral("propertiesLayerMaskTab"));
    vectorTab_ = footerButton(this, QStringLiteral("layers.kindShape"), tr("Vector Mask"),
                              QStringLiteral("propertiesVectorMaskTab"));
    for (auto* tab : {layerTab_, vectorTab_}) {
        tab->setCheckable(true);
        selector->addWidget(tab);
    }
    connect(layerTab_, &QToolButton::clicked, this, [this] {
        emit targetRequested(hasMask_ ? AdjustmentTarget::LayerMask : AdjustmentTarget::AddMask);
    });
    connect(vectorTab_, &QToolButton::clicked, this, [this] {
        emit targetRequested(hasVector_ ? AdjustmentTarget::VectorMask : AdjustmentTarget::AddVector);
    });
    layout->addLayout(selector);
    auto* divider = new QFrame(this);
    divider->setObjectName(QStringLiteral("propertiesDivider"));
    divider->setFixedHeight(1);
    layout->addWidget(divider);

    const auto fields = [this, layout](const QString& name, NumericField*& density, NumericField*& feather) {
        auto* section = new QWidget(this);
        auto* rows = new QVBoxLayout(section);
        rows->setContentsMargins(12, 12, 9, 9);
        rows->setSpacing(0);
        density = densityField(section, name + QStringLiteral("Density"));
        feather = featherField(section, name + QStringLiteral("Feather"));
        for (auto* field : {density, feather}) {
            const int scale = field == density ? 1 : 10;
            auto* slider = new RampSlider(section);
            slider->setObjectName(field->objectName() + QStringLiteral("Slider"));
            slider->setCompactTrack(true);
            slider->setAccessibleName(field->labelText());
            slider->setRange(0, field == density ? 100 : 2500);
            rows->addWidget(field);
            rows->addWidget(slider);
            if (field == density) rows->addSpacing(12);
            connect(slider, &QSlider::valueChanged, field, [slider, field, scale](int value) {
                field->setValue(double(value) / scale);
                if (slider->isSliderDown()) emit field->valueChanged(field->value());
                else emit field->valueCommitted(field->value());
            });
            connect(slider, &QSlider::sliderReleased, field, [field] {
                emit field->valueCommitted(field->value());
            });
            connect(field, &NumericField::valueChanged, slider, [slider, scale](double value) {
                const QSignalBlocker block(slider);
                slider->setValue(qRound(value * scale));
            });
        }
        layout->addWidget(section);
        return section;
    };
    maskSection_ = fields(QStringLiteral("propertiesMask"), maskDensity_, maskFeather_);
    vectorMaskSection_ = fields(QStringLiteral("propertiesVectorMask"), vectorMaskDensity_, vectorMaskFeather_);

    refine_ = new QWidget(this);
    refine_->setObjectName(QStringLiteral("propertiesMaskRefine"));
    auto* refine = new QHBoxLayout(refine_);
    refine->setContentsMargins(12, 5, 9, 6);
    refine->addWidget(new QLabel(tr("Refine:"), refine_), 1, Qt::AlignTop);
    auto* buttons = new QVBoxLayout;
    buttons->setSpacing(5);
    const auto action = [this, buttons](const QString& label, const QString& name) {
        auto* button = new QToolButton(refine_);
        button->setText(label);
        button->setObjectName(name);
        button->setToolButtonStyle(Qt::ToolButtonTextOnly);
        button->setMinimumSize(126, 23);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        buttons->addWidget(button);
        return button;
    };
    auto* select = action(tr("Select and Mask…"), QStringLiteral("propertiesSelectAndMask"));
    maskRange_ = action(tr("Color Range…"), QStringLiteral("propertiesMaskColorRange"));
    maskInvert_ = action(tr("Invert"), QStringLiteral("propertiesMaskInvert"));
    connect(select, &QToolButton::clicked, this, [this] {
        emit commandRequested(QString::fromLatin1(command_ids::PanelLayersRefineMask));
    });
    connect(maskRange_, &QToolButton::clicked, this, &PropertiesMaskPage::maskColorRangeRequested);
    refine->addLayout(buttons);
    layout->addWidget(refine_);
    layout->addStretch(1);

    footer_ = new QWidget(this);
    footer_->setObjectName(QStringLiteral("propertiesMaskFooter"));
    footer_->hide();
    auto* bar = new QHBoxLayout(footer_);
    bar->setContentsMargins(8, 2, 10, 2);
    bar->setSpacing(4);
    bar->addStretch(1);
    const auto tool = [this, bar](const char* glyph, const QString& tip, const char* name) {
        auto* button = footerButton(footer_, QString::fromLatin1(glyph), tip, QString::fromLatin1(name));
        bar->addWidget(button);
        return button;
    };
    load_ = tool("path.loadSelection", tr("Load mask as selection"), "propertiesMaskLoad");
    maskApply_ = tool("properties.applyMask", tr("Apply layer mask"), "propertiesMaskApply");
    vectorMaskRasterize_ = tool("properties.rasterizeMask", tr("Rasterize vector mask"), "propertiesVectorMaskRasterize");
    maskEnable_ = tool("layers.eyeOff", tr("Enable layer mask"), "propertiesMaskEnable");
    maskDisable_ = tool("layers.eyeOn", tr("Disable layer mask"), "propertiesMaskDisable");
    vectorMaskEnable_ = tool("layers.eyeOff", tr("Enable vector mask"), "propertiesVectorMaskEnable");
    vectorMaskDisable_ = tool("layers.eyeOn", tr("Disable vector mask"), "propertiesVectorMaskDisable");
    maskDelete_ = tool("layers.delete", tr("Delete layer mask"), "propertiesMaskDelete");
    vectorMaskDelete_ = tool("layers.delete", tr("Delete vector mask"), "propertiesVectorMaskDelete");
    maskLink_ = tool("layers.unlink2", tr("Link layer mask"), "propertiesMaskLink");
    maskUnlink_ = tool("layers.link", tr("Unlink layer mask"), "propertiesMaskUnlink");
    vectorMaskLink_ = tool("layers.unlink2", tr("Link vector mask"), "propertiesVectorMaskLink");
    vectorMaskUnlink_ = tool("layers.link", tr("Unlink vector mask"), "propertiesVectorMaskUnlink");
    connect(load_, &QToolButton::clicked, this, [this] {
        if (!view_) return;
        if (target_ == AdjustmentTarget::VectorMask) {
            if (!vector_mask_load_selection(*view_))
                reportMemoryRefusal(this, tr("load vector mask as selection"));
        } else {
            view_->mask_selection(layer_selection_anchor(*view_), QStringLiteral("new"));
        }
    });
    connect(maskEnable_, &QToolButton::clicked, this, [this]() {
        if (view_ && layer_mask_set_enabled(*view_, true)) {
            emit changed();
        }
    });
    connect(maskDisable_, &QToolButton::clicked, this, [this]() {
        if (view_ && layer_mask_set_enabled(*view_, false)) {
            emit changed();
        }
    });
    connect(maskLink_, &QToolButton::clicked, this, [this]() {
        if (view_ && layer_mask_set_linked(*view_, true)) {
            emit changed();
        }
    });
    connect(maskUnlink_, &QToolButton::clicked, this, [this]() {
        if (view_ && layer_mask_set_linked(*view_, false)) {
            emit changed();
        }
    });
    connect(maskDelete_, &QToolButton::clicked, this, [this]() {
        if (view_ && layer_mask_delete(*view_)) {
            emit changed();
        }
    });
    connect(maskApply_, &QToolButton::clicked, this, [this]() {
        if (view_ && layer_mask_apply(*view_)) {
            emit changed();
        }
    });

    const auto wireRefinement = [this](NumericField* field, auto set) {
        connect(field, &NumericField::valueChanged, this, [this, set](double v) {
            if (view_) {
                set(*view_, v, false);
            }
        });
        connect(field, &NumericField::valueCommitted, this, [this, set](double v) {
            if (view_) {
                set(*view_, v, true);
                emit changed();
            }
        });
    };
    wireRefinement(maskDensity_, [](PictureView& view, double percent, bool commit) {
        return layer_mask_set_density(view, densityByte(layer_mask_density(view), percent),
                                      commit);
    });
    wireRefinement(maskFeather_, &layer_mask_set_feather);
    wireRefinement(vectorMaskDensity_, [](PictureView& view, double percent, bool commit) {
        return vector_mask_set_density(view, densityByte(vector_mask_density(view), percent),
                                       commit);
    });
    wireRefinement(vectorMaskFeather_, &vector_mask_set_feather);
    connect(maskInvert_, &QToolButton::clicked, this, [this]() {
        if (view_) {
            if (!layer_mask_invert(*view_)) {
                reportMemoryRefusal(this, tr("invert layer mask"));
            } else {
                emit changed();
            }
        }
    });

    connect(vectorMaskEnable_, &QToolButton::clicked, this, [this]() {
        if (view_ && vector_mask_set_enabled(*view_, true)) {
            emit changed();
        }
    });
    connect(vectorMaskDisable_, &QToolButton::clicked, this, [this]() {
        if (view_ && vector_mask_set_enabled(*view_, false)) {
            emit changed();
        }
    });
    connect(vectorMaskLink_, &QToolButton::clicked, this, [this]() {
        if (view_ && vector_mask_set_linked(*view_, true)) {
            emit changed();
        }
    });
    connect(vectorMaskUnlink_, &QToolButton::clicked, this, [this]() {
        if (view_ && vector_mask_set_linked(*view_, false)) {
            emit changed();
        }
    });
    connect(vectorMaskDelete_, &QToolButton::clicked, this, [this]() {
        if (view_ && vector_mask_delete(*view_)) {
            emit changed();
        }
    });
    connect(vectorMaskRasterize_, &QToolButton::clicked, this, [this]() {
        if (view_ && vector_mask_rasterize(*view_)) {
            emit changed();
        }
    });
}

void PropertiesMaskPage::restoreSelection()
{
    layerTab_->setChecked(target_ == AdjustmentTarget::LayerMask);
    vectorTab_->setChecked(target_ == AdjustmentTarget::VectorMask);
}

void PropertiesMaskPage::setTarget(PictureView* view, const QString& path,
                                   const layers_api::LayerRow& row, AdjustmentTarget target)
{
    view_ = view;
    target_ = target;
    hasMask_ = row.hasMask;
    hasVector_ = row.hasVectorMask;
    const bool vector = target == AdjustmentTarget::VectorMask;
    const bool layer = target == AdjustmentTarget::LayerMask;
    const bool empty = target == AdjustmentTarget::EmptyMasks;
    const bool shape = row.shape;
    restoreSelection();
    const auto identify = [](QToolButton* button, const QString& label, const QString& glyph) {
        button->setToolTip(label);
        button->setAccessibleName(label);
        button->setIcon(icon(glyph));
    };
    identify(layerTab_, hasMask_ ? tr("Layer Mask") : tr("Add layer mask"),
             hasMask_ ? QStringLiteral("layers.mask") : QStringLiteral("properties.addMask"));
    identify(vectorTab_, shape ? tr("Shape Path") : hasVector_ ? tr("Vector Mask")
             : vector_mask_current_path_available(*view) ? tr("Add vector mask from current path")
                                                         : tr("Add vector mask"),
             shape ? QStringLiteral("layers.kindShape") : hasVector_ ? QStringLiteral("properties.vectorMask")
                                                                    : QStringLiteral("properties.addVectorMask"));
    title_->setText(vector ? (shape ? tr("Shape Path") : tr("Vector Mask"))
                           : layer ? tr("Layer Mask") : tr("No mask selected"));
    QFont font = title_->font();
    font.setItalic(empty);
    title_->setFont(font);
    if (target != AdjustmentTarget::Content) {
        const QImage image = properties_mask_thumbnail(*view, vector, 30);
        thumbnail_->setPixmap(image.isNull()
            ? icon(QStringLiteral("layers.kindAdjustment")).pixmap(20, 20)
            : QPixmap::fromImage(image).scaled(24, 30, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }
    const bool single = selected_layer_paths(*view).size() == 1;
    layerTab_->setEnabled(single);
    vectorTab_->setEnabled(single);
    vectorMaskSection_->setEnabled(single && hasVector_);
    maskSection_->setVisible(!vector);
    maskSection_->setEnabled(single && hasMask_);
    vectorMaskSection_->setVisible(vector);
    refine_->setEnabled(single && hasMask_ && !vector);
    maskRange_->setEnabled(color_range_available(*view));
    maskRange_->setToolTip(color_range_available(*view)
        ? tr("Replace layer mask pixels with the sampled color range")
        : tr("Color Range is unavailable in this document mode or bit depth."));
    footer_->setEnabled(single && !empty);
    load_->setEnabled(layer || vector);
    maskApply_->setVisible(!vector);
    maskApply_->setEnabled(hasMask_ && row.kind != QLatin1String("group")
        && !row.hasAdjustment && !row.smartObject && !view->layer_is_fill_content(path));
    maskEnable_->setVisible(!vector && row.maskDisabled);
    maskDisable_->setVisible(!vector && !row.maskDisabled);
    maskLink_->setVisible(layer && !row.maskLinked);
    maskUnlink_->setVisible(layer && row.maskLinked);
    maskDelete_->setVisible(!vector);
    vectorMaskRasterize_->setVisible(vector);
    vectorMaskRasterize_->setEnabled(!shape && hasVector_);
    vectorMaskEnable_->setVisible(vector && row.vectorMaskDisabled);
    vectorMaskDisable_->setVisible(vector && !row.vectorMaskDisabled);
    vectorMaskLink_->setVisible(vector && !shape && !row.vectorMaskLinked);
    vectorMaskUnlink_->setVisible(vector && !shape && row.vectorMaskLinked);
    vectorMaskDelete_->setVisible(vector);
    vectorMaskDelete_->setEnabled(!shape);
    const auto sync = [](NumericField* field, double value, int scale) {
        field->setValue(value);
        auto* slider = field->parentWidget()->findChild<RampSlider*>(field->objectName() + QStringLiteral("Slider"));
        const QSignalBlocker block(slider);
        slider->setValue(qRound(value * scale));
    };
    if (single && hasMask_) {
        sync(maskDensity_, densityPercent(layer_mask_density(*view)), 1);
        sync(maskFeather_, layer_mask_feather(*view), 10);
    } else {
        maskDensity_->setBlank(true);
        maskFeather_->setBlank(true);
    }
    if (single && hasVector_) {
        sync(vectorMaskDensity_, densityPercent(vector_mask_density(*view)), 1);
        sync(vectorMaskFeather_, vector_mask_feather(*view), 10);
    } else {
        vectorMaskDensity_->setBlank(true);
        vectorMaskFeather_->setBlank(true);
    }
}

void PropertiesMaskPage::clear()
{
    view_ = nullptr;
    target_ = AdjustmentTarget::Content;
    restoreSelection();
    footer_->hide();
    maskSection_->hide();
    vectorMaskSection_->hide();
}

bool PropertiesMaskPage::layerMaskVisibleForTest() const
{
    return target_ == AdjustmentTarget::LayerMask && hasMask_;
}

bool PropertiesMaskPage::vectorMaskVisibleForTest() const
{
    return target_ == AdjustmentTarget::VectorMask && hasVector_;
}

} // namespace pictura

#include "moc_properties_mask_page.cpp"
