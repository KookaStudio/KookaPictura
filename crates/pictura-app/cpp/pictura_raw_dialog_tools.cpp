#include "pictura_raw_dialog.h"
#include "acr/acr_controls.h"
#include "acr/acr_histogram.h"
#include "acr/acr_preview_pane.h"
#include "acr/acr_tool_options.h"
#include "acr/acr_toolbar.h"
#include "icons.h"
#include <QAction>
#include <QApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QShortcut>
#include <QTabBar>
#include <QTabWidget>
#include <QToolButton>
#include <algorithm>
#include <cmath>

namespace pictura
{
void PicturaRawDialog::buildToolbar()
{
    resetToolComparison();
    connect(toolbar_, &AcrToolbar::toolChanged, this, [this]() {
        preview_->setActiveTool(toolbar_->activeTool());
        selectedCorrection_ = -1;
        toolOptions_->setSelected(false);
        toolOptions_->setActiveTool(toolbar_->activeTool());
        updatePins();
        preview_->setGestureRadius(toolOptions_->size());
        if (toolHint_) {
            toolHint_->setText(toolbar_->buttonForTest(toolbar_->activeTool())
                    ? toolbar_->buttonForTest(toolbar_->activeTool())->toolTip()
                    : QString());
        }
    });
    connect(toolOptions_, &AcrToolOptions::optionsChanged, this, [this]() {
        editCorrection();
        preview_->setGestureRadius(toolOptions_->size());
    });
    connect(toolbar_, &AcrToolbar::rotateRequested, this, [this](int turns) {
        toolState_.rotation = ((toolState_.rotation + turns) % 4 + 4) % 4;
        if (toolHint_) {
            toolHint_->setText(tr("Rotated %1°").arg(toolState_.rotation * 90));
        }
        commitToolState();
    });
    preview_->setActiveTool(toolbar_->activeTool());
    toolOptions_->setActiveTool(toolbar_->activeTool());

    connect(preview_, &AcrPreviewPane::comparisonRequested, this, [this](bool swap) {
        const auto previous = comparisonSettings_;
        comparisonSettings_ = settings_;
        render();
        preview_->setBeforeImage(preview_->image());
        if (swap) {
            settings_ = previous;
            syncPanels();
        }
    });
    connect(preview_, &AcrPreviewPane::picked, this,
        [this](int r, int g, int b) { histogram_->setPickerColor(r, g, b); });
    connect(preview_, &AcrPreviewPane::whiteBalancePicked, this,
        &PicturaRawDialog::applyWhiteBalanceSample);
    connect(preview_, &AcrPreviewPane::colorSamplerPicked, this,
        [this](int index, int r, int g, int b) {
            if (toolHint_) {
                toolHint_->setText(
                    tr("Sample %1: R: %2  G: %3  B: %4").arg(index + 1).arg(r).arg(g).arg(b));
            }
        });
    connect(preview_, &AcrPreviewPane::cropEdited, this, [this](QRectF crop) {
        toolState_.setCrop(crop.x(), crop.y(), crop.width(), crop.height());
        commitToolState();
    });
    connect(preview_, &AcrPreviewPane::cropPicked, this,
        [this](double x, double y, double width, double height) {
            if (width * height < 4e-4) {
                toolState_.clearCrop();
                if (toolHint_) {
                    toolHint_->setText(tr("Crop reset"));
                }
            } else {
                if (toolState_.hasCrop && preview_->previewEnabled()) {
                    x = toolState_.cropX + x * toolState_.cropWidth;
                    y = toolState_.cropY + y * toolState_.cropHeight;
                    width *= toolState_.cropWidth;
                    height *= toolState_.cropHeight;
                }
                toolState_.setCrop(x, y, width, height);
                if (toolHint_) {
                    toolHint_->setText(
                        tr("Crop %1% × %2%").arg(qRound(width * 100)).arg(qRound(height * 100)));
                }
            }
            commitToolState();
        });
    connect(preview_, &AcrPreviewPane::straightenPicked, this, [this](double angle) {
        if (!toolState_.hasCrop) {
            toolState_.setCrop(0.0, 0.0, 1.0, 1.0);
        }
        toolState_.cropAngle = angle;
        if (toolHint_) {
            toolHint_->setText(tr("Straighten %1°").arg(angle, 0, 'f', 1));
        }
        commitToolState();
    });
    connect(preview_, &AcrPreviewPane::spotPicked, this, [this](double x, double y, double radius) {
        AcrRawSpot spot;
        spot.x = x;
        spot.y = y;
        toolOptions_->store(spot);
        if (radius > 0)
            spot.radius = std::clamp(radius, 0.001, 0.5);
        spot.sourceX = std::clamp(x + (x < 0.5 ? 1 : -1) * spot.radius * 2.2, 0.0, 1.0);
        spot.sourceY = y;
        if (preview_->strokePoints().size() > 1)
            spot.path = preview_->strokePoints();
        toolState_.spots.append(spot);
        selectCorrection(toolState_.spots.size() - 1);
        if (toolHint_) {
            toolHint_->setText(tr("Spot removal %1").arg(toolState_.spots.size()));
        }
        commitToolState();
    });
    connect(preview_, &AcrPreviewPane::redEyePicked, this,
        [this](double x, double y, double width, double height) {
            AcrRawRedEye eye;
            eye.x = x;
            eye.y = y;
            eye.width = width;
            eye.height = height;
            eye.pupil = toolOptions_->pupil();
            eye.darken = toolOptions_->darken();
            toolOptions_->store(eye);
            toolState_.redEyes.append(eye);
            selectCorrection(toolState_.redEyes.size() - 1);
            if (toolHint_) {
                toolHint_->setText(tr("Red eye removal %1").arg(toolState_.redEyes.size()));
            }
            commitToolState();
        });
    connect(preview_, &AcrPreviewPane::brushStrokePicked, this,
        [this](const QList<QPointF>& points) { addCorrection(0, points); });
    connect(preview_, &AcrPreviewPane::graduatedPicked, this,
        [this](double x, double y, double u, double v) {
            // Stored legacy gradients ramp up toward their second point.
            if (std::hypot(u - x, v - y) >= 0.01)
                addCorrection(1, { { u, v }, { x, y } });
        });
    connect(preview_, &AcrPreviewPane::radialPicked, this,
        [this](double x, double y, double u, double v) {
            if (std::hypot(u - x, v - y) >= 0.01)
                addCorrection(2, { { x, y }, { u, v } });
        });
    connect(preview_, &AcrPreviewPane::targetedDragged, this, &PicturaRawDialog::applyTargetedDrag);

    connect(toolOptions_, &AcrToolOptions::newRequested, this, [this] { selectCorrection(-1); });
    connect(
        toolOptions_, &AcrToolOptions::deleteRequested, this, [this] { deleteCorrection(false); });
    connect(
        toolOptions_, &AcrToolOptions::clearRequested, this, [this] { deleteCorrection(true); });
    connect(toolOptions_, &AcrToolOptions::overlayChanged, preview_, &AcrPreviewPane::showPins);
    connect(toolOptions_, &AcrToolOptions::maskChanged, preview_, &AcrPreviewPane::showMask);
    connect(
        toolOptions_, &AcrToolOptions::visualizeChanged, preview_, &AcrPreviewPane::visualizeSpots);
    connect(toolOptions_, &AcrToolOptions::sampleRequested, preview_, &AcrPreviewPane::pickRange);
    connect(preview_, &AcrPreviewPane::rangePicked, toolOptions_, &AcrToolOptions::sampleColor);
    connect(preview_, &AcrPreviewPane::pinSelected, this, &PicturaRawDialog::selectCorrection);
    connect(preview_, &AcrPreviewPane::pinMoved, this, &PicturaRawDialog::moveCorrection);
    auto* lens = findChild<AcrLensPanel*>();
    auto* transform = findChild<AcrTransformPanel*>();
    connect(lens, &AcrLensPanel::fringeSampleRequested, preview_, &AcrPreviewPane::pickFringe);
    connect(preview_, &AcrPreviewPane::fringePicked, lens, &AcrLensPanel::sampleFringe);
    connect(transform, &AcrTransformPanel::guideRequested, preview_, &AcrPreviewPane::pickGuide);
    connect(preview_, &AcrPreviewPane::guidePicked, transform,
        [this, transform](QLineF) { transform->setGuides(preview_->guides()); });
    bindToolKeys();
    restoreToolState();
}

void PicturaRawDialog::restoreToolState()
{
    toolState_ = AcrToolState::decode(settings_.raw(acr::Tools));
    selectCorrection(-1);
}

void PicturaRawDialog::resetToolComparison()
{
    comparisonSettings_ = settings_;
    beforeCaptured_ = false;
}

void PicturaRawDialog::updatePins()
{
    preview_->setCorrections(toolState_, selectedCorrection_, toolOptions_->refining());
}

void PicturaRawDialog::selectCorrection(int index)
{
    selectedCorrection_ = index;
    toolOptions_->setSelected(index >= 0);
    if (index >= 0) {
        switch (toolbar_->activeTool()) {
        case AcrTool::SpotRemoval:
            toolOptions_->load(toolState_.spots.at(index));
            break;
        case AcrTool::RedEye:
            toolOptions_->load(toolState_.redEyes.at(index));
            break;
        default:
            toolOptions_->load(toolState_.locals.at(index));
            break;
        }
    }
    updatePins();
}

void PicturaRawDialog::addCorrection(int kind, QList<QPointF> points)
{
    if (points.isEmpty())
        return;
    AcrRawLocal local;
    toolOptions_->store(local);
    if (toolOptions_->pressureEnabled())
        local.flow *= preview_->pressure();
    if (kind == 0 && selectedCorrection_ >= 0 && selectedCorrection_ < toolState_.locals.size()) {
        auto& current = toolState_.locals[selectedCorrection_];
        current.strokes.append(AcrRawStroke { points,
            toolOptions_->erasing() || QApplication::keyboardModifiers().testFlag(Qt::AltModifier),
            local.radius, local.feather, local.flow, local.density, local.autoMask });
    } else {
        local.kind = kind;
        local.points = points;
        toolState_.locals.append(local);
        selectCorrection(toolState_.locals.size() - 1);
    }
    commitToolState();
}

void PicturaRawDialog::editCorrection()
{
    const int i = selectedCorrection_;
    if (i < 0) {
        updatePins();
        return;
    }
    switch (toolbar_->activeTool()) {
    case AcrTool::SpotRemoval:
        toolOptions_->store(toolState_.spots[i]);
        break;
    case AcrTool::RedEye:
        toolOptions_->store(toolState_.redEyes[i]);
        break;
    default: {
        auto& current = toolState_.locals[i];
        const auto base = current;
        toolOptions_->store(current);
        if (toolOptions_->refining()) {
            current.radius = base.radius;
            current.feather = base.feather;
            current.flow = base.flow;
            current.density = base.density;
            current.autoMask = base.autoMask;
        }
        break;
    }
    }
    commitToolState();
}

void PicturaRawDialog::deleteCorrection(bool all)
{
    if (!all && selectedCorrection_ < 0)
        return;
    const auto tool = toolbar_->activeTool();
    auto remove = [&](auto& list) {
        if (all)
            list.clear();
        else
            list.removeAt(selectedCorrection_);
    };
    if (tool == AcrTool::SpotRemoval)
        remove(toolState_.spots);
    else if (tool == AcrTool::RedEye)
        remove(toolState_.redEyes);
    else if (all) {
        const int kind = tool == AcrTool::AdjustmentBrush ? 0
            : tool == AcrTool::GraduatedFilter            ? 1
                                                          : 2;
        toolState_.locals.removeIf([kind](const auto& local) { return local.kind == kind; });
    } else
        remove(toolState_.locals);
    selectCorrection(-1);
    commitToolState();
}

void PicturaRawDialog::moveCorrection(int i, int handle, QPointF point)
{
    auto clamp = [](double n) { return std::clamp(n, 0.0, 1.0); };
    auto move = [&](QList<QPointF>& points, QPointF delta) {
        for (auto& p : points)
            p = QPointF(clamp(p.x() + delta.x()), clamp(p.y() + delta.y()));
    };
    // A keyboard delete or settings replacement can end a drag before release.
    if (i < 0 || i != selectedCorrection_)
        return;
    if (toolbar_->activeTool() == AcrTool::SpotRemoval) {
        auto& spot = toolState_.spots[i];
        if (handle) {
            spot.sourceX = clamp(point.x());
            spot.sourceY = clamp(point.y());
        } else {
            move(spot.path, point - QPointF(spot.x, spot.y));
            spot.x = point.x();
            spot.y = point.y();
        }
    } else if (toolbar_->activeTool() == AcrTool::RedEye) {
        auto& eye = toolState_.redEyes[i];
        if (handle) {
            eye.width = qMax(0.005, point.x() - eye.x);
            eye.height = qMax(0.005, point.y() - eye.y);
        } else {
            eye.x = std::clamp(point.x() - eye.width / 2, 0., 1. - eye.width);
            eye.y = std::clamp(point.y() - eye.height / 2, 0., 1. - eye.height);
        }
    } else {
        auto& edit = toolState_.locals[i];
        if (handle)
            edit.points.last() = point;
        else {
            const auto delta = point - edit.points.first();
            move(edit.points, delta);
            for (auto& stroke : edit.strokes)
                move(stroke.points, delta);
        }
    }
    commitToolState();
}

void PicturaRawDialog::bindToolKeys()
{
    auto key = [this](QKeySequence sequence, auto action) {
        new QShortcut(sequence, this, action, Qt::WindowShortcut);
    };
    const bool raw = asShot_.has_value();
    for (auto [tool, letter] : std::initializer_list<std::pair<AcrTool, Qt::Key>> {
             { AcrTool::Zoom, Qt::Key_Z }, { AcrTool::Hand, Qt::Key_H },
             { AcrTool::WhiteBalance, Qt::Key_I }, { AcrTool::ColorSampler, Qt::Key_S },
             { AcrTool::TargetedAdjustment, Qt::Key_T }, { AcrTool::Crop, Qt::Key_C },
             { AcrTool::Straighten, Qt::Key_A }, { AcrTool::SpotRemoval, Qt::Key_B },
             { AcrTool::RedEye, Qt::Key_E }, { AcrTool::AdjustmentBrush, Qt::Key_K },
             { AcrTool::GraduatedFilter, Qt::Key_G }, { AcrTool::RadialFilter, Qt::Key_J } }) {
        auto* button = toolbar_->buttonForTest(tool);
        if (!raw && (tool == AcrTool::Crop || tool == AcrTool::Straighten)) {
            button->hide();
            button->setEnabled(false);
            continue;
        }
        key(QKeySequence(letter), [button] { button->click(); });
        button->setToolTip(
            button->toolTip() + QStringLiteral(" (%1)").arg(QKeySequence(letter).toString()));
    }
    auto* target = toolbar_->buttonForTest(AcrTool::TargetedAdjustment);
    auto* menu = new QMenu(target);
    auto* gray = findChild<AcrHslPanel*>()->findChild<AcrCheck*>(QString::fromLatin1(acr::GrayScale));
    auto* mixes = findChild<QTabWidget*>(QStringLiteral("acrHslTabs"));
    auto syncHue = [this] {
        preview_->sampleOriginalHue(toolbar_->activeTool() == AcrTool::TargetedAdjustment
            && tabs_->currentIndex() == 3 && settings_.boolValue(acr::GrayScale));
    };
    connect(toolbar_, &AcrToolbar::toolChanged, this, syncHue);
    connect(tabs_, &QTabBar::currentChanged, this, syncHue);
    for (auto* check : findChildren<AcrCheck*>(QString::fromLatin1(acr::GrayScale)))
        connect(check, &AcrCheck::toggled, this, syncHue);
    menu->addAction(tr("Parametric Curve"), this, [this, target] {
        tabs_->setCurrentIndex(1);
        toneCurve_->findChild<QTabWidget*>()->setCurrentIndex(0);
        target->click();
    });
    const QStringList targets { tr("Hue"), tr("Saturation"), tr("Luminance"), tr("Grayscale Mix") };
    for (int i = 0; i < targets.size(); ++i) {
        menu->addAction(targets.at(i), this, [this, gray, mixes, target, i] {
            tabs_->setCurrentIndex(3);
            gray->setChecked(i == 3);
            if (i != 3)
                mixes->setCurrentIndex(i);
            target->click();
        });
    }
    target->setMenu(menu);
    auto action = [this](QString id, QString iconId, QString title, auto callback) {
        auto* button = new QToolButton(toolbar_);
        button->setObjectName(id);
        button->setAccessibleName(title);
        button->setToolTip(title);
        button->setIcon(pictura::icon(iconId));
        button->setAutoRaise(true);
        toolbar_->layout()->addWidget(button);
        connect(button, &QToolButton::clicked, this, callback);
        return button;
    };
    for (int dir : { -1, 1 }) {
        auto* rotate = toolbar_->rotateButtonForTest(dir);
        rotate->setVisible(raw);
        rotate->setEnabled(raw);
        if (raw) {
            key(QKeySequence(dir == 1 ? Qt::Key_R : Qt::Key_L), [rotate] { rotate->click(); });
            key(QKeySequence(Qt::CTRL | (dir == 1 ? Qt::Key_BracketRight : Qt::Key_BracketLeft)),
                [rotate] { rotate->click(); });
        }
    }
    if (raw) {
        action(QStringLiteral("acrFlipHorizontal"), QStringLiteral("image.flipHorizontal"),
            tr("Flip horizontally"), [this] {
                toolState_.flipX = !toolState_.flipX;
                commitToolState();
            });
        action(QStringLiteral("acrFlipVertical"), QStringLiteral("image.flipVertical"),
            tr("Flip vertically"), [this] {
                toolState_.flipY = !toolState_.flipY;
                commitToolState();
            });
        auto* crop = toolbar_->buttonForTest(AcrTool::Crop);
        auto* ratios = new QMenu(crop);
        ratios->addAction(tr("Free"), this, [this, crop] {
            preview_->setCropRatio(0);
            crop->click();
        });
        for (auto pair : { QSize(1, 1), QSize(4, 3), QSize(3, 2), QSize(16, 9), QSize(2, 3) })
            ratios->addAction(QStringLiteral("%1:%2").arg(pair.width()).arg(pair.height()), this,
                [this, pair, crop] {
                    preview_->setCropRatio(double(pair.width()) / pair.height());
                    crop->click();
                });
        auto* edit = ratios->addAction(tr("Edit current crop"), this, [this, crop] {
            crop->click();
            preview_->editCurrentCrop();
        });
        edit->setObjectName("acrEditCrop");
        connect(ratios, &QMenu::aboutToShow, this,
            [this, edit] { edit->setEnabled(toolState_.hasCrop); });
        auto* grid = ratios->addAction(tr("Show thirds"));
        grid->setCheckable(true);
        grid->setChecked(true);
        connect(grid, &QAction::toggled, preview_, &AcrPreviewPane::setCropGrid);
        ratios->addAction(tr("Clear crop"), this, [this, crop] {
            crop->click();
            toolState_.clearCrop();
            commitToolState();
        });
        crop->setMenu(ratios);
    }
    if (isRawDocument()) {
        auto* prefs = action(QStringLiteral("acrPreferences"), QStringLiteral("crop.cog"),
            tr("Raw preferences"), [this] { showRawPreferences(); });
        prefs->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_K));
    }
    auto* full = action(QStringLiteral("acrFullScreen"), QStringLiteral("view.screenMode.full"),
        tr("Full screen"), [this] {
            if (isFullScreen())
                showNormal();
            else
                showFullScreen();
        });
    key(QKeySequence(Qt::Key_F), [full] { full->click(); });
    key(QKeySequence(Qt::Key_U), [this] { preview_->shadowToggle()->click(); });
    key(QKeySequence(Qt::Key_O), [this] { preview_->highlightToggle()->click(); });
    key(QKeySequence(Qt::Key_N), [this] { selectCorrection(-1); });
    key(QKeySequence(Qt::Key_Delete), [this] { deleteCorrection(false); });
    key(QKeySequence(Qt::Key_BracketLeft), [this] { toolOptions_->stepSize(-1); });
    key(QKeySequence(Qt::Key_BracketRight), [this] { toolOptions_->stepSize(1); });
    key(QKeySequence(Qt::Key_M), [this] { toolOptions_->toggleAutoMask(); });
    key(QKeySequence(Qt::SHIFT | Qt::Key_Y), [this] { toolOptions_->toggleMask(); });
    key(QKeySequence(Qt::Key_V), [this] { toolOptions_->toggleOverlay(); });
    key(QKeySequence(Qt::Key_Slash), [this] { preview_->nextSource(); });
    key(QKeySequence(Qt::Key_Backslash), [this] {
        const int i = tabs_->currentIndex();
        if (i >= 0 && i < 9)
            controlPanels_.at(i)->toggleDefaults();
    });
}
void PicturaRawDialog::applyWhiteBalanceSample(int r, int g, int b)
{
    auto* temperature = findChild<AcrSlider*>(QString::fromLatin1(acr::Temp));
    auto* tint = findChild<AcrSlider*>(QString::fromLatin1(acr::Tint));
    if (!temperature || !tint || r < 0 || g < 0 || b < 0) {
        return;
    }
    const double redBlue = double(r + 1) / double(b + 1);
    const double greenCast = (double(g) - (double(r) + double(b)) / 2.0) / 255.0;
    if (qAbs(std::log2(redBlue)) < 0.01 && qAbs(greenCast) < 0.01) {
        return;
    }
    const double tempSpan = temperature->maximum() - temperature->minimum();
    const double tintSpan = tint->maximum() - tint->minimum();
    const double tempDelta = -qBound(-0.08, 0.2 * std::log2(redBlue), 0.08) * tempSpan;
    const double tintDelta = qBound(-0.15, 0.6 * greenCast, 0.15) * tintSpan;
    temperature->setValue(temperature->value() + tempDelta);
    emit temperature->valueChanged();
    tint->setValue(tint->value() + tintDelta);
    emit tint->valueChanged();
    if (auto* whiteBalance = findChild<AcrCombo*>(QString::fromLatin1(acr::WBal))) {
        whiteBalance->setValue(tr("Custom"));
        emit whiteBalance->valueChanged();
    }
    if (toolHint_) {
        toolHint_->setText(
            tr("White balance sampled from R: %1  G: %2  B: %3").arg(r).arg(g).arg(b));
    }
}

void PicturaRawDialog::commitToolState(bool)
{
    if (toolState_.isEmpty()) {
        settings_.remove(acr::Tools);
    } else {
        settings_.setRaw(acr::Tools, toolState_.encode().toUtf8());
    }
    updatePins();
    if (view_)
        refresh();
    if (toolOptions_) {
        preview_->setGestureRadius(toolOptions_->size());
    }
}

void PicturaRawDialog::nudgeInt(const QByteArray& key, double delta)
{
    auto* slider = findChild<AcrSlider*>(QString::fromLatin1(key));
    if (!slider) {
        return;
    }
    const double next
        = qBound(slider->minimum(), std::round(slider->value() + delta), slider->maximum());
    slider->setValue(next);
    emit slider->valueChanged();
}

void PicturaRawDialog::nudgeDouble(const QByteArray& key, double delta)
{
    auto* slider = findChild<AcrSlider*>(QString::fromLatin1(key));
    if (!slider) {
        return;
    }
    const double next = qBound(slider->minimum(), slider->value() + delta, slider->maximum());
    slider->setValue(next);
    emit slider->valueChanged();
}

void PicturaRawDialog::applyTargetedDrag(double dx, double dy, int r, int g, int b)
{
    if (qAbs(dx) > qAbs(dy))
        dy = -dx;
    const double delta = std::clamp(-dy * 0.6, -30.0, 30.0);
    const int tab = tabs_ ? tabs_->currentIndex() : 0;
    if (tab == 1) {
        const double luma = (0.299 * r + 0.587 * g + 0.114 * b) / 255.0;
        const QByteArray key = luma * 100.0 < settings_.intValue(acr::SplitShadow, 25)
            ? acr::ParamShadows
            : luma * 100.0 < settings_.intValue(acr::SplitMid, 50)       ? acr::ParamDarks
            : luma * 100.0 < settings_.intValue(acr::SplitHighlight, 75) ? acr::ParamLights
                                                                         : acr::ParamHighlights;
        nudgeInt(key, delta);
        if (toolHint_) {
            toolHint_->setText(
                tr("Targeted Adjustment: %1").arg(QString::fromLatin1(key.trimmed())));
        }
        return;
    }
    if (tab == 3) {
        const double max = qMax(1, qMax(r, qMax(g, b)));
        const double min = qMin(r, qMin(g, b));
        double hue = 0.0;
        if (max > min) {
            if (r == max) {
                hue = 60.0 * std::fmod((g - b) / (max - min), 6.0);
            } else if (g == max) {
                hue = 60.0 * ((b - r) / (max - min) + 2.0);
            } else {
                hue = 60.0 * ((r - g) / (max - min) + 4.0);
            }
        }
        if (hue < 0.0) {
            hue += 360.0;
        }
        static const double centers[8] = { 0.0, 30.0, 60.0, 120.0, 180.0, 240.0, 285.0, 320.0 };
        static const char codes[8] = { 'R', 'O', 'Y', 'G', 'A', 'B', 'P', 'M' };
        int best = 0;
        double bestDist = 1e9;
        for (int i = 0; i < 8; ++i) {
            double d = std::abs(hue - centers[i]);
            d = qMin(d, 360.0 - d);
            if (d < bestDist) {
                bestDist = d;
                best = i;
            }
        }
        QByteArray prefix("HA_");
        if (settings_.boolValue(acr::GrayScale, false)) {
            prefix = QByteArray("GM_");
        } else if (auto* hslTabs = findChild<QTabWidget*>(QStringLiteral("acrHslTabs"))) {
            const int index = hslTabs->currentIndex();
            prefix = index == 1 ? QByteArray("SA_")
                : index == 2    ? QByteArray("LA_")
                                : QByteArray("HA_");
        }
        QByteArray key = prefix;
        key.append(codes[best]);
        nudgeInt(key, delta);
        if (toolHint_) {
            toolHint_->setText(tr("Targeted Adjustment: %1").arg(QString::fromLatin1(key)));
        }
        return;
    }
    nudgeDouble(acr::Exposure, -dy * 0.02);
    if (toolHint_) {
        toolHint_->setText(tr("Targeted Adjustment: Exposure"));
    }
}

} // namespace pictura
