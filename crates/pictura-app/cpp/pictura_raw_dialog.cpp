#include "pictura_raw_dialog.h"

#include "acr/acr_controls.h"
#include "acr/acr_histogram.h"
#include "acr/acr_panel_icons.h"
#include "acr/acr_library_panels.h"
#include "acr/acr_panels.h"
#include "acr/acr_preview_pane.h"
#include "acr/acr_settings.h"
#include "acr/acr_tool_options.h"
#include "acr/acr_toolbar.h"
#include "api/layers_bridge.h"
#include "dialogs.h"
#include "document_command.h"
#include "icons.h"
#include "raw_save_options_dialog.h"
#include "theme.h"

#include "api/document_bridge.h"
#include "api/filters_bridge.h"
#include "api/view_bridge.h"

#include <utility>

#include <QtCore/QList>
#include <QtCore/QMap>
#include <QtCore/QSize>
#include <QtCore/QStringList>
#include <QtCore/QTimer>
#include <QtGui/QGuiApplication>
#include <QtGui/QKeyEvent>
#include <QtGui/QScreen>
#include <QtWidgets/QApplication>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QFrame>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QSizeGrip>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QTabBar>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QMenu>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace pictura {

namespace {

// About 320 px wide; the layout still widens it to its contents' minimum.
class SettingsColumn : public QWidget {
public:
    explicit SettingsColumn(QWidget* parent) : QWidget(parent)
    {
        setObjectName(QStringLiteral("acrSettingsColumn"));
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    }

    QSize sizeHint() const override
    {
        return QSize(Theme::scaled(320), QWidget::sizeHint().height());
    }
};

// A scroll area hides its contents' minimum width. This one reports it, so the
// column widens instead of clipping a panel (there is no horizontal bar).
class PanelScroll : public QScrollArea {
public:
    using QScrollArea::QScrollArea;

    QSize minimumSizeHint() const override
    {
        const QSize base = QScrollArea::minimumSizeHint();
        if (!widget()) {
            return base;
        }
        return base.expandedTo(QSize(
            widget()->minimumSizeHint().width() + verticalScrollBar()->sizeHint().width(), 0));
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        const bool handled = QScrollArea::eventFilter(watched, event);
        if (watched == widget() && event->type() == QEvent::LayoutRequest) {
            updateGeometry();
        }
        return handled;
    }
};

} // namespace

PicturaRawDialog::PicturaRawDialog(PictureView* view, const QString& path,
                                   const QString& initialSettings, QWidget* parent,
                                   const QString& documentName, const QString& layerName)
    : PicturaRawDialog(view, path, std::nullopt, initialSettings, parent,
                       documentName, layerName, RawOpenUse::OpenDocument)
{
}

PicturaRawDialog::PicturaRawDialog(PictureView* view, const AcrAsShot& asShot,
                                   const QString& initialSettings, QWidget* parent,
                                   const QString& documentName, const QString& layerName,
                                   RawOpenUse use)
    : PicturaRawDialog(view, QString(), asShot, initialSettings, parent, documentName, layerName, use)
{
}

PicturaRawDialog::PicturaRawDialog(PictureView* view, const QString& path,
                                   std::optional<AcrAsShot> asShot,
                                   const QString& initialSettings, QWidget* parent,
                                   const QString& documentName, const QString& layerName,
                                   RawOpenUse use)
    : QDialog(parent), view_(view), path_(path), documentName_(documentName), layerName_(layerName),
      settings_(AcrSettings::decode(initialSettings)), asShot_(asShot)
{
    setObjectName(QStringLiteral("picturaRawDialog"));
    if (layerName_.isEmpty() && view_ && view_->has_document()) {
        const QString anchor = layer_selection_anchor(*view_);
        if (!anchor.isEmpty()) {
            layerName_ = layer_name_for_path(*view_, anchor);
        }
        if (layerName_.isEmpty() && view_->layer_count() > 0) {
            layerName_ = view_->layer_name(0);
        }
    }

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(8, 8, 8, 4);
    root->setSpacing(4);

    opcodeWarning_ = new QLabel(this);
    opcodeWarning_->setObjectName(QStringLiteral("rawOpcodeWarning"));
    opcodeWarning_->setWordWrap(true);
    opcodeWarning_->setTextFormat(Qt::PlainText);
    opcodeWarning_->hide();
    root->addWidget(opcodeWarning_);

    auto* outer = new QHBoxLayout;
    outer->setSpacing(14);

    auto* left = new QVBoxLayout;
    left->setContentsMargins(0, 0, 0, 0);
    left->setSpacing(4);
    toolState_ = AcrToolState::decode(settings_.raw(acr::Tools));
    preview_ = new AcrPreviewPane(view, path, this);
    preview_->setRawSource(asShot.has_value());
    toolbar_ = new AcrToolbar(this);
    toolOptions_ = new AcrToolOptions(this);
    left->addWidget(toolbar_);
    left->addWidget(toolOptions_);
    left->addWidget(preview_, 1);
    outer->addLayout(left, 1);
    connect(toolbar_, &AcrToolbar::toolChanged, this, [this]() {
        preview_->setActiveTool(toolbar_->activeTool());
        toolOptions_->setActiveTool(toolbar_->activeTool());
        preview_->setGestureRadius(toolOptions_->size());
        if (toolHint_) {
            toolHint_->setText(toolbar_->buttonForTest(toolbar_->activeTool())
                                   ? toolbar_->buttonForTest(toolbar_->activeTool())->toolTip()
                                   : QString());
        }
    });
    connect(toolOptions_, &AcrToolOptions::optionsChanged, this, [this]() {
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

    auto* settingsColumn = new SettingsColumn(this);
    auto* right = new QVBoxLayout(settingsColumn);
    right->setContentsMargins(0, 0, 0, 0);
    right->setSpacing(6);
    histogram_ = new AcrHistogram(this);
    histogram_->placeClippingButtons(preview_->shadowToggle(), preview_->highlightToggle());
    right->addWidget(histogram_);
    connect(preview_, &AcrPreviewPane::comparisonRequested, this,
            [this, before = settings_](bool swap) mutable {
                const auto previous = before;
                before = settings_;
                render();
                preview_->setBeforeImage(preview_->image());
                if (swap) {
                    settings_ = previous;
                    syncPanels();
                }
            });
    connect(preview_, &AcrPreviewPane::picked, this, [this](int r, int g, int b) {
        histogram_->setPickerColor(r, g, b);
    });
    connect(preview_, &AcrPreviewPane::whiteBalancePicked, this,
            &PicturaRawDialog::applyWhiteBalanceSample);
    connect(preview_, &AcrPreviewPane::colorSamplerPicked, this,
            [this](int index, int r, int g, int b) {
                if (toolHint_) {
                    toolHint_->setText(tr("Sample %1: R: %2  G: %3  B: %4")
                                           .arg(index + 1)
                                           .arg(r)
                                           .arg(g)
                                           .arg(b));
                }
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
                        toolHint_->setText(tr("Crop %1% × %2%").arg(qRound(width * 100)).arg(qRound(height * 100)));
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
    connect(preview_, &AcrPreviewPane::spotPicked, this,
            [this](double x, double y, double radius) {
                AcrRawSpot spot;
                spot.x = x;
                spot.y = y;
                spot.radius = radius > 0.0 ? std::clamp(radius, 0.001, 0.5)
                                           : std::clamp(toolOptions_->size(), 0.001, 0.5);
                toolState_.spots.append(spot);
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
                toolState_.redEyes.append(eye);
                if (toolHint_) {
                    toolHint_->setText(tr("Red eye removal %1").arg(toolState_.redEyes.size()));
                }
                commitToolState();
            });
    connect(preview_, &AcrPreviewPane::brushStrokePicked, this,
            [this](const QList<QPointF>& points) {
                AcrRawLocal local;
                local.kind = 0;
                local.points = points;
                local.radius = toolOptions_->size();
                local.feather = toolOptions_->feather();
                local.effects = toolOptions_->localEffects();
                toolState_.locals.append(local);
                if (toolHint_) {
                    toolHint_->setText(tr("Adjustment Brush stroke %1").arg(toolState_.locals.size()));
                }
                commitToolState();
            });
    connect(preview_, &AcrPreviewPane::graduatedPicked, this,
            [this](double x0, double y0, double x1, double y1) {
                if (std::hypot(x1 - x0, y1 - y0) < 0.01) {
                    return;
                }
                AcrRawLocal local;
                local.kind = 1;
                local.points = {QPointF(x0, y0), QPointF(x1, y1)};
                local.feather = toolOptions_->feather();
                local.effects = toolOptions_->localEffects();
                toolState_.locals.append(local);
                if (toolHint_) {
                    toolHint_->setText(tr("Graduated Filter %1").arg(toolState_.locals.size()));
                }
                commitToolState();
            });
    connect(preview_, &AcrPreviewPane::radialPicked, this,
            [this](double cx, double cy, double ex, double ey) {
                if (std::hypot(ex - cx, ey - cy) < 0.01) {
                    return;
                }
                AcrRawLocal local;
                local.kind = 2;
                local.points = {QPointF(cx, cy), QPointF(ex, ey)};
                local.feather = toolOptions_->feather();
                local.effects = toolOptions_->localEffects();
                toolState_.locals.append(local);
                if (toolHint_) {
                    toolHint_->setText(tr("Radial Filter %1").arg(toolState_.locals.size()));
                }
                commitToolState();
            });
    connect(preview_, &AcrPreviewPane::targetedDragged, this,
            &PicturaRawDialog::applyTargetedDrag);

    tabs_ = new QTabBar(this);
    tabs_->setObjectName(QStringLiteral("acrTabBar"));
    tabs_->setDrawBase(false);
    tabs_->setExpanding(false);
    tabs_->setUsesScrollButtons(false);
    tabs_->setIconSize(QSize(Theme::scaled(16), Theme::scaled(16)));
    stack_ = new QStackedWidget(this);
    stack_->setObjectName(QStringLiteral("acrPanelStack"));

    struct Tab {
        QString title;
        QIcon icon;
    };
    const QList<Tab> tabDefs = {
        {tr("Basic"), rawGlyph(RawGlyph::Aperture)},
        {tr("Tone Curve"), rawGlyph(RawGlyph::Curve)},
        {tr("Detail"), rawGlyph(RawGlyph::Peaks)},
        {tr("HSL / Grayscale"), rawGlyph(RawGlyph::Channels)},
        {tr("Split Toning"), rawGlyph(RawGlyph::Tones)},
        {tr("Lens Corrections"), rawGlyph(RawGlyph::Lens)},
        {tr("Transform"), pictura::icon(QStringLiteral("tool.perspectivecrop"))},
        {tr("Effects"), pictura::icon(QStringLiteral("layers.fx"))},
        {tr("Camera Calibration"), rawGlyph(RawGlyph::Camera)},
        {tr("Presets"), rawGlyph(RawGlyph::Presets)},
        {tr("Snapshots"), pictura::icon(QStringLiteral("history.snapshot"))},
    };
    for (const Tab& entry : tabDefs) {
        const int index = tabs_->addTab(entry.icon, QString());
        tabs_->setTabToolTip(index, entry.title);
    }
    connect(tabs_, &QTabBar::currentChanged, stack_, &QStackedWidget::setCurrentIndex);

    buildControlPanels();

    right->addWidget(tabs_);
    auto* heading = new QHBoxLayout;
    heading->setContentsMargins(12, 0, 8, 0);
    auto* caption = acrSection({}, settingsColumn);
    caption->setObjectName(QStringLiteral("acrPanelTitle"));
    caption->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    heading->addWidget(caption, 1);
    auto* defaults = new QToolButton(settingsColumn);
    defaults->setObjectName(QStringLiteral("acrPanelDefault"));
    defaults->setText(tr("Default"));
    defaults->setToolTip(tr("Restore defaults for this panel"));
    heading->addWidget(defaults);
    auto* reset = new QToolButton(settingsColumn);
    reset->setObjectName(QStringLiteral("acrReset"));
    reset->setText(tr("Reset"));
    reset->setToolTip(tr("Restore all settings from when the dialog opened"));
    heading->addWidget(reset);
    right->addLayout(heading);
    const auto syncHeading = [this, caption, defaults](int index) {
        caption->setText(tabs_->tabToolTip(index));
        auto* panel = controlPanels_.at(index);
        // Basic and HSL already have centred links within the panel.
        defaults->setVisible(!qobject_cast<AcrBasicPanel*>(panel)
                             && !qobject_cast<AcrHslPanel*>(panel)
                             && !qobject_cast<AcrPresetsPanel*>(panel)
                             && !qobject_cast<AcrSnapshotsPanel*>(panel));
    };
    connect(tabs_, &QTabBar::currentChanged, this, syncHeading);
    syncHeading(tabs_->currentIndex());
    connect(defaults, &QToolButton::clicked, this, [this] {
        controlPanels_.at(tabs_->currentIndex())->restoreDefaults();
    });
    connect(reset, &QToolButton::clicked, this, [this, opening = settings_] {
        settings_ = opening;
        syncPanels();
    });

    auto* panelScroll = new PanelScroll(this);
    panelScroll->setObjectName(QStringLiteral("acrPanelScroll"));
    panelScroll->setWidgetResizable(true);
    panelScroll->setFrameShape(QFrame::NoFrame);
    panelScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    panelScroll->setWidget(stack_);
    right->addWidget(panelScroll, 1);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &PicturaRawDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &PicturaRawDialog::reject);
    if (asShot && use == RawOpenUse::OpenDocument) {
        openButton_ = buttons->button(QDialogButtonBox::Ok);
        openLabel_ = openButton_->text();
        qApp->installEventFilter(this);
        auto* saveImage = new QPushButton(tr("Save Image…"), this);
        saveImage->setObjectName(QStringLiteral("rawSaveImageButton"));
        saveImage->setEnabled(view_ != nullptr);
        connect(saveImage, &QPushButton::clicked, this, &PicturaRawDialog::saveImage);
        saveStatus_ = new QLabel(this);
        saveStatus_->setObjectName(QStringLiteral("rawSaveStatus"));
        saveStatus_->setWordWrap(true);
        auto* settingsMenu = new QToolButton(this);
        settingsMenu->setObjectName(QStringLiteral("rawCameraSettingsMenu"));
        settingsMenu->setText(tr("Camera Raw Settings"));
        settingsMenu->setPopupMode(QToolButton::InstantPopup);
        auto* menu = new QMenu(settingsMenu);
        auto* exportSetting = menu->addAction(tr("Export Settings To XMP"));
        exportSetting->setObjectName(QStringLiteral("rawExportSettingsToXmp"));
        auto* previews = menu->addAction(tr("Update DNG Previews"));
        previews->setObjectName(QStringLiteral("rawUpdateDngPreviews"));
        auto refreshAvailability = [this, exportSetting, previews] {
            exportSetting->setEnabled(view_ && raw_can_export_settings(*view_));
            previews->setEnabled(view_ && raw_source_is_dng(*view_));
        };
        refreshAvailability();
        connect(menu, &QMenu::aboutToShow, this, refreshAvailability);
        connect(exportSetting, &QAction::triggered, this, [this] {
            updateSettingsFile(RawSettingsAction::Export);
        });
        connect(previews, &QAction::triggered, this, [this] {
            updateSettingsFile(RawSettingsAction::UpdatePreviews);
        });
        settingsMenu->setMenu(menu);
        auto* saveRow = new QHBoxLayout;
        saveRow->addWidget(saveImage);
        saveRow->addWidget(settingsMenu);
        saveRow->addWidget(saveStatus_, 1);
        right->addLayout(saveRow);
        auto* done = buttons->addButton(tr("Done"), QDialogButtonBox::ActionRole);
        done->setObjectName(QStringLiteral("rawDoneButton"));
        done->setEnabled(view_ != nullptr);
        connect(done, &QPushButton::clicked, this, [this] {
            saveOnly_ = true;
            reject();
        });
    }
    right->addWidget(buttons);

    outer->addWidget(settingsColumn);
    root->addLayout(outer, 1);

    auto* status = new QHBoxLayout;
    status->setContentsMargins(0, 0, 0, 0);
    status->setSpacing(8);
    photoName_ = new QLabel(this);
    photoName_->setObjectName(QStringLiteral("rawPhotoName"));
    photoName_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    photoInfo_ = new QLabel(this);
    photoInfo_->setObjectName(QStringLiteral("rawPhotoInfo"));
    photoInfo_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    photoInfo_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    toolHint_ = new QLabel(this);
    toolHint_->setObjectName(QStringLiteral("rawToolHint"));
    toolHint_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    status->addWidget(photoName_);
    status->addWidget(toolHint_);
    status->addStretch(1);
    status->addWidget(photoInfo_);
    auto* grip = new QSizeGrip(this);
    grip->setObjectName(QStringLiteral("rawSizeGrip"));
    status->addWidget(grip);
    root->addLayout(status);

    refreshTimer_ = new QTimer(this);
    refreshTimer_->setSingleShot(true);
    refreshTimer_->setInterval(30);
    connect(refreshTimer_, &QTimer::timeout, this, [this] {
        if (renderPending_) {
            renderPending_ = false;
            render();
            refreshTimer_->start();
        }
    });

    updatePhotoInfo();
    if (documentName_.isEmpty() && photoName_) {
        documentName_ = photoName_->text();
    }
    if (documentName_.isEmpty()) {
        documentName_ = tr("Untitled");
    }
    updateWindowTitle();
    applyInitialGeometry();
    render();
}

QSize PicturaRawDialog::initialSizeFor(const QSize& hostSize, const QRect& available)
{
    const int availW = qMax(320, available.width());
    const int availH = qMax(240, available.height());
    const int refH = hostSize.height() > 0 ? hostSize.height() : qRound(availH * 0.9);
    const int refW = hostSize.width() > 0 ? hostSize.width() : qRound(availW * 0.9);
    const int maxH = qMax(240, availH - 32);
    const int maxW = qMax(320, availW - 32);
    const int targetH = qBound(qMin(360, maxH), qRound(refH * 0.9), maxH);
    const int proportionalW = qRound(targetH * 1.35);
    const int targetW = qBound(qMin(640, maxW), qMin(proportionalW, qRound(refW * 0.9)), maxW);
    return QSize(targetW, targetH);
}

void PicturaRawDialog::accept()
{
    openAsObject_ = openButton_ && QGuiApplication::keyboardModifiers().testFlag(Qt::ShiftModifier);
    QDialog::accept();
}

bool PicturaRawDialog::eventFilter(QObject* watched, QEvent* event)
{
    const auto type = event->type();
    if (openButton_) {
        if (type == QEvent::WindowDeactivate && watched == this) {
            openButton_->setText(openLabel_);
        } else if ((type == QEvent::KeyPress || type == QEvent::KeyRelease)
                   && static_cast<QKeyEvent*>(event)->key() == Qt::Key_Shift) {
            openButton_->setText(type == QEvent::KeyPress ? tr("Open Object") : openLabel_);
        }
    }
    return QDialog::eventFilter(watched, event);
}

void PicturaRawDialog::applyInitialGeometry()
{
    QWidget* host = parentWidget() ? parentWidget()->window() : nullptr;
    QScreen* screen = host && host->screen() ? host->screen() : QGuiApplication::primaryScreen();
    const QRect available = screen ? screen->availableGeometry() : QRect(0, 0, 1280, 800);
    const QSize hostSize = host ? host->size() : QSize();
    const QSize size = initialSizeFor(hostSize, available);
    const QRect anchor = host && host->width() > 0 && host->height() > 0 ? host->geometry()
                                                                       : available;
    int x = anchor.center().x() - size.width() / 2;
    int y = anchor.center().y() - size.height() / 2;
    x = qBound(available.left(), x,
               qMax(available.left(), available.right() - size.width() + 1));
    y = qBound(available.top(), y,
               qMax(available.top(), available.bottom() - size.height() + 1));
    resize(size);
    move(x, y);
}

void PicturaRawDialog::updateWindowTitle()
{
    const QString file = documentName_.trimmed();
    const QString layer = layerName_.trimmed();
    QString title;
    if (!file.isEmpty() && !layer.isEmpty()) {
        title = QStringLiteral("%1 - %2").arg(file, layer);
    } else {
        title = file.isEmpty() ? layer : file;
    }
    if (title.isEmpty()) {
        title = tr("Pictura Raw");
    }
    setWindowTitle(title);
}

void PicturaRawDialog::syncPanels()
{
    toolState_ = AcrToolState::decode(settings_.raw(acr::Tools));
    for (AcrPanel* panel : controlPanels_) {
        panel->reloadFromSettings();
    }
    render();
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
    const double tempDelta = -qBound(-0.08, 0.08, 0.2 * std::log2(redBlue)) * tempSpan;
    const double tintDelta = qBound(-0.15, 0.15, 0.6 * greenCast) * tintSpan;
    temperature->setValue(temperature->value() + tempDelta);
    emit temperature->valueChanged();
    tint->setValue(tint->value() + tintDelta);
    emit tint->valueChanged();
    if (auto* whiteBalance = findChild<AcrCombo*>(QString::fromLatin1(acr::WBal))) {
        whiteBalance->setValue(tr("Custom"));
        emit whiteBalance->valueChanged();
    }
    if (toolHint_) {
        toolHint_->setText(tr("White balance sampled from R: %1  G: %2  B: %3")
                               .arg(r)
                               .arg(g)
                               .arg(b));
    }
}

void PicturaRawDialog::commitToolState(bool)
{
    if (toolState_.isEmpty()) {
        settings_.remove(acr::Tools);
    } else {
        settings_.setRaw(acr::Tools, toolState_.encode().toUtf8());
    }
    render();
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
    const double next =
        qBound(slider->minimum(), std::round(slider->value() + delta), slider->maximum());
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
    Q_UNUSED(dx);
    const double delta = std::clamp(-dy * 0.6, -30.0, 30.0);
    const int tab = tabs_ ? tabs_->currentIndex() : 0;
    if (tab == 1) {
        const double luma = (0.299 * r + 0.587 * g + 0.114 * b) / 255.0;
        const QByteArray key = luma < 0.25   ? acr::ParamShadows
            : luma < 0.5                     ? acr::ParamDarks
            : luma < 0.75                    ? acr::ParamLights
                                             : acr::ParamHighlights;
        nudgeInt(key, delta);
        if (toolHint_) {
            toolHint_->setText(tr("Targeted Adjustment: %1").arg(QString::fromLatin1(key.trimmed())));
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
        static const double centers[8] = {0.0, 30.0, 60.0, 120.0, 180.0, 240.0, 285.0, 320.0};
        static const char codes[8] = {'R', 'O', 'Y', 'G', 'A', 'B', 'P', 'M'};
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
            prefix = index == 1 ? QByteArray("SA_") : index == 2 ? QByteArray("LA_") : QByteArray("HA_");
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

void PicturaRawDialog::updatePhotoInfo()
{
    QMap<QString, QString> info;
    if (view_) {
        const QStringList rows = pictura::photo_info(*view_);
        for (const QString& row : rows) {
            const int tab = row.indexOf(QLatin1Char('\t'));
            if (tab > 0) {
                info.insert(row.left(tab), row.mid(tab + 1));
            }
        }
    }

    const auto append = [](QString& text, const QString& value) {
        if (value.isEmpty()) {
            return;
        }
        if (!text.isEmpty()) {
            text += QStringLiteral("  ");
        }
        text += value;
    };
    QString top;
    QString bottom;
    append(top, info.value(QStringLiteral("f_number")));
    append(top, info.value(QStringLiteral("exposure")));
    append(bottom, info.value(QStringLiteral("iso")));
    append(bottom, info.value(QStringLiteral("focal_length")));
    histogram_->setExposureInfo(top, bottom);

    if (photoName_) {
        photoName_->setText(info.value(QStringLiteral("name")));
    }
    const QString skipped = info.value(QStringLiteral("skipped_opcodes"));
    opcodeWarning_->setText(skipped.isEmpty()
                                ? QString()
                                : tr("This DNG asks for corrections Pictura cannot apply yet: %1. "
                                     "The image may differ from Camera Raw's.")
                                      .arg(skipped));
    opcodeWarning_->setVisible(!skipped.isEmpty());
    if (!photoInfo_) {
        return;
    }
    QStringList parts;
    const QString profile = info.value(QStringLiteral("profile"));
    if (!profile.isEmpty()) {
        parts.append(profile);
    }
    const QString depth = info.value(QStringLiteral("depth"));
    if (!depth.isEmpty()) {
        parts.append(tr("%1 bits").arg(depth));
    }
    const int width = info.value(QStringLiteral("width")).toInt();
    const int height = info.value(QStringLiteral("height")).toInt();
    if (width > 0 && height > 0) {
        const double megapixels = double(width) * double(height) / 1e6;
        parts.append(tr("%1 by %2 (%3MP)").arg(width).arg(height).arg(megapixels, 0, 'f', 1));
    }
    const QString ppi = info.value(QStringLiteral("ppi"));
    if (!ppi.isEmpty()) {
        parts.append(ppi);
    }
    const qint64 bytes = info.value(QStringLiteral("file_size")).toLongLong();
    if (bytes > 0) {
        parts.append(tr("%1 MB").arg(double(bytes) / (1024.0 * 1024.0), 0, 'f', 1));
    }
    photoInfo_->setText(parts.join(QStringLiteral("; ")));
}

void PicturaRawDialog::buildControlPanels()
{
    const auto add = [this](AcrPanel* panel) {
        if (auto* layout = panel->layout()) {
            layout->setContentsMargins(12, 2, 8, 2);
            layout->setSpacing(Theme::scaled(5));
        }
        stack_->insertWidget(controlPanels_.size(), panel);
        connect(panel, &AcrPanel::changed, this, &PicturaRawDialog::refresh);
        connect(panel, &AcrPanel::settingsReplaced, this, &PicturaRawDialog::syncPanels);
        controlPanels_.append(panel);
    };
    add(new AcrBasicPanel(&settings_, this, asShot_));
    auto* toneCurve = new AcrToneCurvePanel(&settings_, this);
    toneCurve_ = toneCurve;
    add(toneCurve);
    add(new AcrDetailPanel(&settings_, this));
    add(new AcrHslPanel(&settings_, this));
    add(new AcrSplitToningPanel(&settings_, this));
    add(new AcrLensPanel(&settings_, this));
    add(new AcrTransformPanel(&settings_, this));
    add(new AcrEffectsPanel(&settings_, this));
    add(new AcrCalibrationPanel(&settings_, this));
    add(new AcrPresetsPanel(&settings_, this));
    add(new AcrSnapshotsPanel(&settings_, this));
}

void PicturaRawDialog::refresh()
{
    // Throttle: render at once when idle, then at most every 30 ms, with a
    // trailing render so the last value of a drag is not dropped.
    if (!refreshTimer_) {
        render();
        return;
    }
    if (refreshTimer_->isActive()) {
        renderPending_ = true;
        return;
    }
    render();
    refreshTimer_->start();
}

void PicturaRawDialog::render()
{
    const QString text = settings_.encode();
    preview_->setSettingsText(text);
    if (!beforeCaptured_ && !preview_->image().isNull()) {
        beforeCaptured_ = true;
        preview_->setBeforeImage(preview_->image());
    }
    histogram_->setImage(preview_->image());
    if (toneCurve_) {
        toneCurve_->setPreviewImage(preview_->image());
    }
}

void PicturaRawDialog::saveImage()
{
    const auto run = runner_ ? runner_ : [this](QDialog& dialog) {
        if (auto* box = qobject_cast<QMessageBox*>(&dialog)) {
            box->exec();
            return true;
        }
        return runDialog(dialog, this) == QDialog::Accepted;
    };
    const QString message = runRawSaveImage(this, view_, settings_.encode(), run);
    saveStatus_->setText(message);
}

bool PicturaRawDialog::takeSaveOnlyRequest()
{
    return std::exchange(saveOnly_, false);
}

bool PicturaRawDialog::embedSettings()
{
    return updateSettingsFile(RawSettingsAction::Embed);
}

bool PicturaRawDialog::updateSettingsFile(RawSettingsAction action)
{
    if (!view_ || !saveStatus_) {
        return false;
    }
    const QString status = runRawSettingsUpdate(this, view_, settings_.encode(), action);
    if (status == QStringLiteral("ok")) {
        switch (action) {
        case RawSettingsAction::Embed: saveStatus_->setText(tr("Camera Raw settings saved.")); break;
        case RawSettingsAction::Export: saveStatus_->setText(tr("Camera Raw settings exported.")); break;
        case RawSettingsAction::UpdatePreviews: saveStatus_->setText(tr("DNG previews updated.")); break;
        }
        updatePhotoInfo();
        return true;
    }
    if (status == QStringLiteral("cancelled")) {
        saveStatus_->setText(tr("Camera Raw update cancelled."));
    } else {
        saveStatus_->setText(tr("Camera Raw update failed: %1").arg(status.mid(6)));
    }
    return false;
}

QString PicturaRawDialog::settingsText() const
{
    return settings_.encode();
}

bool PicturaRawDialog::get(QWidget* parent, PictureView* view, const QString& path,
                           const QString& initialSettings, QString* out,
                           const QString& documentName, const QString& layerName)
{
    PicturaRawDialog dialog(view, path, initialSettings, parent, documentName, layerName);
    if (runDialog(dialog, parent) != QDialog::Accepted) {
        return false;
    }
    *out = dialog.settingsText();
    return true;
}

bool applyPicturaRaw(QWidget* parent, PictureView& view, const QString& path,
                     const QString& settings)
{
    return runSourceCommand(parent, view, PicturaRawDialog::tr("Pictura Raw"),
                            [&](PictureView& target) {
                                return start_pictura_raw_job(target, path, settings);
                            });
}

bool removeSmartFilters(QWidget* parent, PictureView& view, const QString& path, int index)
{
    if (!layer_smart_filter_develops_raw(view, path, index)) {
        return index < 0 ? clear_layer_smart_filters(view, path)
                         : delete_layer_smart_filter(view, path, index);
    }
    return runSourceCommand(parent, view,
                            index < 0 ? PicturaRawDialog::tr("Clear Smart Filters")
                                      : PicturaRawDialog::tr("Delete Smart Filter"),
                            [&](PictureView& target) {
                                return start_smart_filter_removal(target, path, index);
                            });
}

} // namespace pictura

#include "moc_pictura_raw_dialog.cpp"
