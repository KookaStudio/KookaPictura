#include "acr_toolbar.h"

#include "icons.h"
#include "theme.h"

#include <QtCore/QSize>
#include <QtWidgets/QButtonGroup>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QToolButton>

namespace pictura {

namespace {

QString toolObjectName(AcrTool tool)
{
    switch (tool) {
    case AcrTool::Zoom: return QStringLiteral("acrToolZoom");
    case AcrTool::Hand: return QStringLiteral("acrToolHand");
    case AcrTool::WhiteBalance: return QStringLiteral("acrToolWhiteBalance");
    case AcrTool::ColorSampler: return QStringLiteral("acrToolColorSampler");
    case AcrTool::TargetedAdjustment: return QStringLiteral("acrToolTargetedAdjustment");
    case AcrTool::Crop: return QStringLiteral("acrToolCrop");
    case AcrTool::Straighten: return QStringLiteral("acrToolStraighten");
    case AcrTool::AdjustmentBrush: return QStringLiteral("acrToolAdjustmentBrush");
    case AcrTool::GraduatedFilter: return QStringLiteral("acrToolGraduatedFilter");
    case AcrTool::RadialFilter: return QStringLiteral("acrToolRadialFilter");
    case AcrTool::SpotRemoval: return QStringLiteral("acrToolSpotRemoval");
    case AcrTool::RedEye: return QStringLiteral("acrToolRedEye");
    }
    return QStringLiteral("acrToolZoom");
}

} // namespace

AcrToolbar::AcrToolbar(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("acrToolbar"));
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(2, 0, 2, 0);
    row->setSpacing(2);
    group_ = new QButtonGroup(this);
    group_->setExclusive(true);

    addTool(AcrTool::Zoom, QStringLiteral("tool.zoom"), tr("Zoom"),
            tr("Zoom tool: click the preview to zoom in, Alt-click to zoom out"));
    addTool(AcrTool::Hand, QStringLiteral("tool.hand"), tr("Hand"),
            tr("Hand tool: drag to pan, or middle-drag with any tool"));
    addTool(AcrTool::WhiteBalance, QStringLiteral("tool.eyedropper"), tr("White Balance"),
            tr("White Balance tool: click a neutral area to set Temperature and Tint"));
    addTool(AcrTool::ColorSampler, QStringLiteral("tool.colorsampler"), tr("Color Sampler"),
            tr("Color Sampler tool: click the preview to place a sample marker"));
    addTool(AcrTool::TargetedAdjustment, QStringLiteral("curves.target"),
            tr("Targeted Adjustment"),
            tr("Targeted Adjustment: drag over the preview to adjust the active Tone Curve or HSL/Grayscale control"));
    addTool(AcrTool::Crop, QStringLiteral("tool.crop"), tr("Crop"),
            tr("Crop: drag a rectangle on the preview; click without dragging to reset"));
    addTool(AcrTool::Straighten, QStringLiteral("crop.straighten"), tr("Straighten"),
            tr("Straighten: drag across the preview to set the straighten angle"));
    addTool(AcrTool::SpotRemoval, QStringLiteral("tool.spothealingbrush"), tr("Spot Removal"),
            tr("Spot Removal: click or drag over a blemish to heal it from nearby pixels"));
    addTool(AcrTool::RedEye, QStringLiteral("tool.redeye"), tr("Red Eye"),
            tr("Red Eye Removal: drag a box around a red pupil"));
    addTool(AcrTool::AdjustmentBrush, QStringLiteral("tool.brush"), tr("Adjustment Brush"),
            tr("Adjustment Brush: paint on the preview with the local adjustments below"));
    addTool(AcrTool::GraduatedFilter, QStringLiteral("adjustments.gradient"),
            tr("Graduated Filter"),
            tr("Graduated Filter: drag a line from the full-effect end to the clear end"));
    addTool(AcrTool::RadialFilter, QStringLiteral("tool.ellipse"), tr("Radial Filter"),
            tr("Radial Filter: drag from the centre to the ellipse edge"));

    row->addStretch(1);
    addRotateButton(QStringLiteral("acrRotateCcw"), QStringLiteral("image.rotate90ccw"),
                    tr("Rotate 90° counter-clockwise"));
    addRotateButton(QStringLiteral("acrRotateCw"), QStringLiteral("image.rotate90cw"),
                    tr("Rotate 90° clockwise"));
    setActiveTool(AcrTool::Zoom);
}

void AcrToolbar::addTool(AcrTool tool, const QString& iconId, const QString& name,
                         const QString& tooltip)
{
    auto* button = new QToolButton(this);
    button->setObjectName(toolObjectName(tool));
    button->setIcon(pictura::icon(iconId));
    button->setIconSize(QSize(Theme::scaled(16), Theme::scaled(16)));
    button->setAutoRaise(true);
    button->setToolTip(tooltip);
    button->setAccessibleName(name);
    button->setEnabled(true);
    button->setCheckable(true);
    buttons_.insert(int(tool), button);
    if (auto* layout = qobject_cast<QHBoxLayout*>(this->layout())) {
        layout->addWidget(button);
    }
    group_->addButton(button, int(tool));
    connect(button, &QToolButton::clicked, this, [this, tool]() {
        active_ = tool;
        emit toolChanged();
    });
}

void AcrToolbar::addRotateButton(const QString& objectName, const QString& iconId,
                                 const QString& tooltip)
{
    auto* button = new QToolButton(this);
    button->setObjectName(objectName);
    button->setIcon(pictura::icon(iconId));
    button->setIconSize(QSize(Theme::scaled(16), Theme::scaled(16)));
    button->setAutoRaise(true);
    button->setToolTip(tooltip);
    button->setAccessibleName(tooltip);
    button->setEnabled(true);
    if (auto* layout = qobject_cast<QHBoxLayout*>(this->layout())) {
        layout->addWidget(button);
    }
    const int turns = objectName == QStringLiteral("acrRotateCcw") ? -1 : 1;
    connect(button, &QToolButton::clicked, this, [this, turns]() { emit rotateRequested(turns); });
    if (turns < 0) {
        rotateCcw_ = button;
    } else {
        rotateCw_ = button;
    }
}

void AcrToolbar::setActiveTool(AcrTool tool)
{
    if (!acrToolAvailable(tool)) {
        return;
    }
    active_ = tool;
    if (QToolButton* button = buttons_.value(int(tool), nullptr)) {
        button->setChecked(true);
    }
}

QToolButton* AcrToolbar::buttonForTest(AcrTool tool) const
{
    return buttons_.value(int(tool), nullptr);
}

QToolButton* AcrToolbar::rotateButtonForTest(int direction) const
{
    return direction < 0 ? rotateCcw_ : rotateCw_;
}

} // namespace pictura

#include "moc_acr_toolbar.cpp"
