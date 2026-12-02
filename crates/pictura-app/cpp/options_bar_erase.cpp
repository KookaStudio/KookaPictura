// The options bars of the colour erasers: Background Eraser and Magic Eraser.
// Part of OptionsBar; split from options_bar.cpp along the page seam.

#include "options_bar.h"
#include "icons.h"
#include <QtCore/QCoreApplication>
#include <QtCore/QSignalBlocker>
#include <QtCore/QtMath>

#include "panels/numeric_field.h"

#include <QtWidgets/QButtonGroup>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QToolButton>

namespace pictura {

namespace {

QComboBox* addErasePicker(QHBoxLayout* layout, QWidget* page, const QString& label,
                          const QString& name, const QStringList& items, int current)
{
    layout->addWidget(new QLabel(label, page));
    auto* combo = new QComboBox(page);
    combo->setObjectName(name);
    combo->addItems(items);
    combo->setCurrentIndex(current);
    layout->addWidget(combo);
    return combo;
}

QCheckBox* addEraseToggle(QHBoxLayout* layout, QWidget* page, const QString& label,
                          const QString& name, bool checked)
{
    auto* box = new QCheckBox(label, page);
    box->setObjectName(name);
    box->setChecked(checked);
    layout->addWidget(box);
    return box;
}

} // namespace

// CS6's Background Eraser bar: the brush tip, Sampling, Limits, Tolerance
// (50 %), and Protect Foreground Color.
QWidget* OptionsBar::buildBackgroundEraserPage(ToolId id)
{
    auto* page = new QWidget(stack_);
    auto* layout = new QHBoxLayout(page);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->addWidget(toolButton(id, page));
    addBrushTipFields(layout, page);

    const BackgroundEraseOptions initial =
        controller_ ? backgroundErase_->get() : BackgroundEraseOptions{};
    const auto update = [this](auto edit) {
        if (controller_) {
            BackgroundEraseOptions o = backgroundErase_->get();
            edit(o);
            backgroundErase_->set(o);
        }
    };
    auto* sampling = new QButtonGroup(page);
    const auto sampleButton = [page, layout, sampling](int mode, const QString& label,
                                                       const QString& iconId) {
        auto* button = new QToolButton(page);
        button->setObjectName(QStringLiteral("optionsBackgroundEraseSampling%1").arg(mode));
        button->setText(label);
        button->setAccessibleName(label);
        button->setToolTip(label);
        button->setIcon(icon(iconId));
        button->setIconSize(QSize(20, 20));
        button->setAutoRaise(true);
        button->setCheckable(true);
        button->setFocusPolicy(Qt::StrongFocus);
        sampling->addButton(button, mode);
        layout->addWidget(button);
    };
    sampleButton(0, QCoreApplication::translate("PicturaUi", "Continuous"),
                 QStringLiteral("tool.colorsampler"));
    sampleButton(1, QCoreApplication::translate("PicturaUi", "Once"),
                 QStringLiteral("tool.eyedropper"));
    sampleButton(2, QCoreApplication::translate("PicturaUi", "Background Swatch"),
                 QStringLiteral("window.panels.swatches"));
    sampling->button(initial.sampling)->setChecked(true);
    connect(sampling, &QButtonGroup::idClicked, this,
            [update](int i) { update([i](BackgroundEraseOptions& o) { o.sampling = i; }); });
    auto* limits = addErasePicker(
        layout, page, QCoreApplication::translate("PicturaUi", "Limits:"), QStringLiteral("optionsBackgroundEraseLimits"),
        {QCoreApplication::translate("PicturaUi", "Discontiguous"), QCoreApplication::translate("PicturaUi", "Contiguous"), QCoreApplication::translate("PicturaUi", "Find Edges")},
        initial.limits);
    connect(limits, &QComboBox::currentIndexChanged, this,
            [update](int i) { update([i](BackgroundEraseOptions& o) { o.limits = i; }); });

    auto* tolerance = new NumericField(
        QCoreApplication::translate("PicturaUi", "Tolerance:"),
        numericConfig(0, 100, 1, 0, QStringLiteral("%"), true,
                      QStringLiteral("optionsBackgroundEraseTolerance")),
        page);
    tolerance->setValue(initial.tolerance);
    layout->addWidget(tolerance);
    connect(tolerance, &NumericField::valueChanged, this, [update](double v) {
        update([v](BackgroundEraseOptions& o) { o.tolerance = qRound(v); });
    });

    auto* protect =
        addEraseToggle(layout, page, QCoreApplication::translate("PicturaUi", "Protect Foreground Color"),
                       QStringLiteral("optionsBackgroundEraseProtect"), initial.protectForeground);
    connect(protect, &QCheckBox::toggled, this, [update](bool on) {
        update([on](BackgroundEraseOptions& o) { o.protectForeground = on; });
    });

    const QString pressureLabel = QCoreApplication::translate("PicturaUi", "Pen Pressure for Size");
    auto* pressure = new QToolButton(page);
    pressure->setObjectName(QStringLiteral("optionsBackgroundErasePressureSize"));
    pressure->setText(pressureLabel);
    pressure->setAccessibleName(pressureLabel);
    pressure->setToolTip(pressureLabel);
    pressure->setIcon(icon(QStringLiteral("options.pressureSize")));
    pressure->setIconSize(QSize(20, 20));
    pressure->setAutoRaise(true);
    pressure->setCheckable(true);
    pressure->setFocusPolicy(Qt::StrongFocus);
    pressure->setChecked(initial.sizeControl == 1);
    layout->addWidget(pressure);

    if (controller_) {
        if (initial.sizeControl != 1) {
            backgroundEraserSizeBeforePressure_ = initial.sizeControl;
        }
        connect(pressure, &QToolButton::clicked, this, [this, update](bool on) {
            update([this, on](BackgroundEraseOptions& o) {
                o.sizeControl = on ? 1 : backgroundEraserSizeBeforePressure_;
            });
        });
        connect(controller_, &ToolController::backgroundEraserOptionsChanged, page,
                [this, sampling, limits, tolerance, protect, pressure] {
            const auto o = backgroundErase_->get();
            if (o.sizeControl != 1) {
                backgroundEraserSizeBeforePressure_ = o.sizeControl;
            }
            const QSignalBlocker blockLimits(limits), blockProtect(protect);
            sampling->button(o.sampling)->setChecked(true);
            limits->setCurrentIndex(o.limits);
            tolerance->setValue(o.tolerance);
            protect->setChecked(o.protectForeground);
            pressure->setChecked(o.sizeControl == 1);
        });
    }

    layout->addStretch(1);
    return page;
}

// CS6's Magic Eraser bar: Tolerance (32, the Magic Wand's scale), Anti-alias,
// Contiguous, Sample All Layers, and Opacity.
QWidget* OptionsBar::buildMagicEraserPage(ToolId id)
{
    auto* page = new QWidget(stack_);
    auto* layout = new QHBoxLayout(page);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->addWidget(toolButton(id, page));

    const MagicEraseOptions initial =
        controller_ ? magicErase_->get() : MagicEraseOptions{};
    const auto update = [this](auto edit) {
        if (controller_) {
            MagicEraseOptions o = magicErase_->get();
            edit(o);
            magicErase_->set(o);
        }
    };
    auto* tolerance = new NumericField(
        QCoreApplication::translate("PicturaUi", "Tolerance:"),
        numericConfig(0, 255, 1, 0, QString(), true, QStringLiteral("optionsMagicEraseTolerance")),
        page);
    tolerance->setValue(initial.tolerance);
    layout->addWidget(tolerance);
    connect(tolerance, &NumericField::valueChanged, this, [update](double v) {
        update([v](MagicEraseOptions& o) { o.tolerance = qRound(v); });
    });

    auto* antialias = addEraseToggle(layout, page, QCoreApplication::translate("PicturaUi", "Anti-alias"),
                                     QStringLiteral("optionsMagicEraseAntialias"),
                                     initial.antialias);
    connect(antialias, &QCheckBox::toggled, this,
            [update](bool on) { update([on](MagicEraseOptions& o) { o.antialias = on; }); });
    auto* contiguous = addEraseToggle(layout, page, QCoreApplication::translate("PicturaUi", "Contiguous"),
                                      QStringLiteral("optionsMagicEraseContiguous"),
                                      initial.contiguous);
    connect(contiguous, &QCheckBox::toggled, this,
            [update](bool on) { update([on](MagicEraseOptions& o) { o.contiguous = on; }); });
    auto* sampleAll = addEraseToggle(layout, page, QCoreApplication::translate("PicturaUi", "Sample All Layers"),
                                     QStringLiteral("optionsMagicEraseSampleAll"),
                                     initial.sampleAllLayers);
    connect(sampleAll, &QCheckBox::toggled, this, [update](bool on) {
        update([on](MagicEraseOptions& o) { o.sampleAllLayers = on; });
    });

    auto* opacity = new NumericField(
        QCoreApplication::translate("PicturaUi", "Opacity:"),
        numericConfig(0, 100, 1, 0, QStringLiteral("%"), true,
                      QStringLiteral("optionsMagicEraseOpacity")),
        page);
    opacity->setValue(initial.opacity);
    layout->addWidget(opacity);
    connect(opacity, &NumericField::valueChanged, this, [update](double v) {
        update([v](MagicEraseOptions& o) { o.opacity = qRound(v); });
    });

    layout->addStretch(1);
    return page;
}

} // namespace pictura
