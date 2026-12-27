#include "histogram_panel.h"

#include "icons.h"

#include "api/document_api.h"
#include "api/filters_bridge.h"
#include "api/layers_bridge.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QElapsedTimer>
#include <QtCore/QEvent>
#include <QtCore/QTimer>
#include <QtGui/QAction>
#include <QtGui/QStandardItemModel>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMenu>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>

#include <algorithm>
#include <cstdint>

namespace pictura {

namespace {

const QColor kNeutral(220, 220, 220);
const QColor kOriginal(150, 150, 150, 140);
const QColor kHues[3] = {QColor(230, 90, 90), QColor(90, 220, 90), QColor(90, 130, 240)};
const QColor kCmykHues[4] = {QColor(90, 220, 220), QColor(220, 90, 220),
                             QColor(230, 220, 90), QColor(120, 120, 150)};

QToolButton* toolButton(QWidget* parent, const QString& name, const QString& iconId,
                        const QString& tip)
{
    auto* button = new QToolButton(parent);
    button->setObjectName(name);
    button->setIcon(icon(iconId));
    button->setIconSize(QSize(16, 16));
    button->setAutoRaise(true);
    button->setToolTip(tip);
    button->setAccessibleName(tip);
    button->setFocusPolicy(Qt::TabFocus);
    return button;
}

} // namespace

HistogramPanel::HistogramPanel(QWidget* parent)
    : PanelContent(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(4);

    controls_ = new QWidget(this);
    auto* row = new QHBoxLayout(controls_);
    row->setContentsMargins(0, 0, 0, 0);
    auto* channelLabel = new QLabel(tr("Channel:"), controls_);
    channel_ = new QComboBox(controls_);
    channel_->setObjectName(QStringLiteral("histogramChannel"));
    channelLabel->setBuddy(channel_);
    refreshButton_ = toolButton(controls_, QStringLiteral("histogramUncachedRefresh"),
                                QStringLiteral("layers.reset"), tr("Uncached Refresh"));
    row->addWidget(channelLabel);
    row->addWidget(channel_, 1);
    row->addWidget(refreshButton_);
    layout->addWidget(controls_);

    histogram_ = new HistogramView(this);
    histogram_->setObjectName(QStringLiteral("histogramPlot"));
    histogram_->setInteractive(true);
    histogram_->setMinimumHeight(80);
    histogram_->installEventFilter(this);
    warningButton_ = toolButton(histogram_, QStringLiteral("histogramCachedWarning"),
                                QStringLiteral("layercomps.warning"),
                                tr("Cached Data Warning: click for an uncached refresh"));
    warningButton_->hide();
    layout->addWidget(histogram_, 1);

    channelHost_ = new QWidget(this);
    auto* plots = new QVBoxLayout(channelHost_);
    plots->setContentsMargins(0, 0, 0, 0);
    plots->setSpacing(2);
    for (int i = 0; i < 4; ++i) {
        auto* plot = new HistogramView(channelHost_);
        plot->setObjectName(QStringLiteral("histogramChannelPlot%1").arg(i));
        plot->setMinimumHeight(40);
        plots->addWidget(plot);
        channelPlots_.append(plot);
    }
    layout->addWidget(channelHost_, 1);

    sourceRow_ = new QWidget(this);
    auto* sourceLayout = new QHBoxLayout(sourceRow_);
    sourceLayout->setContentsMargins(0, 0, 0, 0);
    auto* sourceLabel = new QLabel(tr("Source:"), sourceRow_);
    source_ = new QComboBox(sourceRow_);
    source_->setObjectName(QStringLiteral("histogramSource"));
    source_->addItems({tr("Entire Image"), tr("Selected Layer"), tr("Adjustment Composite")});
    sourceLabel->setBuddy(source_);
    sourceLayout->addWidget(sourceLabel);
    sourceLayout->addWidget(source_, 1);
    layout->addWidget(sourceRow_);

    stats_ = new HistogramStatsBlock(this);
    layout->addWidget(stats_);

    poll_ = new QTimer(this);
    poll_->setInterval(16);
    connect(poll_, &QTimer::timeout, this, [this] { poll(); });
    connect(channel_, &QComboBox::currentIndexChanged, this, [this](int) { applyChannel(); });
    connect(source_, &QComboBox::currentIndexChanged, this, [this](int) { refresh(); });
    connect(refreshButton_, &QToolButton::clicked, this, [this] { uncachedRefresh(); });
    connect(warningButton_, &QToolButton::clicked, this, [this] { uncachedRefresh(); });
    connect(histogram_, &HistogramView::uncachedRefreshRequested, this,
            [this] { uncachedRefresh(); });
    connect(histogram_, &HistogramView::pointerChanged, this, [this](int first, int last) {
        first_ = first;
        last_ = last;
        updateStats();
    });
    layoutForView();
}

HistogramPanel::~HistogramPanel() = default;

void HistogramPanel::setView(PictureView* view)
{
    // A range kept across edits follows the new bins; another document's
    // levels mean nothing here.
    if (view != view_.data()) {
        histogram_->resetPointer();
    }
    view_ = view;
    refresh();
}

void HistogramPanel::refreshContent()
{
    rebuildChannels();
    updateSource();
    start(false);
}

void HistogramPanel::uncachedRefresh()
{
    start(true);
}

void HistogramPanel::activeLayerChanged()
{
    const bool followsLayer = effectiveSource() != 0;
    updateSource();
    if (followsLayer) {
        start(false);
    }
}

int HistogramPanel::effectiveSource() const
{
    return source_->isVisibleTo(this) ? source_->currentIndex() : 0;
}

void HistogramPanel::start(bool uncached)
{
    if (!view_ || !view_->has_document()) {
        poll_->stop();
        clearData();
        return;
    }
    ticket_ = histogram_start(*view_, effectiveSource(), uncached);
    poll_->start();
}

void HistogramPanel::poll()
{
    if (!view_) {
        poll_->stop();
        clearData();
        return;
    }
    const auto taken = histogram_take(*view_, ticket_);
    if (taken.empty()) {
        return;
    }
    poll_->stop();
    // A superseded or stale read: the change that made it stale schedules the
    // next refresh.
    if (taken.size() < 4) {
        return;
    }
    land(QVector<quint64>(taken.begin(), taken.end()));
}

void HistogramPanel::land(const QVector<quint64>& data)
{
    if (data.size() < 5) {
        return;
    }
    levels_ = int(data[0]);
    const int planes = colorPlaneCount() + int(data[1]);
    pixels_ = data[2];
    cacheLevel_ = int(data[3]);
    previewActive_ = data[4] != 0;
    planes_.resize(planes);
    for (int plane = 0; plane < planes; ++plane) {
        const qsizetype offset = 5 + qsizetype(plane) * levels_;
        planes_[plane] = data.mid(offset, levels_);
    }
    originalPlanes_.clear();
    if (previewActive_) {
        const qsizetype base = 5 + qsizetype(planes) * levels_;
        if (data.size() >= base + qsizetype(planes) * levels_) {
            originalPlanes_.resize(planes);
            for (int plane = 0; plane < planes; ++plane) {
                originalPlanes_[plane] = data.mid(base + qsizetype(plane) * levels_, levels_);
            }
        } else {
            previewActive_ = false;
        }
    }
    warningButton_->setVisible(cacheLevel_ > 1);
    placeWarning();
    applyChannel();
}

void HistogramPanel::clearData()
{
    levels_ = 0;
    pixels_ = 0;
    cacheLevel_ = 0;
    planes_.clear();
    originalPlanes_.clear();
    previewActive_ = false;
    warningButton_->hide();
    histogram_->clear();
    for (HistogramView* plot : channelPlots_) {
        plot->clear();
    }
    stats_->clear();
}

bool HistogramPanel::grayscale() const
{
    return documentMode_ == QStringLiteral("grayscale");
}

bool HistogramPanel::cmyk() const
{
    return documentMode_ == QStringLiteral("cmyk");
}

bool HistogramPanel::lab() const
{
    return documentMode_ == QStringLiteral("lab");
}

int HistogramPanel::colorPlaneCount() const
{
    if (cmyk()) {
        return 5;
    }
    return lab() ? 3 : 4;
}

int HistogramPanel::compositePlaneCount() const
{
    return cmyk() ? 4 : 3;
}

void HistogramPanel::rebuildChannels()
{
    QString mode;
    QStringList extras;
    if (view_ && view_->has_document()) {
        mode = channels_mode(*view_);
        for (const QString& name : channels_alpha_names(*view_)) {
            extras.append(name);
        }
    }
    if (mode == documentMode_ && extras == extraNames_ && channel_->count() > 0) {
        return;
    }
    const QVariant kept = mode == documentMode_ ? channel_->currentData() : QVariant();
    documentMode_ = mode;
    extraNames_ = extras;
    const QSignalBlocker blocker(channel_);
    channel_->clear();
    if (grayscale()) {
        channel_->addItem(tr("Gray"), 0);
    } else if (cmyk()) {
        channel_->addItem(tr("Composite"), RgbComposite);
        channel_->addItem(tr("Cyan"), 0);
        channel_->addItem(tr("Magenta"), 1);
        channel_->addItem(tr("Yellow"), 2);
        channel_->addItem(tr("Black"), 3);
        channel_->addItem(tr("Luminosity"), 4);
        channel_->addItem(tr("Colors"), Colors);
    } else if (lab()) {
        channel_->addItem(tr("Lightness"), 0);
        channel_->addItem(tr("a"), 1);
        channel_->addItem(tr("b"), 2);
    } else {
        channel_->addItem(tr("RGB"), RgbComposite);
        channel_->addItem(tr("Red"), 0);
        channel_->addItem(tr("Green"), 1);
        channel_->addItem(tr("Blue"), 2);
        channel_->addItem(tr("Luminosity"), 3);
        channel_->addItem(tr("Colors"), Colors);
    }
    for (int i = 0; i < extras.size(); ++i) {
        channel_->addItem(extras.at(i), colorPlaneCount() + i);
    }
    const int fallback = grayscale() ? 0 : lab() ? 0 : Colors;
    const int index = kept.isValid() ? channel_->findData(kept) : -1;
    channel_->setCurrentIndex(index >= 0 ? index : channel_->findData(fallback));
}

void HistogramPanel::updateSource()
{
    const bool layered = view_ && view_->has_document() && view_->layer_count() > 1;
    bool adjustment = false;
    if (layered) {
        const QString path = view_->active_layer_path();
        adjustment = !path.isEmpty()
                     && layer_kind_path(*view_, path) == QStringLiteral("adjustment");
    }
    if (auto* model = qobject_cast<QStandardItemModel*>(source_->model())) {
        if (QStandardItem* item = model->item(2)) {
            item->setEnabled(adjustment);
        }
    }
    const QSignalBlocker blocker(source_);
    if (!layered || (source_->currentIndex() == 2 && !adjustment)) {
        source_->setCurrentIndex(0);
    }
    sourceRow_->setVisible(mode_ != ViewMode::Compact && layered);
}

void HistogramPanel::setViewMode(ViewMode mode)
{
    if (mode == mode_) {
        return;
    }
    const int before = effectiveSource();
    mode_ = mode;
    layoutForView();
    updateSource();
    applyChannel();
    // Compact View hides the Source menu and reads Entire Image.
    if (effectiveSource() != before) {
        start(false);
    }
}

void HistogramPanel::setShowStatistics(bool show)
{
    showStats_ = show;
    layoutForView();
}

void HistogramPanel::setShowChannelsInColor(bool show)
{
    showColor_ = show;
    applyChannel();
}

void HistogramPanel::layoutForView()
{
    const bool expanded = mode_ != ViewMode::Compact;
    controls_->setVisible(expanded);
    channelHost_->setVisible(mode_ == ViewMode::AllChannels);
    stats_->setVisible(expanded && showStats_);
    sourceRow_->setVisible(expanded && view_ && view_->has_document()
                           && view_->layer_count() > 1);
}

int HistogramPanel::channelCode() const
{
    const QVariant data = channel_->currentData();
    return data.isValid() ? data.toInt() : (grayscale() || lab() ? 0 : Colors);
}

QVector<quint32> HistogramPanel::display(const QVector<quint64>& bins) const
{
    QVector<quint32> out(256, 0);
    const int per = std::max(1, int(bins.size()) / 256);
    for (int i = 0; i < bins.size(); ++i) {
        const int level = std::min(255, i / per);
        out[level] = quint32(std::min<quint64>(quint64(out[level]) + bins[i], 0xFFFFFFFFu));
    }
    return out;
}

QVector<quint64> HistogramPanel::composite() const
{
    QVector<quint64> sum(levels_, 0);
    const int count = std::min(compositePlaneCount(), int(planes_.size()));
    for (int plane = 0; plane < count; ++plane) {
        for (int i = 0; i < levels_; ++i) {
            sum[i] += planes_[plane][i];
        }
    }
    return sum;
}

QVector<quint64> HistogramPanel::originalComposite() const
{
    QVector<quint64> sum(levels_, 0);
    const int count = std::min(compositePlaneCount(), int(originalPlanes_.size()));
    for (int plane = 0; plane < count; ++plane) {
        for (int i = 0; i < levels_; ++i) {
            sum[i] += originalPlanes_[plane][i];
        }
    }
    return sum;
}

bool HistogramPanel::hasPreview() const
{
    return previewActive_ && originalPlanes_.size() == planes_.size()
           && originalPlanes_.size() >= colorPlaneCount();
}

QColor HistogramPanel::channelHue(int plane) const
{
    if (cmyk()) {
        return plane >= 0 && plane < 4 ? kCmykHues[plane] : kNeutral;
    }
    if (!grayscale() && !lab() && plane >= 0 && plane < 3) {
        return kHues[plane];
    }
    return kNeutral;
}

QColor HistogramPanel::planeColor(int plane) const
{
    return showColor_ ? channelHue(plane) : kNeutral;
}

void HistogramPanel::applyChannel()
{
    if (planes_.size() < colorPlaneCount()) {
        histogram_->clear();
        for (HistogramView* plot : channelPlots_) {
            plot->clear();
        }
        stats_->clear();
        return;
    }
    const int code = channelCode();
    const bool preview = hasPreview();
    QVector<HistogramView::Series> top;
    if (code == Colors) {
        const int count = std::min(compositePlaneCount(), int(planes_.size()));
        for (int plane = 0; plane < count; ++plane) {
            top.append({display(planes_[plane]), channelHue(plane)});
        }
        if (preview) {
            for (int plane = 0; plane < count && plane < originalPlanes_.size(); ++plane) {
                QColor dim = channelHue(plane);
                dim.setAlpha(130);
                top.append({display(originalPlanes_[plane]), dim, true});
            }
        }
    } else if (code == RgbComposite) {
        top.append({display(composite()), kNeutral});
        if (preview) {
            top.append({display(originalComposite()), kOriginal, true});
        }
    } else if (code >= 0 && code < planes_.size()) {
        top.append({display(planes_[code]), planeColor(code)});
        if (preview && code < originalPlanes_.size()) {
            top.append({display(originalPlanes_[code]), kOriginal, true});
        }
    }
    histogram_->setSeries(top);
    const int colorPlanes = grayscale() ? 1 : cmyk() ? 4 : 3;
    for (int plot = 0; plot < channelPlots_.size(); ++plot) {
        HistogramView* view = channelPlots_[plot];
        view->setVisible(plot < colorPlanes);
        if (plot < colorPlanes) {
            QVector<HistogramView::Series> series{
                {display(planes_[plot]), planeColor(plot)}};
            if (preview && plot < originalPlanes_.size()) {
                series.append({display(originalPlanes_[plot]), kOriginal, true});
            }
            view->setSeries(series);
        }
    }
    updateStats();
}

void HistogramPanel::updateStats()
{
    if (planes_.size() < colorPlaneCount() || levels_ <= 0) {
        stats_->clear();
        return;
    }
    const int code = channelCode();
    const bool summed = code == RgbComposite || code == Colors;
    const QVector<quint64> bins = summed ? composite() : planes_.value(code);
    if (bins.size() != levels_) {
        stats_->clear();
        return;
    }
    const auto values = histogram_stats(
        ::rust::Slice<const std::uint64_t>(reinterpret_cast<const std::uint64_t*>(bins.constData()),
                                         size_t(bins.size())), summed ? double(compositePlaneCount()) : 1.0,
        first_, last_);
    stats_->setStats(QVector<double>(values.begin(), values.end()), first_, last_, cacheLevel_,
                     levels_ > 256);
}

void HistogramPanel::placeWarning()
{
    const QSize size = warningButton_->sizeHint();
    warningButton_->move(histogram_->width() - size.width() - 2, 2);
    warningButton_->raise();
}

bool HistogramPanel::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == histogram_ && event->type() == QEvent::Resize) {
        placeWarning();
    }
    return QWidget::eventFilter(watched, event);
}

void HistogramPanel::updatePanelMenu(QMenu* menu)
{
    const auto label = [](const char* text) {
        return QCoreApplication::translate("PicturaUi", text);
    };
    const QString compact = label("Compact View");
    const QString expanded = label("Expanded View");
    const QString all = label("All Channels View");
    for (QAction* action : menu->actions()) {
        const QString text = action->text();
        const auto bind = [&](auto&& run) {
            action->setEnabled(true);
            action->setToolTip(QString());
            if (!action->property("histogramBound").toBool()) {
                action->setProperty("histogramBound", true);
                connect(action, &QAction::triggered, this, run);
            }
        };
        if (text == label("Uncached Refresh")) {
            bind([this] { uncachedRefresh(); });
        } else if (text == compact || text == expanded || text == all) {
            const ViewMode mode = text == compact    ? ViewMode::Compact
                                  : text == expanded ? ViewMode::Expanded
                                                     : ViewMode::AllChannels;
            action->setCheckable(true);
            action->setChecked(mode_ == mode);
            bind([this, mode] { setViewMode(mode); });
        } else if (text == label("Show Channels In Color")) {
            action->setCheckable(true);
            action->setChecked(showColor_);
            bind([this, action] { setShowChannelsInColor(action->isChecked()); });
        } else if (text == label("Show Statistics")) {
            action->setCheckable(true);
            action->setChecked(showStats_);
            bind([this, action] { setShowStatistics(action->isChecked()); });
        }
    }
}

void HistogramPanel::resetForTest()
{
    mode_ = ViewMode::Compact;
    showStats_ = true;
    showColor_ = false;
    first_ = last_ = -1;
    {
        const QSignalBlocker channels(channel_);
        const QSignalBlocker sources(source_);
        channel_->clear();
        source_->setCurrentIndex(0);
    }
    layoutForView();
}

int HistogramPanel::channelIndexForTest() const { return channel_->currentIndex(); }

QString HistogramPanel::channelLabelForTest() const { return channel_->currentText(); }

QStringList HistogramPanel::channelLabelsForTest() const
{
    QStringList labels;
    for (int i = 0; i < channel_->count(); ++i) {
        labels.append(channel_->itemText(i));
    }
    return labels;
}

void HistogramPanel::setChannelIndexForTest(int index) { channel_->setCurrentIndex(index); }

int HistogramPanel::seriesCountForTest() const { return histogram_->seriesCountForTest(); }

QVector<QColor> HistogramPanel::seriesColorsForTest() const
{
    QVector<QColor> colors;
    for (int i = 0; i < histogram_->seriesCountForTest(); ++i) {
        colors.append(histogram_->seriesColorForTest(i));
    }
    return colors;
}

int HistogramPanel::channelPlotCountForTest() const
{
    if (!channelHost_->isVisibleTo(this)) {
        return 0;
    }
    return int(std::count_if(channelPlots_.begin(), channelPlots_.end(),
                             [this](HistogramView* plot) { return plot->isVisibleTo(this); }));
}

QColor HistogramPanel::channelPlotColorForTest(int plot) const
{
    return channelPlots_.value(plot) ? channelPlots_[plot]->seriesColorForTest(0) : QColor();
}

quint32 HistogramPanel::channelPlotBinForTest(int plot, int level) const
{
    return channelPlots_.value(plot) ? channelPlots_[plot]->binForTest(level) : 0;
}

quint32 HistogramPanel::topBinForTest(int level) const { return histogram_->binForTest(level); }

quint64 HistogramPanel::binForTest(int plane, int level) const
{
    if (plane < 0 || plane >= planes_.size() || level < 0 || level > 255) {
        return 0;
    }
    return display(planes_[plane]).value(level);
}

quint64 HistogramPanel::originalBinForTest(int plane, int level) const
{
    if (!hasPreview() || plane < 0 || plane >= originalPlanes_.size() || level < 0
        || level > 255) {
        return 0;
    }
    return display(originalPlanes_[plane]).value(level);
}

bool HistogramPanel::controlsVisibleForTest() const { return controls_->isVisibleTo(this); }

bool HistogramPanel::sourceVisibleForTest() const { return sourceRow_->isVisibleTo(this); }

bool HistogramPanel::statisticsVisibleForTest() const { return stats_->isVisibleTo(this); }

bool HistogramPanel::warningVisibleForTest() const { return warningButton_->isVisibleTo(this); }

int HistogramPanel::sourceIndexForTest() const { return source_->currentIndex(); }

void HistogramPanel::setSourceIndexForTest(int index) { source_->setCurrentIndex(index); }

bool HistogramPanel::sourceEnabledForTest(int index) const
{
    const auto* model = qobject_cast<const QStandardItemModel*>(source_->model());
    const QStandardItem* item = model ? model->item(index) : nullptr;
    return item && item->isEnabled();
}

QString HistogramPanel::statForTest(HistogramStatsBlock::Field field) const
{
    return stats_->valueForTest(field);
}

bool HistogramPanel::waitForTest(int timeoutMs)
{
    QElapsedTimer timer;
    timer.start();
    while (poll_->isActive()) {
        if (timer.elapsed() > timeoutMs) {
            return false;
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }
    return true;
}

} // namespace pictura

#include "moc_histogram_panel.cpp"
