#include "properties_mask_page.h"

#include "memory_refusal.h"

#include "icons.h"
#include "numeric_field.h"

#include "api/document_bridge.h"
#include "api/layers_bridge.h"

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
    return button;
}

NumericField* densityField(QWidget* parent, const QString& name)
{
    return new NumericField(QCoreApplication::translate("PicturaUi", "Density"),
                            NumericFieldConfig{0.0, 100.0, 1.0, 10.0, 0, QStringLiteral("%"), true,
                                               name, name},
                            parent);
}

NumericField* featherField(QWidget* parent, const QString& name)
{
    return new NumericField(QCoreApplication::translate("PicturaUi", "Feather"),
                            NumericFieldConfig{0.0, 250.0, 0.1, 1.0, 1, QStringLiteral(" px"),
                                               true, name, name},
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

    maskSection_ = new QWidget(this);
    auto* maskLayout = new QVBoxLayout(maskSection_);
    maskLayout->setContentsMargins(0, 8, 0, 0);
    auto* maskTitle = new QLabel(QCoreApplication::translate("PicturaUi", "Mask"), maskSection_);
    QFont maskBold = maskTitle->font();
    maskBold.setBold(true);
    maskTitle->setFont(maskBold);
    maskLayout->addWidget(maskTitle);
    maskLayout->addWidget(new QLabel(QCoreApplication::translate("PicturaUi", "Layer Mask"), maskSection_));
    auto* maskButtons = new QHBoxLayout();
    const auto maskButton = [this, maskButtons](const QString& iconId, const QString& tip,
                                                const QString& name) {
        QToolButton* button = footerButton(maskSection_, iconId, tip, name);
        maskButtons->addWidget(button);
        return button;
    };
    maskEnable_ = maskButton(QStringLiteral("layers.eyeOn"), QStringLiteral("Enable the layer mask"),
                             QStringLiteral("propertiesMaskEnable"));
    maskDisable_ = maskButton(QStringLiteral("layers.eyeOff"),
                              QStringLiteral("Disable the layer mask"),
                              QStringLiteral("propertiesMaskDisable"));
    maskLink_ = maskButton(QStringLiteral("layers.link"), QStringLiteral("Link the layer mask"),
                           QStringLiteral("propertiesMaskLink"));
    maskUnlink_ = maskButton(QStringLiteral("layers.link"), QStringLiteral("Unlink the layer mask"),
                             QStringLiteral("propertiesMaskUnlink"));
    maskDelete_ = maskButton(QStringLiteral("layers.delete"),
                             QStringLiteral("Delete the layer mask"),
                             QStringLiteral("propertiesMaskDelete"));
    maskApply_ = maskButton(QStringLiteral("layers.mask"), QStringLiteral("Apply the layer mask"),
                            QStringLiteral("propertiesMaskApply"));
    maskButtons->addStretch(1);
    maskLayout->addLayout(maskButtons);
    maskDensity_ = densityField(maskSection_, QStringLiteral("propertiesMaskDensity"));
    maskFeather_ = featherField(maskSection_, QStringLiteral("propertiesMaskFeather"));
    maskLayout->addWidget(maskDensity_);
    maskLayout->addWidget(maskFeather_);
    maskInvert_ = new QToolButton(maskSection_);
    maskInvert_->setText(QCoreApplication::translate("PicturaUi", "Invert"));
    maskInvert_->setToolTip(QCoreApplication::translate("PicturaUi", "Invert the layer mask"));
    maskInvert_->setObjectName(QStringLiteral("propertiesMaskInvert"));
    maskLayout->addWidget(maskInvert_);
    maskSection_->hide();
    layout->addWidget(maskSection_);

    vectorMaskSection_ = new QWidget(this);
    auto* vectorLayout = new QVBoxLayout(vectorMaskSection_);
    vectorLayout->setContentsMargins(0, 8, 0, 0);
    auto* vectorTitle = new QLabel(QCoreApplication::translate("PicturaUi", "Vector Mask"), vectorMaskSection_);
    QFont vectorBold = vectorTitle->font();
    vectorBold.setBold(true);
    vectorTitle->setFont(vectorBold);
    vectorLayout->addWidget(vectorTitle);
    auto* vectorButtons = new QHBoxLayout();
    const auto vectorButton = [this, vectorButtons](const QString& iconId, const QString& tip,
                                                    const QString& name) {
        QToolButton* button = footerButton(vectorMaskSection_, iconId, tip, name);
        vectorButtons->addWidget(button);
        return button;
    };
    vectorMaskEnable_ = vectorButton(QStringLiteral("layers.eyeOn"),
                                     QStringLiteral("Enable the vector mask"),
                                     QStringLiteral("propertiesVectorMaskEnable"));
    vectorMaskDisable_ = vectorButton(QStringLiteral("layers.eyeOff"),
                                      QStringLiteral("Disable the vector mask"),
                                      QStringLiteral("propertiesVectorMaskDisable"));
    vectorMaskLink_ = vectorButton(QStringLiteral("layers.link"),
                                   QStringLiteral("Link the vector mask"),
                                   QStringLiteral("propertiesVectorMaskLink"));
    vectorMaskUnlink_ = vectorButton(QStringLiteral("layers.link"),
                                     QStringLiteral("Unlink the vector mask"),
                                     QStringLiteral("propertiesVectorMaskUnlink"));
    vectorMaskDelete_ = vectorButton(QStringLiteral("layers.delete"),
                                     QStringLiteral("Delete the vector mask"),
                                     QStringLiteral("propertiesVectorMaskDelete"));
    vectorMaskRasterize_ = vectorButton(QStringLiteral("layers.mask"),
                                        QStringLiteral("Rasterize the vector mask"),
                                        QStringLiteral("propertiesVectorMaskRasterize"));
    vectorButtons->addStretch(1);
    vectorLayout->addLayout(vectorButtons);
    vectorMaskDensity_ =
        densityField(vectorMaskSection_, QStringLiteral("propertiesVectorMaskDensity"));
    vectorMaskFeather_ =
        featherField(vectorMaskSection_, QStringLiteral("propertiesVectorMaskFeather"));
    vectorLayout->addWidget(vectorMaskDensity_);
    vectorLayout->addWidget(vectorMaskFeather_);
    vectorMaskSection_->hide();
    layout->addWidget(vectorMaskSection_);
    layout->addStretch(1);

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

void PropertiesMaskPage::setTarget(PictureView* view, const QString& path,
                                   const pictura::layers_api::LayerRow& row)
{
    view_ = view;
    path_ = path;
    maskSection_->setVisible(row.hasMask);
    vectorMaskSection_->setVisible(row.hasVectorMask);
    if (maskApply_) {
        // Apply bakes the mask into the layer's own pixels, so it needs a
        // pixel layer: not a smart object, group, or adjustment/fill.
        const bool procedural = row.kind == QLatin1String("group")
            || row.kind == QLatin1String("adjustment");
        maskApply_->setEnabled(view && !procedural && !row.smartObject
                               && !view->layer_is_fill_content(path));
    }
    if (view && row.hasMask) {
        maskDensity_->setValue(densityPercent(layer_mask_density(*view)));
        maskFeather_->setValue(layer_mask_feather(*view));
    }
    if (view && row.hasVectorMask) {
        vectorMaskDensity_->setValue(densityPercent(vector_mask_density(*view)));
        vectorMaskFeather_->setValue(vector_mask_feather(*view));
    }
}

void PropertiesMaskPage::clear()
{
    view_ = nullptr;
    path_.clear();
    maskSection_->hide();
    vectorMaskSection_->hide();
}

bool PropertiesMaskPage::layerMaskVisibleForTest() const
{
    return maskSection_ && maskSection_->isVisibleTo(this);
}

bool PropertiesMaskPage::vectorMaskVisibleForTest() const
{
    return vectorMaskSection_ && vectorMaskSection_->isVisibleTo(this);
}

} // namespace pictura

#include "moc_properties_mask_page.cpp"
