#include "acr_preview_pane.h"

#include "acr_controls.h"
#include "acr_settings.h"
#include "api/document_bridge.h"
#include "api/view_bridge.h"

#include "theme.h"
#include "icons.h"
#include "dialogs.h"
#include "panels/numeric_field.h"
#include <QtGui/QShortcut>
#include <QtGui/QKeyEvent>
#include "accessibility.h"

#include <QtCore/QRect>
#include <QtCore/QSize>
#include <QtCore/QSignalBlocker>
#include <QtCore/QRectF>

#include <QtCore/QTimer>
#include <QtGui/QColor>
#include <QtGui/QFont>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QPen>
#include <QtGui/QWheelEvent>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMenu>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>

#include <cmath>

namespace pictura
{

namespace
{
    const int kBottomRowHeight = 28;
    const int kPreviewEdge = 512;
    const double kZoomSteps[]
        = { 0.01, 0.03125, 0.0625, 0.125, 0.25, 0.333, 0.5, 0.667, 1.0, 2.0, 4.0, 8.0, 16.0, 32.0 };
    constexpr int kRawZoomStepCount = sizeof(kZoomSteps) / sizeof(kZoomSteps[0]);
    constexpr int kDetailCropEdge = 2048;
    constexpr int kPollMs = 8;

    QPointF clampPan(const QPointF& pan, QSize scaled, QSize area)
    {
        const double maxX = qMax(0.0, (scaled.width() - area.width()) / 2.0);
        const double maxY = qMax(0.0, (scaled.height() - area.height()) / 2.0);
        return { qBound(-maxX, pan.x(), maxX), qBound(-maxY, pan.y(), maxY) };
    }

} // namespace

struct AcrPreviewPane::RawDetail {
    RawDetail(PictureView& view, const QString& path, bool raw)
        : source(raw_preview_detail_new(view, path, raw))
    {
    }
    ~RawDetail() { raw_preview_cancel(*source); }

    void cancelDetail()
    {
        if (pending || requestedLevel < 0)
            return;
        poll.stop();
        raw_preview_cancel(*source);
        requestedLevel = -1;
        levelSize = { };
        tiles.clear();
    }
    struct Tile {
        QRectF target;
        QImage image;
        QImage display;
    };

    ::rust::Box<RawPreviewDetail> source;
    QString currentSettings;
    QSize currentSize;
    QImage display;
    quint64 generation = 0;
    int edge = 0;
    int flags = 0;
    bool pending = false;
    QTimer poll;
    int requestedLevel = -1;
    QSize levelSize;
    QList<Tile> tiles;
    QRect cachedTarget;
    QRect cachedArea;
    int cachedLevel = -1;
};

AcrPreviewPane::AcrPreviewPane(PictureView* view, const QString& path, QWidget* parent)
    : QWidget(parent)
    , view_(view)
    , path_(path)
{
    frameTimer_ = new QTimer(this);
    frameTimer_->setInterval(kPollMs);
    connect(frameTimer_, &QTimer::timeout, this, &AcrPreviewPane::pollFrames);
    setMinimumSize(240, 200);
    setFocusPolicy(Qt::StrongFocus);
    setAccessibleName(tr("Camera Raw preview"));
    setAccessibleDescription(
        tr("Use arrows to position the pointer and Space to start or finish a gesture."));
    setMouseTracking(true);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    initializeSamples();
    layout->addWidget(samplesBar_);
    layout->addStretch(1);

    auto* row = new QHBoxLayout;
    row->setContentsMargins(4, 0, 4, 0);

    const auto button = [this, row](const QString& name, const QString& id, const QString& tip) {
        auto* control = new QToolButton(this);
        control->setObjectName(name);
        control->setIcon(pictura::icon(id));
        control->setIconSize(QSize(Theme::scaled(16), Theme::scaled(16)));
        control->setAutoRaise(true);
        control->setToolTip(tip);
        control->setAccessibleName(tip);
        row->addWidget(control, 0, Qt::AlignBottom);
        return control;
    };
    zoomOut_ = button(QStringLiteral("acrZoomOut"), QStringLiteral("view.zoomOut"), tr("Zoom out"));
    zoomIn_ = button(QStringLiteral("acrZoomIn"), QStringLiteral("view.zoomIn"), tr("Zoom in"));
    NumericFieldConfig config;
    config.minimum = 1;
    config.maximum = 3200;
    config.decimals = 2;
    config.namePrefix = QStringLiteral("acrZoom");
    config.objectName = QStringLiteral("acrZoomField");
    zoomField_ = new NumericField({ }, config, this);
    zoomEdit_ = zoomField_->findChild<QLineEdit*>(QStringLiteral("acrZoomEdit"));
    // Raw accepts both Fit and an inline percent sign. Keep NumericField's
    // scrubbing and stepping, but parse the extended syntax here.
    zoomEdit_->setValidator(nullptr);
    disconnect(zoomEdit_, &QLineEdit::editingFinished, zoomField_, nullptr);
    zoomEdit_->installEventFilter(this);
    acrSelectValueOnClick(zoomEdit_);
    zoomEdit_->setAccessibleName(tr("Zoom percentage"));
    zoomEdit_->setToolTip(tr("Enter a percentage or Fit"));
    connect(zoomField_, &NumericField::valueChanged, this,
        [this](double percent) { setZoom(percent / 100.0); });
    auto* zoomRow = new QHBoxLayout;
    zoomRow->setSpacing(0);
    zoomRow->addWidget(zoomField_);
    auto* presets = new QToolButton(this);
    presets->setObjectName(QStringLiteral("acrZoomPresets"));
    presets->setToolTip(tr("Zoom presets"));
    presets->setAccessibleName(presets->toolTip());
    presets->setArrowType(Qt::DownArrow);
    presets->setFixedWidth(Theme::scaled(19));
    presets->setPopupMode(QToolButton::InstantPopup);
    presets->setStyleSheet(QStringLiteral("QToolButton::menu-indicator { image: none; }"));
    auto* menu = new QMenu(presets);
    for (int percent : { 6, 12, 25, 33, 50, 66, 100, 200, 300, 400, 800, 1600 }) {
        if (percent == 100 || percent == 200)
            menu->addSeparator();
        menu->addAction(QStringLiteral("%1%").arg(percent), this,
            [this, percent] { setZoom(percent / 100.0); });
    }
    menu->addSeparator();
    menu->addAction(tr("Fit in View"), this, [this] { setZoom(0.0); });
    menu->addSeparator();
    auto* scrub = menu->addAction(tr("Scrubby Zoom"));
    scrub->setCheckable(true);
    scrub->setChecked(scrubby_);
    connect(scrub, &QAction::toggled, this, [this](bool on) { scrubby_ = on; });
    presets->setMenu(menu);
    zoomRow->addWidget(presets);
    row->addLayout(zoomRow);
    auto* fit = button(QStringLiteral("acrZoomFit"), QStringLiteral("view.fitOnScreen"),
        tr("Fit image in preview (Ctrl+0)"));
    connect(fit, &QToolButton::clicked, this, [this] { setZoom(0.0); });
    auto* actual = button(QStringLiteral("acrZoomActual"), QStringLiteral("view.actualPixels"),
        tr("Actual pixels (Ctrl+1)"));
    connect(actual, &QToolButton::clicked, this, [this] { setZoom(1.0); });
    row->addStretch(1);
    cycle_ = button(QStringLiteral("acrCompareCycle"), QStringLiteral("view.quickCompare"),
        tr("Cycle stacked, side-by-side and single view (Y)"));
    cycle_->setCheckable(true);
    auto* views = new QMenu(cycle_);
    for (const auto& title : { tr("Single"), tr("Top / Bottom"), tr("Left / Right"),
             tr("Left / Right Split"), tr("Top / Bottom Split") }) {
        const int mode = views->actions().size();
        views->addAction(title, this, [this, mode] { setComparison(mode); });
    }
    cycle_->setMenu(views);
    cycle_->setPopupMode(QToolButton::DelayedPopup);
    connect(cycle_, &QToolButton::clicked, this, [this] { setComparison((splitMode_ + 1) % 3); });
    auto* swap = button(QStringLiteral("acrCompareSwap"), QStringLiteral("crop.swap"),
        tr("Swap Before and After settings"));
    auto* copy = button(QStringLiteral("acrCompareCopy"), QStringLiteral("file.revert"),
        tr("Copy current settings to Before"));
    connect(swap, &QToolButton::clicked, this, [this] { emit comparisonRequested(true); });
    connect(copy, &QToolButton::clicked, this, [this] { emit comparisonRequested(false); });
    previewToggle_ = button(QStringLiteral("acrPreviewToggle"), QStringLiteral("layers.eyeOn"),
        tr("Toggle Before and After (P)"));
    previewToggle_->setCheckable(true);
    previewToggle_->setChecked(true);
    previewToggle_->setText(tr("After"));
    const auto shortcut = [this](QKeySequence key, auto action) {
        new QShortcut(key, this, action, Qt::WindowShortcut);
    };
    shortcut(QKeySequence(Qt::CTRL | Qt::Key_0), [fit] { fit->click(); });
    shortcut(QKeySequence(Qt::CTRL | Qt::Key_1), [actual] { actual->click(); });
    addZoomShortcuts(this, zoomIn_, zoomOut_);
    shortcut(QKeySequence(Qt::Key_Q), [this] { cycle_->click(); });
    shortcut(QKeySequence(Qt::SHIFT | Qt::Key_Q), [this] { setComparison((splitMode_ + 2) % 3); });
    shortcut(QKeySequence(Qt::ALT | Qt::Key_P), [copy] { copy->click(); });
    shortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_0), [actual] { actual->click(); });
    shortcut(QKeySequence(Qt::Key_Y), [this] { cycle_->click(); });
    shortcut(QKeySequence(Qt::Key_P), [this] { previewToggle_->click(); });

    shadowToggle_ = new QToolButton(this);
    shadowToggle_->setCheckable(true);
    shadowToggle_->setText(tr("Shadows"));
    shadowToggle_->setToolTip(tr("Show shadow clipping"));
    highlightToggle_ = new QToolButton(this);
    highlightToggle_->setCheckable(true);
    highlightToggle_->setText(tr("Highlights"));
    highlightToggle_->setToolTip(tr("Show highlight clipping"));
    shadowToggle_->hide();
    highlightToggle_->hide();
    layout->addLayout(row);

    connect(shadowToggle_, &QToolButton::toggled, this, [this](bool) { refreshDisplay(); });
    connect(highlightToggle_, &QToolButton::toggled, this, [this](bool) { refreshDisplay(); });
    connect(
        previewToggle_, &QToolButton::toggled, this, [this](bool on) { setPreviewEnabled(on); });
    connect(zoomOut_, &QToolButton::clicked, this, [this] { stepZoom(-1); });
    connect(zoomIn_, &QToolButton::clicked, this, [this] { stepZoom(1); });
    connect(zoomEdit_, &QLineEdit::editingFinished, this, &AcrPreviewPane::commitZoomEdit);

    refreshZoomEdit();
}

AcrPreviewPane::~AcrPreviewPane() = default;

bool AcrPreviewPane::shadowClipping() const
{
    return shadowToggle_ && shadowToggle_->isChecked();
}

bool AcrPreviewPane::highlightClipping() const
{
    return highlightToggle_ && highlightToggle_->isChecked();
}

void AcrPreviewPane::resetSource(PictureView* view, const QString& path, bool raw)
{
    retireFrames();
    beforeImage_ = { };
    image_ = { };
    cropStart_.reset();
    cropBox_.reset();
    interactive_ = false;
    temporaryHand_ = false;
    keyboardPoint_.reset();
    imageRect_ = beforeRect_ = QRect();
    if (pickerActive_) {
        pickerActive_ = false;
        emit picked(-1, -1, -1);
    }
    setActiveTool(tool_);
    guides_.clear();
    colorReference_ = { };
    clearColorSamples();
    view_ = view;
    path_ = path;
    rawSource_ = raw;
    setComparison(0);
    setZoom(0);
}

void AcrPreviewPane::setComparison(int mode)
{
    setPreviewEnabled(true);
    splitMode_ = mode;
    if (!mode && comparisonDetail_)
        comparisonDetail_->cancelDetail();
    cycle_->setChecked(mode != 0);

    update();
}

void AcrPreviewPane::editCurrentCrop()
{
    if (!corrections_.hasCrop || tool_ != AcrTool::Crop)
        return;
    cropBox_ = QRectF(
        corrections_.cropX, corrections_.cropY, corrections_.cropWidth, corrections_.cropHeight);
    if (rawDetail_) {
        croppedSettings_ = rawDetail_->currentSettings;
        auto settings = AcrSettings::decode(croppedSettings_);
        auto tools = corrections_;
        tools.setCrop(0, 0, 1, 1);
        settings.setRaw(acr::Tools, tools.encode().toUtf8());
        setSettingsText(settings.encode());
    }
    setZoom(0);
}

void AcrPreviewPane::setActiveTool(AcrTool tool)
{
    if (cropBox_) {
        cropStart_.reset();
        cropBox_.reset();
        if (rawDetail_)
            setSettingsText(croppedSettings_);
    }
    scrubStart_.reset();
    zoomRegion_.reset();
    const auto flags = displayFlags();
    tool_ = tool;
    if (flags != displayFlags())
        refreshDisplay();
    moving_.reset();
    movingSample_ = -1;
    guideStart_.reset();
    pick_ = Pick::None;
    samplesBar_->setVisible(tool == AcrTool::ColorSampler);
    if (tool == AcrTool::Crop)
        setComparison(0);
    panning_ = false;
    gestureActive_ = false;
    gesturePoints_.clear();
    setCursor(tool == AcrTool::Hand ? Qt::OpenHandCursor : Qt::CrossCursor);
    update();
}

void AcrPreviewPane::setPreviewEnabled(bool enabled)
{
    if (!enabled) {
        splitMode_ = 0;
        cycle_->setChecked(false);
    }
    previewEnabled_ = enabled;
    if (!enabled && rawDetail_)
        rawDetail_->cancelDetail();
    if (enabled && !splitMode_ && comparisonDetail_)
        comparisonDetail_->cancelDetail();
    previewToggle_->setIcon(
        pictura::icon(enabled ? QStringLiteral("layers.eyeOn") : QStringLiteral("layers.eyeOff")));
    previewToggle_->setAccessibleName(enabled ? tr("After") : tr("Before"));
    const QSignalBlocker blocker(previewToggle_);
    previewToggle_->setChecked(enabled);
    previewToggle_->setText(enabled ? tr("After") : tr("Before"));
    pan_ = boundedPan(pan_);
    update();
}

void AcrPreviewPane::setBeforeImage(const QImage& image)
{
    comparisonDetail_.reset();
    beforeImage_ = image;
    update();
}

const QImage& AcrPreviewPane::displayedImage() const
{
    return previewEnabled_ || beforeImage_.isNull() ? image_ : beforeImage_;
}

QSize AcrPreviewPane::rawDetailSizeForTest() const
{
    return rawDetail_ && !rawDetail_->tiles.isEmpty() ? rawDetail_->tiles.front().image.size()
                                                      : QSize();
}

QSize AcrPreviewPane::photoSize() const
{
    if (rawDetail_) {
        const QSize native
            = previewEnabled_ || beforeImage_.isNull() ? rawDetail_->currentSize : beforeSize();
        if (!native.isEmpty())
            return native;
    }
    return displayedImage().size();
}

QRect AcrPreviewPane::imageArea() const
{
    return rect().adjusted(0, 0, 0, -kBottomRowHeight);
}

QSize AcrPreviewPane::beforeSize() const
{
    return comparisonDetail_ && !comparisonDetail_->currentSize.isEmpty()
        ? comparisonDetail_->currentSize
        : beforeImage_.size();
}

QRect AcrPreviewPane::viewport(bool before) const
{
    const QRect area = imageArea();
    if (!splitMode_ || beforeImage_.isNull())
        return before ? QRect() : area;
    QRect result = area;
    if (splitMode_ == 1 || splitMode_ == 4) {
        result.setHeight((area.height() - 2) / 2);
        if (!before)
            result.moveBottom(area.bottom());
    } else {
        result.setWidth((area.width() - 2) / 2);
        if (!before)
            result.moveRight(area.right());
    }
    return result;
}

double AcrPreviewPane::fitZoom() const
{
    QSize source = photoSize();
    auto area = (splitMode_ >= 3 ? imageArea() : viewport(false)).size();
    if (splitMode_ < 3 && !viewport(true).isEmpty()) {
        source = source.expandedTo(beforeSize());
        area -= QSize(12, 12);
    }
    if (source.isEmpty())
        return 1.0;
    return qMin(double(area.width()) / source.width(), double(area.height()) / source.height());
}

QRect AcrPreviewPane::targetRect(bool before) const
{
    const QRect area = splitMode_ >= 3 ? imageArea() : viewport(before);
    const QSize native = before ? beforeSize() : photoSize();
    if (area.isEmpty() || native.isEmpty())
        return { };
    const QSize scaled = (native * (fit_ ? fitZoom() : zoom_)).expandedTo(QSize(1, 1));
    QRect target(QPoint(), scaled);
    // A cropped pane reaches its own edge before its larger partner.
    target.moveCenter(area.center() + clampPan(pan_, scaled, area.size()).toPoint());
    return target;
}

QPointF AcrPreviewPane::boundedPan(const QPointF& pan) const
{
    if (fit_)
        return { };
    const auto area = (splitMode_ >= 3 ? imageArea() : viewport(false)).size();
    QSize source = photoSize();
    if (!viewport(true).isEmpty())
        source = source.expandedTo(beforeSize());
    const QSize scaled = source * zoom_;
    return clampPan(pan, scaled, area);
}

QColor AcrPreviewPane::colorSampleForTest(int index) const
{
    return index >= 0 && index < samples_.size() ? samples_.at(index).color : QColor();
}

void AcrPreviewPane::clearColorSamples()
{
    samples_.clear();
    updateSamples();
    update();
}

void AcrPreviewPane::retireFrames()
{
    frameTimer_->stop();
    rawDetail_.reset();
    comparisonDetail_.reset();
    reference_.reset();
    opening_.reset();
    feedback_.reset();
    openingSettings_.reset();
    deferredTarget_ = { };
    referenceActive_ = false;
    colorReference_ = { };
}

int AcrPreviewPane::displayFlags() const
{
    return (shadowClipping() ? 1 : 0) | (highlightClipping() ? 2 : 0)
        | (accessibility::colourBlindSafe() ? 4 : 0)
        | (visualize_ && tool_ == AcrTool::SpotRemoval ? 8 : 0);
}

void AcrPreviewPane::refreshDisplay()
{
    if (rawDetail_)
        setSettingsText(rawDetail_->currentSettings);
    if (comparisonDetail_)
        setBeforeSettings(comparisonDetail_->currentSettings);
    update();
}

void AcrPreviewPane::requestFrame(
    std::unique_ptr<RawDetail>& stream, const QString& text, int edge, int flags)
{
    if (!view_)
        return;
    if (!stream) {
        stream = std::make_unique<RawDetail>(*view_, path_, rawSource_);
        stream->poll.setSingleShot(true);
        connect(&stream->poll, &QTimer::timeout, this, [this] { update(); });
    }
    auto& job = *stream;
    if (job.currentSettings == text && job.edge == edge && job.flags == flags)
        return;
    job.currentSettings = text;
    job.edge = edge;
    job.flags = flags;
    job.poll.stop();
    job.pending = true;
    // The old tiles still match the displayed frame until a replacement is published.
    job.requestedLevel = -1;
    job.levelSize = { };
    if (&stream == &comparisonDetail_ && rawDetail_ && !rawDetail_->pending && !image_.isNull()
        && rawDetail_->edge == edge && flags == rawDetail_->flags
        && text == rawDetail_->currentSettings) {
        // The opening frame and a copied comparison share pixels until either changes.
        raw_preview_cancel(*job.source);
        job.pending = false;
        job.tiles.clear();
        job.currentSize = rawDetail_->currentSize;
        job.display = rawDetail_->display;
        beforeImage_ = image_;
        update();
        return;
    }
    raw_preview_submit(*job.source, text, ++job.generation, edge, 0, flags);
    if (!frameTimer_->isActive())
        frameTimer_->start();
}

void AcrPreviewPane::setBeforeSettings(const QString& text)
{
    if (openingSettings_ && *openingSettings_ != text && !opening_) {
        if (comparisonDetail_)
            opening_ = std::move(comparisonDetail_);
        else
            requestFrame(opening_, *openingSettings_, kPreviewEdge, 0);
    }
    requestFrame(comparisonDetail_, text, kPreviewEdge, displayFlags());
}

void AcrPreviewPane::setOpeningSettings(const QString& text)
{
    openingSettings_ = text;
}

void AcrPreviewPane::sampleOriginalHue(bool active)
{
    referenceActive_ = active;
    if (!active) {
        deferredTarget_ = { };
        reference_.reset();
        colorReference_ = { };
        return;
    }
    queueReference();
}

void AcrPreviewPane::queueReference()
{
    if (!referenceActive_ || !rawDetail_)
        return;
    auto reference = AcrSettings::decode(rawDetail_->currentSettings);
    reference.remove(acr::GrayScale);
    // Gray mix sliders have no effect on a color reference.
    for (const char code : acr::kRangeCodes)
        reference.remove(QByteArray("GM_") + code);
    const auto text = reference.encode();
    if (reference_ && reference_->currentSettings == text)
        return;
    colorReference_ = { };
    deferredTarget_ = { };
    requestFrame(reference_, text, kPreviewEdge, 0);
}

void AcrPreviewPane::setInteractive(bool active)
{
    if (active == interactive_)
        return;
    interactive_ = active;
    if (active) {
        for (auto* stream : { rawDetail_.get(), comparisonDetail_.get() })
            if (stream && stream->levelSize.isEmpty())
                stream->cancelDetail();
    }
    if (!active && rawDetail_ && rawDetail_->edge > 0 && rawDetail_->edge < kPreviewEdge) {
        // A short click can finish before its small preview. Let it race normal
        // quality on a second bounded worker, keeping the visible tiles in place.
        if (rawDetail_->pending && view_) {
            if (!feedback_)
                feedback_ = std::make_unique<RawDetail>(*view_, path_, rawSource_);
            std::swap(feedback_->source, rawDetail_->source);
            feedback_->generation = rawDetail_->generation;
            feedback_->flags = rawDetail_->flags;
            feedback_->currentSettings = rawDetail_->currentSettings;
            feedback_->pending = true;
        }
        setSettingsText(rawDetail_->currentSettings);
    }
    update();
}

void AcrPreviewPane::setSettingsText(const QString& text)
{
    if (openingSettings_ && !comparisonDetail_ && !opening_
        && (*openingSettings_ != text || interactive_))
        setBeforeSettings(*openingSettings_);
    if (feedback_ && feedback_->pending
        && (interactive_ || feedback_->currentSettings != text || feedback_->flags != displayFlags())) {
        raw_preview_cancel(*feedback_->source);
        feedback_->pending = false;
    }
    requestFrame(rawDetail_, text, interactive_ ? 192 : kPreviewEdge, displayFlags());
    queueReference();
}

void AcrPreviewPane::pollFrames()
{
    auto receive = [&](std::unique_ptr<RawDetail>& stream, QImage& result) {
        if (!stream || !stream->pending)
            return false;
        auto& job = *stream;
        int status = raw_preview_ready(*job.source, job.generation);
        if (!status)
            return false;
        job.pending = false;
        if (status < 0) {
            job.edge = 0;
            return false;
        }
        auto size = raw_preview_size(*job.source);
        if (size.size() != 2)
            return false;
        const auto image = raw_preview_image(*job.source);
        if (image.isNull())
            return false;
        job.tiles.clear();
        job.currentSize = QSize(size[0], size[1]);
        result = image;
        job.display = (job.flags & 11) ? raw_preview_display(*job.source) : result;
        return !result.isNull();
    };
    if (receive(reference_, colorReference_)) {
        if (!deferredTarget_.isNull()) {
            const auto delta = deferredTarget_;
            deferredTarget_ = { };
            targetDelta(delta);
        }
        emit referenceReady();
    }
    QImage original;
    if (receive(opening_, original)) {
        opening_.reset();
        openingSettings_.reset();
        emit openingReady(original);
    }
    if (receive(comparisonDetail_, beforeImage_)) {
        if (openingSettings_ && *openingSettings_ == comparisonDetail_->currentSettings) {
            openingSettings_.reset();
            emit openingReady(beforeImage_);
        }
        update();
    }
    auto publish = [&](RawDetail& frame) {
        const auto data = raw_preview_histogram(*frame.source);
        const QVector<quint32> bins(data.data(), data.data() + data.size());
        pan_ = boundedPan(pan_);
        update();
        emit frameReady(bins);
    };
    if (receive(rawDetail_, image_)) {
        if (feedback_ && feedback_->pending) {
            raw_preview_cancel(*feedback_->source);
            feedback_->pending = false;
        }
        if (openingSettings_ && !comparisonDetail_ && !opening_
            && *openingSettings_ == rawDetail_->currentSettings) {
            openingSettings_.reset();
            setBeforeSettings(rawDetail_->currentSettings);
            emit openingReady(beforeImage_);
        }
        publish(*rawDetail_);
    } else if (rawDetail_ && receive(feedback_, image_)) {
        rawDetail_->tiles.clear();
        rawDetail_->currentSize = feedback_->currentSize;
        rawDetail_->display = feedback_->display;
        publish(*feedback_);
    }
    if (!(feedback_ && feedback_->pending) && !(rawDetail_ && rawDetail_->pending)
        && !(comparisonDetail_ && comparisonDetail_->pending)
        && !(reference_ && reference_->pending) && !(opening_ && opening_->pending))
        frameTimer_->stop();
}

void AcrPreviewPane::setPreviewImageForTest(const QImage& image)
{
    retireFrames();
    image_ = image;
    update();
}

void AcrPreviewPane::setZoom(double zoom, std::optional<QPointF> anchor)
{
    const bool before = anchor && viewport(true).contains(anchor->toPoint());
    // Reproject from the press frame to avoid accumulating rounding errors on every move.
    const QRect old = scrubStart_ && scrubMoved_ ? scrubFrame_ : targetRect(before);
    const auto center = (splitMode_ >= 3 ? imageArea() : viewport(before)).center();
    const QPointF focus = anchor.value_or(QPointF(center));
    fit_ = zoom <= 0.0;
    pan_ = { };
    if (!fit_) {
        zoom_ = qBound(kZoomSteps[0], zoom, kZoomSteps[kRawZoomStepCount - 1]);
        if (!old.isEmpty() && (anchor || old.center() != center)) {
            const QRect next = targetRect(before);
            const QPointF offset = focus - old.topLeft();
            const QPointF mapped(qBound(0.0, offset.x() / old.width(), 1.0) * next.width(),
                qBound(0.0, offset.y() / old.height(), 1.0) * next.height());
            pan_ = boundedPan(focus - next.topLeft() - mapped);
        }
    }
    refreshZoomEdit();
    update();
}

void AcrPreviewPane::stepZoom(int direction, std::optional<QPointF> anchor)
{
    const QSize source = photoSize();
    if (fit_
        && (source.isEmpty()
            || (!splitMode_ && !rawSource_ && source.width() <= kPreviewEdge
                && source.height() <= kPreviewEdge))) {
        if (direction > 0)
            setZoom(1.0, anchor);
        return;
    }
    const int steps = kRawZoomStepCount;
    const double current = fit_ ? fitZoom() : zoom_;
    if (direction > 0) {
        for (int i = 0; i < steps; ++i) {
            if (kZoomSteps[i] > current + 1e-6) {
                setZoom(kZoomSteps[i], anchor);
                return;
            }
        }
    } else {
        for (int i = steps - 1; i >= 0; --i) {
            if (kZoomSteps[i] < current - 1e-6) {
                setZoom(kZoomSteps[i], anchor);
                return;
            }
        }
        setZoom(0.0, anchor);
    }
}

bool AcrPreviewPane::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == zoomEdit_ && event->type() == QEvent::KeyPress) {
        const int key = static_cast<QKeyEvent*>(event)->key();
        if (key == Qt::Key_Return || key == Qt::Key_Enter) {
            commitZoomEdit();
            setFocus();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void AcrPreviewPane::commitZoomEdit()
{
    const QString text = zoomEdit_->text().trimmed();
    if (text.compare(QStringLiteral("fit"), Qt::CaseInsensitive) == 0) {
        setZoom(0.0);
        return;
    }
    QString number = text;
    number.remove(QLatin1Char('%'));
    bool ok = false;
    const double percent = number.toDouble(&ok);
    if (ok && percent > 0.0) {
        setZoom(percent / 100.0);
    } else {
        refreshZoomEdit();
    }
}

void AcrPreviewPane::refreshZoomEdit()
{
    zoomField_->setValue(fit_ ? 100.0 : zoom_ * 100.0);
    zoomEdit_->setText(fit_ ? tr("Fit") : QStringLiteral("%1%").arg(qRound(zoom_ * 1000.0) / 10.0));
}

QImage AcrPreviewPane::applyClipping(const QImage& image, bool shadow, bool highlight)
{
    if (image.isNull() || (!shadow && !highlight)) {
        return image;
    }
    const bool patterns = accessibility::colourBlindSafe();
    QImage out = image.convertToFormat(QImage::Format_ARGB32);
    for (int y = 0; y < out.height(); ++y) {
        auto* line = reinterpret_cast<QRgb*>(out.scanLine(y));
        for (int x = 0; x < out.width(); ++x) {
            const QRgb pixel = line[x];
            const int r = qRed(pixel);
            const int g = qGreen(pixel);
            const int b = qBlue(pixel);
            if (shadow && r <= 2 && g <= 2 && b <= 2) {
                line[x] = patterns && (x + y) % 6 < 2 ? qRgb(255, 255, 255) : qRgb(0, 0, 255);
            } else if (highlight && r >= 253 && g >= 253 && b >= 253) {
                line[x] = patterns && (x + 5 * y) % 6 < 2 ? qRgb(0, 0, 0) : qRgb(255, 0, 0);
            }
        }
    }
    return out;
}

bool AcrPreviewPane::imageColorAt(const QPoint& pos, int* r, int* g, int* b) const
{
    const bool before = viewport(true).contains(pos);
    const QRect target = before ? beforeRect_ : imageRect_;
    const QImage& coarse = before ? beforeImage_ : displayedImage();
    if (coarse.isNull() || !viewport(before).contains(pos) || !target.contains(pos)) {
        return false;
    }
    const QPointF point = QPointF(pos) + QPointF(0.5, 0.5);
    const auto sample = [point](const QImage& image, const QRectF& rect) {
        const int x = qBound(
            0, int((point.x() - rect.x()) * image.width() / rect.width()), image.width() - 1);
        const int y = qBound(
            0, int((point.y() - rect.y()) * image.height() / rect.height()), image.height() - 1);
        return image.pixelColor(x, y);
    };
    QColor color = sample(coarse, target);
    if (auto* detail = (before || (!previewEnabled_ && !beforeImage_.isNull()))
            ? comparisonDetail_.get()
            : rawDetail_.get()) {
        for (const auto& tile : detail->tiles) {
            if (!tile.target.contains(point))
                continue;
            color = sample(tile.image, tile.target);
            break;
        }
    }
    if (r) {
        *r = color.red();
    }
    if (g) {
        *g = color.green();
    }
    if (b) {
        *b = color.blue();
    }
    return true;
}

bool AcrPreviewPane::normalizedAt(const QPoint& pos, QPointF* out) const
{
    const QRect target = gestureBefore_ ? beforeRect_ : imageRect_;
    if (target.isEmpty())
        return false;
    const double nx = double(pos.x() - target.x()) / target.width();
    const double ny = double(pos.y() - target.y()) / target.height();
    *out = QPointF(qBound(0.0, nx, 1.0), qBound(0.0, ny, 1.0));
    return true;
}

void AcrPreviewPane::leaveEvent(QEvent* event)
{
    if (pickerActive_) {
        pickerActive_ = false;
        emit picked(-1, -1, -1);
    }
    QWidget::leaveEvent(event);
}

void AcrPreviewPane::updatePicker(const QPoint& pos)
{
    int r = 0, g = 0, b = 0;
    if (!imageColorAt(pos, &r, &g, &b)) {
        if (pickerActive_) {
            pickerActive_ = false;
            emit picked(-1, -1, -1);
        }
        return;
    }
    pickerActive_ = true;
    lastPickPos_ = pos;
    emit picked(r, g, b);
}

void AcrPreviewPane::wheelEvent(QWheelEvent* event)
{
    const int delta = event->angleDelta().y() ? event->angleDelta().y() : event->pixelDelta().y();
    if (delta == 0) {
        event->ignore();
        return;
    }
    stepZoom(delta > 0 ? 1 : -1, event->position());
    event->accept();
}

bool AcrPreviewPane::drawRawDetail(QPainter& painter, const QRect& area, const QRect& frame,
    RawDetail& detail, const QImage& coarse, const QSize& native, const QString& settings)
{
    const QRectF target = frame;
    const QRectF visible = target.intersected(QRectF(area));
    if (native.isEmpty() || visible.isEmpty()) {
        detail.cancelDetail();
        return false;
    }

    const double zoom = qMax(target.width() / native.width(), target.height() / native.height());
    const int level = qMax(0, int(std::floor(-std::log2(zoom * devicePixelRatioF()))));
    if (detail.cachedTarget == frame && detail.cachedArea == area && detail.cachedLevel == level
        && !detail.tiles.isEmpty()) {
        painter.setRenderHint(QPainter::SmoothPixmapTransform, zoom * std::ldexp(1.0, level) < 1.0);
        for (const auto& tile : detail.tiles) {
            painter.drawImage(tile.target, tile.display);
        }
        return true;
    }
    detail.tiles.clear();
    const double stride = std::ldexp(1.0, level);
    if (native.width() / stride <= coarse.width() && native.height() / stride <= coarse.height()) {
        detail.cancelDetail();
        return false;
    }
    if (interactive_ || detail.pending || detail.edge <= 0)
        return false;
    if (detail.requestedLevel != level) {
        detail.requestedLevel = level;
        detail.levelSize = { };
        raw_preview_submit(*detail.source, settings, ++detail.generation, 0, level, detail.flags);
    }
    if (detail.levelSize.isEmpty()) {
        const auto status = raw_preview_ready(*detail.source, detail.generation);
        if (!status) {
            if (!detail.poll.isActive())
                detail.poll.start(kPollMs);
            return false;
        }
        if (status < 0)
            return false;
        const auto size = raw_preview_size(*detail.source);
        if (size.size() != 2 || size[0] <= 0 || size[1] <= 0)
            return false;
        detail.levelSize = QSize(size[0], size[1]);
    }
    const int size[] = { detail.levelSize.width(), detail.levelSize.height() };

    detail.cachedTarget = frame;
    detail.cachedArea = area;
    detail.cachedLevel = level;
    const double sx = target.width() / size[0];
    const double sy = target.height() / size[1];
    const QPointF start = visible.topLeft() - target.topLeft();
    const QRect crop
        = QRectF(start.x() / sx, start.y() / sy, visible.width() / sx, visible.height() / sy)
              .toAlignedRect()
              .intersected(QRect(0, 0, size[0], size[1]));
    painter.setRenderHint(QPainter::SmoothPixmapTransform, qMax(sx, sy) < 1.0);
    for (int y = crop.top(); y <= crop.bottom(); y += kDetailCropEdge) {
        const int height = qMin(kDetailCropEdge, crop.bottom() - y + 1);
        for (int x = crop.left(); x <= crop.right(); x += kDetailCropEdge) {
            const int width = qMin(kDetailCropEdge, crop.right() - x + 1);
            const QImage image = raw_preview_detail_crop(*detail.source, x, y, width, height);
            if (image.isNull()) {
                detail.tiles.clear();
                return false;
            }
            const QRectF placement(
                target.topLeft() + QPointF(x * sx, y * sy), QSizeF(width * sx, height * sy));
            const QImage display = (detail.flags & 11)
                ? raw_preview_display_crop(*detail.source, x, y, width, height)
                : image;
            detail.tiles.append(
                RawDetail::Tile { placement, image, display.isNull() ? image : display });
        }
    }
    for (const auto& tile : detail.tiles) {
        painter.drawImage(tile.target, tile.display);
    }
    return !detail.tiles.isEmpty();
}

void AcrPreviewPane::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    const QRect area = imageArea();
    painter.fillRect(area, Theme::workspaceColor());
    const QImage& source = displayedImage();
    if (source.isNull() || area.isEmpty()) {
        imageRect_ = QRect();
        beforeRect_ = QRect();
        if (rawDetail_)
            rawDetail_->tiles.clear();
        return;
    }
    pan_ = boundedPan(pan_);
    beforeRect_ = targetRect(true);
    imageRect_ = targetRect(false);
    const auto draw = [&](const QRect& region, const QRect& target, const QImage& image,
                          RawDetail* detail, const QSize& native, const QString& settings) {
        painter.setClipRect(region);
        const QRectF visible = QRectF(target).intersected(QRectF(region));
        if (visible.isEmpty())
            return;
        // Detail replaces the thumbnail. Drawing both would double the alpha on translucent layers.
        if (detail && drawRawDetail(painter, region, target, *detail, image, native, settings))
            return;
        painter.setRenderHint(QPainter::SmoothPixmapTransform, target.width() < image.width());
        const double sx = double(image.width()) / target.width();
        const double sy = double(image.height()) / target.height();
        const QPointF offset = visible.topLeft() - target.topLeft();
        painter.drawImage(visible,
            detail ? (detail->display.isNull() ? image : detail->display) : displayPixels(image),
            QRectF(offset.x() * sx, offset.y() * sy, visible.width() * sx, visible.height() * sy));
    };
    const QRect before = viewport(true);
    const QRect after = viewport(false);
    if (!before.isEmpty()) {
        draw(before, beforeRect_, beforeImage_, comparisonDetail_.get(), beforeSize(),
            comparisonDetail_ ? comparisonDetail_->currentSettings : QString());
        drawOverlays(painter, beforeRect_);
    }
    auto* active
        = (!previewEnabled_ && !beforeImage_.isNull()) ? comparisonDetail_.get() : rawDetail_.get();
    draw(after, imageRect_, source, active, photoSize(),
        active ? active->currentSettings : QString());
    updateSamples();
    // Geometry and visible detail tiles can both change under a stationary picker.
    if (pickerActive_)
        updatePicker(lastPickPos_);
    drawOverlays(painter, imageRect_);
    painter.setClipRect(area);
    if (!before.isEmpty()) {
        const bool stacked = splitMode_ == 1 || splitMode_ == 4;
        painter.fillRect(stacked ? QRect(before.bottomLeft() + QPoint(0, 1), QSize(area.width(), 2))
                                 : QRect(before.topRight() + QPoint(1, 0), QSize(2, area.height())),
            Qt::black);
        const int width = qMax(fontMetrics().horizontalAdvance(tr("Before")),
                              fontMetrics().horizontalAdvance(tr("After")))
            + 20;
        QRect label(0, 0, width, fontMetrics().height() + 8);
        label.moveBottomRight(before.bottomRight());
        painter.setPen(Qt::white);
        painter.fillRect(label, QColor(80, 80, 80, 210));
        painter.drawText(label, Qt::AlignCenter, tr("Before"));
        if (stacked)
            label.moveTopRight(after.topRight());
        else
            label.moveBottomLeft(after.bottomLeft());
        painter.fillRect(label, QColor(80, 80, 80, 210));
        painter.drawText(label, Qt::AlignCenter, tr("After"));
    }
    if (hasFocus() && keyboardPoint_) {
        painter.setPen(QPen(Qt::black, 3));
        painter.drawEllipse(*keyboardPoint_, 5, 5);
        painter.setPen(Qt::white);
        painter.drawEllipse(*keyboardPoint_, 5, 5);
    }
}

void AcrPreviewPane::drawOverlays(QPainter& painter, const QRect& target)
{
    painter.save();
    if (gestureActive_ && !target.isEmpty()) {
        painter.setRenderHint(QPainter::Antialiasing, true);
        const QPen pen(QColor(0x2f, 0x8f, 0xff), 1.5);
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);
        const auto pointAt = [target](const QPointF& n) {
            return QPointF(
                target.left() + n.x() * target.width(), target.top() + n.y() * target.height());
        };
        const QPointF start = pointAt(gestureStart_);
        const QPointF current = pointAt(gestureCurrent_);
        const QRectF box(start, current);
        switch (tool_) {
        case AcrTool::Crop:
            painter.drawRect(box.normalized());
            break;
        case AcrTool::Straighten:
            painter.drawLine(start, current);
            break;
        case AcrTool::SpotRemoval: {
            const double radius = qMax(4.0, gestureRadius_ * qMin(target.width(), target.height()));
            painter.drawEllipse(start, radius, radius);
            break;
        }
        case AcrTool::RedEye:
            painter.drawRect(box.normalized());
            break;
        case AcrTool::AdjustmentBrush: {
            const double radius = qMax(2.0, gestureRadius_ * qMin(target.width(), target.height()));
            for (const QPointF& p : gesturePoints_) {
                painter.drawEllipse(pointAt(p), radius, radius);
            }
            break;
        }
        case AcrTool::GraduatedFilter:
            painter.drawLine(start, current);
            painter.drawEllipse(start, 4.0, 4.0);
            painter.drawEllipse(current, 4.0, 4.0);
            break;
        case AcrTool::RadialFilter: {
            const double rx = qMax(2.0, std::abs(current.x() - start.x()));
            const double ry = qMax(2.0, std::abs(current.y() - start.y()));
            painter.drawEllipse(start, rx, ry);
            break;
        }
        case AcrTool::TargetedAdjustment:
            painter.drawLine(start, current);
            painter.drawEllipse(start, 5.0, 5.0);
            break;
        default:
            break;
        }
    }

    drawPins(painter, target);
    if (!samples_.isEmpty() && !target.isEmpty()) {
        painter.setRenderHint(QPainter::Antialiasing, true);
        QFont font = painter.font();
        font.setBold(true);
        font.setPointSize(8);
        painter.setFont(font);
        for (int i = 0; i < samples_.size(); ++i) {
            const ColorSample& sample = samples_.at(i);
            const QPointF at(target.left() + sample.normalized.x() * target.width(),
                target.top() + sample.normalized.y() * target.height());
            painter.setPen(Qt::white);
            painter.setBrush(sample.color);
            painter.drawEllipse(at, 8.0, 8.0);
            painter.setPen(Qt::black);
            painter.drawText(QRectF(at.x() - 8.0, at.y() - 8.0, 16.0, 16.0), Qt::AlignCenter,
                QString::number(i + 1));
        }
    }
    painter.restore();
}

} // namespace pictura

#include "moc_acr_preview_pane.cpp"
