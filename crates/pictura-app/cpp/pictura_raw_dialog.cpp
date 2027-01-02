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
#include "raw_workflow.h"
#include <QJsonDocument>
#include <QListWidget>
#include <QFileInfo>
#include <QDateTime>
#include "theme.h"

#include "api/document_bridge.h"
#include "api/filters_bridge.h"
#include "api/view_bridge.h"

#include <utility>

#include <QtCore/QList>
#include <QtCore/QMap>
#include <QtCore/QSize>
#include <QtCore/QStringList>
#include <QtGui/QMouseEvent>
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
    use_=use;
    origin_=view_;
    opening_=settings_;
    if(isRawDocument()) {
        auto prefs=rawPreferences();
        objectDefault_=prefs.value("PicturaRaw/object",false).toBool();
        workflow_=QJsonDocument::fromJson(prefs.value("PicturaRaw/workflow").toByteArray()).object();
        originalPath_=activePath_=rawInfo(view_).value("path");
        if(rawInfo(view_).value("saved")=="0") {
            const auto defaults=cameraDefaults();
            if(!rawDefault(rawInfo(view_)).isEmpty())opening_=settings_=defaults;
        }
    }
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
    if(isRawDocument())buildFilmstrip(outer);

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
    auto* settingsColumn = new SettingsColumn(this);
    auto* right = new QVBoxLayout(settingsColumn);
    right->setContentsMargins(0, 0, 0, 0);
    right->setSpacing(6);
    histogram_ = new AcrHistogram(this);
    histogram_->placeClippingButtons(preview_->shadowToggle(), preview_->highlightToggle());
    right->addWidget(histogram_);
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
    QList<Tab> tabDefs = {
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
    if(!isRawDocument())tabDefs.removeLast();
    for (const Tab& entry : tabDefs) {
        const int index = tabs_->addTab(entry.icon, QString());
        tabs_->setTabToolTip(index, entry.title);
    }
    connect(tabs_, &QTabBar::currentChanged, stack_, &QStackedWidget::setCurrentIndex);

    buildControlPanels();
    buildToolbar();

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
    auto* compare=new QToolButton(settingsColumn);
    compare->setObjectName("rawComparePanel");
    compare->setText(tr("Compare"));
    compare->setToolTip(tr("Toggle this panel between current settings and defaults"));
    connect(compare,&QToolButton::clicked,this,[this]{controlPanels_.at(tabs_->currentIndex())->toggleDefaults();});
    heading->addWidget(compare);
    heading->addWidget(defaults);
    auto* reset = new QToolButton(settingsColumn);
    reset->setObjectName(QStringLiteral("acrReset"));
    reset->setText(tr("Reset"));
    reset->setToolTip(tr("Restore all settings from when the dialog opened"));
    heading->addWidget(reset);
    right->addLayout(heading);
    const auto syncHeading = [this, caption, defaults,compare](int index) {
        compare->setVisible(index<9);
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
    connect(reset, &QToolButton::clicked, this, [this] {
        settings_ = opening_;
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
        updateOpenButton({});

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
        fillSettingsMenu(menu);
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
        workflowLink_=new QPushButton(this);
        workflowLink_->setObjectName("rawWorkflow");
        workflowLink_->setFlat(true);
        workflowLink_->setCursor(Qt::PointingHandCursor);
        connect(workflowLink_,&QPushButton::clicked,this,&PicturaRawDialog::configureWorkflow);
        updateWorkflowLabel(objectDefault_);
        right->addWidget(workflowLink_);
        saveRow->addWidget(saveStatus_, 1);
        right->addLayout(saveRow);
        auto* done = buttons->addButton(tr("Done"), QDialogButtonBox::ActionRole);
        done->setObjectName(QStringLiteral("rawDoneButton"));
        done->setEnabled(view_ != nullptr);
        connect(done, &QPushButton::clicked, this, [this] {
            copy_ = false;
            openAsObject_ = false;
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

    qApp->installEventFilter(this);
    if (isRawDocument())
        connect(preview_, &AcrPreviewPane::frameReady, this, &PicturaRawDialog::updatePreviewIcon);
    connect(preview_, &AcrPreviewPane::frameReady, histogram_, &AcrHistogram::setBins);
    connect(preview_, &AcrPreviewPane::frameReady, toneCurve_, &AcrToneCurvePanel::setPreviewBins);
    connect(preview_, &AcrPreviewPane::openingReady, this, [this](const QImage& image) {
        if (auto* basic = findChild<AcrBasicPanel*>()) basic->setSourceImage(image);
        if (auto* transform = findChild<AcrTransformPanel*>()) transform->setSourceImage(image);
    });

    if(isRawDocument())initializeRawSource();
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
    if(isRawDocument())stashCurrent();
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

void PicturaRawDialog::updateOpenButton(Qt::KeyboardModifiers modifiers)
{
    if(!openButton_)return;
    const bool object=objectDefault_!=modifiers.testFlag(Qt::ShiftModifier);
    if (workflowLink_)
        updateWorkflowLabel(object && !modifiers.testFlag(Qt::AltModifier));
    openButton_->setText(modifiers.testFlag(Qt::AltModifier)?tr("Open Copy"):object?tr("Open Object"):tr("Open Image"));
}

void PicturaRawDialog::accept()
{
    const auto mods=QGuiApplication::keyboardModifiers();
    copy_=openButton_ && mods.testFlag(Qt::AltModifier);
    openAsObject_=openButton_ && !copy_ && (objectDefault_!=mods.testFlag(Qt::ShiftModifier));
    if (openAsObject_ && !supportsOpenObject()) {
        openAsObject_ = false;
        saveStatus_->setText(tr("Open Object requires camera raw files at original size in 8-bit sRGB. "
                                "Turn off output sharpening and Enhance Details or use Open Image."));
        return;
    }
    QDialog::accept();
}

bool PicturaRawDialog::eventFilter(QObject* watched,QEvent* event)
{
    if (event->type() == QEvent::MouseButtonPress) {
        auto* widget = qobject_cast<QWidget*>(watched);
        if (widget && isAncestorOf(widget)
            && static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton)
            preview_->setInteractive(true);
    } else if ((event->type() == QEvent::MouseButtonRelease
                   && static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton)
               || (watched == this && event->type() == QEvent::WindowDeactivate)) {
        preview_->setInteractive(false);
    }
    if(openButton_) {
        if(event->type()==QEvent::WindowDeactivate&&watched==this)updateOpenButton({});
        else if(event->type()==QEvent::KeyPress||event->type()==QEvent::KeyRelease) {
            auto* key=static_cast<QKeyEvent*>(event);
            auto mods=key->modifiers();
            if(key->key()==Qt::Key_Shift||key->key()==Qt::Key_Alt){
                mods.setFlag(key->key()==Qt::Key_Shift?Qt::ShiftModifier:Qt::AltModifier,event->type()==QEvent::KeyPress);
                updateOpenButton(mods);
            }
        }
    }
    return QDialog::eventFilter(watched,event);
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
    restoreToolState();
    for (AcrPanel* panel : controlPanels_) {
        panel->clearToggleState();
        panel->reloadFromSettings();
    }
    render();
    preview_->sampleOriginalHue(toolbar_->activeTool() == AcrTool::TargetedAdjustment
        && tabs_->currentIndex() == 3 && settings_.boolValue(acr::GrayScale));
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

    toolOptions_->setDepthAvailable(info.value(QStringLiteral("depth_map")) == QStringLiteral("1"));
    const bool rendered = info.value("rendered") == "1";
    if (asShot_)
        findChild<AcrBasicPanel*>()->setAsShot(*asShot_, rendered);
    if (auto* lens = findChild<AcrLensPanel*>())
        lens->setCameraInfo(info.value("camera"), info.value("lens"), rendered);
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
    auto* basic=findChild<AcrBasicPanel*>();
    auto* hsl=findChild<AcrHslPanel*>();
    connect(basic,&AcrPanel::changed,hsl,&AcrPanel::reloadFromSettings);
    connect(hsl,&AcrPanel::changed,basic,&AcrPanel::reloadFromSettings);
    add(new AcrSplitToningPanel(&settings_, this));
    add(new AcrLensPanel(&settings_, this,asShot_.has_value()));
    add(new AcrTransformPanel(&settings_, this));
    connect(findChild<AcrLensPanel*>(),&AcrLensPanel::profileChanged,findChild<AcrTransformPanel*>(),&AcrTransformPanel::reanalyze);
    add(new AcrEffectsPanel(&settings_, this));
    add(new AcrCalibrationPanel(&settings_, this));
    add(new AcrPresetsPanel(&settings_, this));
    if(isRawDocument())add(new AcrSnapshotsPanel(&settings_, this));
}

void PicturaRawDialog::refresh()
{
    render();
}

void PicturaRawDialog::render()
{
    auto* split = findChild<AcrSplitToningPanel*>();
    const QString text = split ? split->previewText() : settings_.encode();
    if (!beforeCaptured_) {
        beforeCaptured_ = true;
        preview_->setOpeningSettings(text);
        histogram_->clear();
        toneCurve_->setPreviewBins({});
    }
    preview_->setSettingsText(text);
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
    saveSelection(run);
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
    if (!activePath_.isEmpty() && !activateSource(activePath_))
        return false;
    const QString status = runRawSettingsUpdate(this, view_, settings_.encode(), action);
    if (status == QStringLiteral("ok")) {
        switch (action) {
        case RawSettingsAction::Embed: saveStatus_->setText(tr("Camera Raw settings saved.")); break;
        case RawSettingsAction::Export: saveStatus_->setText(tr("Camera Raw settings exported.")); break;
        case RawSettingsAction::UpdatePreviews: saveStatus_->setText(tr("DNG previews updated.")); break;
        }
        if(entries_.contains(activePath_)){
            QFileInfo info(activePath_);
            entries_[activePath_].size=info.size();
            entries_[activePath_].modified=info.lastModified().toMSecsSinceEpoch();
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
