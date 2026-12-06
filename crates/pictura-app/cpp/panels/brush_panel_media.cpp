#include "brush_panel.h"

#include "numeric_field.h"
#include "tools.h"

#include <QtCore/QSignalBlocker>
#include <QtGui/QStandardItemModel>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

void BrushPanel::buildMediaTips(QWidget* page, QVBoxLayout* layout)
{
    mediaControls_ = new QWidget(page);
    auto* mediaLayout = new QVBoxLayout(mediaControls_);
    mediaLayout->setContentsMargins(0, 0, 0, 0);
    tipFamily_ = new QComboBox(mediaControls_);
    tipFamily_->setObjectName(QStringLiteral("brushTipFamily"));
    tipFamily_->addItems({tr("Round"), tr("Erodible"), tr("Airbrush Tip"), tr("Sampled"), tr("Bristle")});
    mediaLayout->addWidget(tipFamily_);
    connect(tipFamily_, &QComboBox::currentIndexChanged, this, [this](int family) {
        if (!paint_ || family == 3) {
            return;
        }
        if (family == 4) {
            paint_->setBristleEnabled(true);
        } else {
            paint_->setSampledPreset({});
            paint_->setBristleEnabled(false);
            auto media = paint_->media();
            media.kind = family;
            paint_->setMedia(media);
        }
    });
    sampleSize_ = new QPushButton(tr("Use Sample Size"), mediaControls_);
    sampleSize_->setObjectName(QStringLiteral("brushPanelSampleSize"));
    mediaLayout->addWidget(sampleSize_);
    connect(sampleSize_, &QPushButton::clicked, this, [this] {
        if (paint_ && paint_->sampledSize() > 0) {
            paint_->setSize(paint_->sampledSize());
        }
    });
    const auto valueControl = [this](QWidget* parent, QVBoxLayout* column, const QString& label,
                                     const char* name, int BrushMediaOptions::*member) {
        NumericFieldConfig config;
        config.suffix = QStringLiteral("%");
        config.popup = true;
        config.objectName = QString::fromLatin1(name);
        auto* field = new NumericField(label, config, parent);
        column->addWidget(field);
        connect(field, &NumericField::valueChanged, this, [this, member](double value) {
            if (paint_) {
                auto media = paint_->media();
                media.*member = qRound(value);
                paint_->setMedia(media);
            }
        });
        return field;
    };
    erodibleControls_ = new QWidget(mediaControls_);
    auto* erodibleLayout = new QVBoxLayout(erodibleControls_);
    erodibleLayout->setContentsMargins(0, 0, 0, 0);
    auto* shapes = new QFormLayout;
    erodibleShape_ = new QComboBox(erodibleControls_);
    erodibleShape_->setObjectName(QStringLiteral("brushErodibleShape"));
    erodibleShape_->addItems({tr("Point"), tr("Flat"), tr("Round")});
    shapes->addRow(tr("Shape:"), erodibleShape_);
    erodibleLayout->addLayout(shapes);
    connect(erodibleShape_, &QComboBox::currentIndexChanged, this, [this](int shape) {
        if (paint_) {
            auto media = paint_->media();
            media.shape = shape;
            paint_->setMedia(media);
        }
    });
    erodibleSoftness_ = valueControl(erodibleControls_, erodibleLayout, tr("Softness"),
                                     "brushErodibleSoftness", &BrushMediaOptions::softness);
    auto* sharpen = new QPushButton(tr("Sharpen Tip"), erodibleControls_);
    sharpen->setObjectName(QStringLiteral("brushSharpenTip"));
    erodibleLayout->addWidget(sharpen);
    connect(sharpen, &QPushButton::clicked, this, [this] {
        if (paint_) {
            paint_->setErodibleWear(0.0);
        }
    });
    mediaLayout->addWidget(erodibleControls_);

    sprayControls_ = new QWidget(mediaControls_);
    auto* sprayLayout = new QVBoxLayout(sprayControls_);
    sprayLayout->setContentsMargins(0, 0, 0, 0);
    sprayDistortion_ = valueControl(sprayControls_, sprayLayout, tr("Distortion"),
                                    "brushSprayDistortion", &BrushMediaOptions::distortion);
    sprayGranularity_ = valueControl(sprayControls_, sprayLayout, tr("Granularity"),
                                     "brushSprayGranularity", &BrushMediaOptions::granularity);
    spraySpatterSize_ = valueControl(sprayControls_, sprayLayout, tr("Spatter Size"),
                                     "brushSpraySpatterSize", &BrushMediaOptions::spatterSize);
    spraySpatterAmount_ = valueControl(sprayControls_, sprayLayout, tr("Spatter Amount"),
                                       "brushSpraySpatterAmount", &BrushMediaOptions::spatterAmount);
    mediaLayout->addWidget(sprayControls_);
    layout->addWidget(mediaControls_);
    sampleSize_->hide();
    erodibleControls_->hide();
    sprayControls_->hide();
}

void BrushPanel::refreshMediaTips()
{
    const auto& media = paint_->media();
    const bool sampled = paint_->sampledSize() > 0;
    const auto tool = controller_ ? controller_->activeTool() : ToolId::Brush;
    mediaControls_->setVisible(tool == ToolId::Brush || (tool == ToolId::Pencil && sampled));
    tipFamily_->setEnabled(tool == ToolId::Brush);
    if (auto* model = qobject_cast<QStandardItemModel*>(tipFamily_->model())) {
        model->item(3)->setEnabled(sampled);
    }
    const QSignalBlocker family(tipFamily_);
    tipFamily_->setCurrentIndex(sampled ? 3 : paint_->bristleEnabled() ? 4 : media.kind);
    sampleSize_->setVisible(sampled);
    erodibleControls_->setVisible(media.kind == 1);
    sprayControls_->setVisible(media.kind == 2);
    const QSignalBlocker shape(erodibleShape_);
    erodibleShape_->setCurrentIndex(media.shape);
    const auto set = [](NumericField* field, int value) {
        const QSignalBlocker block(field);
        field->setValue(value);
    };
    set(erodibleSoftness_, media.softness);
    set(sprayDistortion_, media.distortion);
    set(sprayGranularity_, media.granularity);
    set(spraySpatterSize_, media.spatterSize);
    set(spraySpatterAmount_, media.spatterAmount);
}

} // namespace pictura
