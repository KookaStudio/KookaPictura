#include "save_for_web_dialog.h"

#include "save_for_web_color_table.h"

#include <QtCore/QBuffer>
#include <QtCore/QDataStream>
#include <QtCore/QItemSelectionModel>
#include <QtCore/QPromise>
#include <QtCore/QThreadPool>
#include <QtCore/QTimer>
#include <QtGui/QImageReader>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QPalette>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QTabBar>
#include <QtWidgets/QVBoxLayout>

#include <algorithm>
#include <memory>
#include <utility>

namespace pictura {

namespace {

constexpr int previewEdge = 640;
constexpr int cacheEntries = 8;
constexpr qint64 inlinePreviewPixels = 64 * 64;

bool indexedFormat(int format)
{
    return format == SaveForWebDialog::Gif || format == SaveForWebDialog::Png8;
}

QByteArray previewOptions(const WebSettings& settings)
{
    QByteArray key;
    QDataStream out(&key, QIODevice::WriteOnly);
    out << settings.format << settings.reduction << settings.colors
        << settings.dither << settings.ditherAmount << settings.webSnap
        << settings.transparency << settings.mappedTransparency << settings.interlaced
        << settings.matte << settings.quality << settings.progressive << settings.optimizedJpeg
        << settings.pngTransparency << settings.wbmpDither << settings.wbmpAmount
        << settings.locked << settings.custom
        << (settings.packed.isEmpty() ? quint64(0) : settings.packedRevision);
    return key;
}

QString sizeText(qsizetype bytes)
{
    if (bytes < 1024) {
        return QStringLiteral("%1 bytes").arg(bytes);
    }
    return QStringLiteral("%1K").arg(double(bytes) / 1024.0, 0, 'f', 1);
}

QImage scaledForDisplay(const QImage& image)
{
    if (image.width() <= previewEdge && image.height() <= previewEdge) {
        return image;
    }
    return image.scaled(previewEdge, previewEdge, Qt::KeepAspectRatio, Qt::SmoothTransformation);
}

QImage decodeWbmp(const QByteArray& data, const QSize& size)
{
    QImage out(size, QImage::Format_RGB32);
    if (out.isNull()) {
        return {};
    }
    qsizetype start = 2;
    for (int skip = 0; skip < 2; ++skip) {
        while (start < data.size() && (quint8(data[start]) & 0x80)) {
            ++start;
        }
        ++start;
    }
    const int row = (size.width() + 7) / 8;
    for (int y = 0; y < size.height(); ++y) {
        auto* line = reinterpret_cast<QRgb*>(out.scanLine(y));
        for (int x = 0; x < size.width(); ++x) {
            const qsizetype at = start + qsizetype(y) * row + x / 8;
            const bool white = at < data.size() && (quint8(data[at]) & (0x80 >> (x % 8)));
            line[x] = white ? qRgb(255, 255, 255) : qRgb(0, 0, 0);
        }
    }
    return out;
}

} // namespace

class WebPreviewPane : public QLabel {
public:
    using QLabel::QLabel;

    void present(const QImage& image, bool active)
    {
        image_ = image;
        active_ = active;
        update();
    }

    void setSlices(const QSize& size, QList<QRect> outlines, QList<QRect> selection)
    {
        documentSize_ = size;
        outlines_ = std::move(outlines);
        selection_ = std::move(selection);
        update();
    }

    QPointF documentPoint(const QPoint& pos) const
    {
        const QRect draw = imageRect();
        if (draw.isEmpty() || !draw.contains(pos)) {
            return {-1, -1};
        }
        return {double(pos.x() - draw.x()) * documentSize_.width() / draw.width(),
                double(pos.y() - draw.y()) * documentSize_.height() / draw.height()};
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.fillRect(rect(), palette().base());
        const QRect draw = imageRect();
        if (!draw.isEmpty()) {
            painter.setRenderHint(QPainter::SmoothPixmapTransform);
            painter.drawImage(draw, image_);
            if (!documentSize_.isEmpty()) {
                painter.save();
                painter.setClipRect(draw);
                painter.translate(draw.topLeft());
                painter.scale(double(draw.width()) / documentSize_.width(),
                              double(draw.height()) / documentSize_.height());
                QPen borders(palette().mid().color(), 0, Qt::DashLine);
                painter.setPen(borders);
                for (const QRect& outline : outlines_) {
                    painter.drawRect(QRectF(outline));
                }
                QPen highlight(palette().highlight().color(), 2);
                highlight.setCosmetic(true);
                painter.setPen(highlight);
                for (const QRect& selected : selection_) {
                    painter.drawRect(QRectF(selected));
                }
                painter.restore();
            }
        }
        painter.setPen(QPen(active_ ? palette().highlight().color() : palette().mid().color(),
                            active_ ? 2 : 1));
        painter.drawRect(rect().adjusted(1, 1, -2, -2));
    }

private:
    QRect imageRect() const
    {
        if (image_.isNull() || width() < 4 || height() < 4) {
            return {};
        }
        const QSize shown = image_.size().scaled(size() - QSize(4, 4), Qt::KeepAspectRatio);
        return {QPoint((width() - shown.width()) / 2, (height() - shown.height()) / 2), shown};
    }

    QImage image_;
    QSize documentSize_;
    QList<QRect> outlines_;
    QList<QRect> selection_;
    bool active_ = false;
};

void SaveForWebDialog::buildPreviewPanes(QVBoxLayout* layout)
{
    auto* panes = new QGridLayout;
    for (int pane = 0; pane < 4; ++pane) {
        auto* column = new QVBoxLayout;
        auto* view = new WebPreviewPane(this);
        const auto name = pane == 0 ? QStringLiteral("saveForWebOriginal")
            : pane == 1 ? QStringLiteral("saveForWebOptimized")
                        : QStringLiteral("saveForWebPane%1").arg(pane + 1);
        view->setObjectName(name);
        view->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        view->setMinimumSize(150, 150);
        view->installEventFilter(this);
        auto* info = new QLabel(this);
        info->setObjectName(name + QStringLiteral("Info"));
        info->setMargin(3);
        column->addWidget(view, 1);
        column->addWidget(info);
        panes->addLayout(column, pane / 2, pane % 2);
        views_.append(view);
        infos_.append(info);
    }
    layout->addLayout(panes, 1);
}

void SaveForWebDialog::setupPreviewJob()
{
    previewTimer_ = new QTimer(this);
    previewTimer_->setSingleShot(true);
    previewTimer_->setInterval(30);
    connect(previewTimer_, &QTimer::timeout, this, &SaveForWebDialog::startPreviewJob);
    previewJob_ = new QFutureWatcher<QList<PreviewResult>>(this);
    connect(previewJob_, &QFutureWatcher<QList<PreviewResult>>::finished, this, [this] {
        runningPreviews_.clear();
        if (previewJob_->future().resultCount() > 0) {
            for (auto& result : previewJob_->result()) {
                storePreview(std::move(result));
            }
        }
        refreshPreview();
    });
}

SaveForWebDialog::~SaveForWebDialog()
{
    if (previewJob_) {
        previewJob_->cancel();
    }
}

bool SaveForWebDialog::PreviewKey::operator==(const PreviewKey& other) const
{
    return outputSize == other.outputSize && bounds == other.bounds && options == other.options
        && interpolation == other.interpolation && metadataLevel == other.metadataLevel;
}

SaveForWebDialog::PreviewInput SaveForWebDialog::previewInput(int pane) const
{
    const QSize size(width_->value(), height_->value());
    const int interpolation = resample_->currentIndex();
    if (pane == 0) {
        WebSettings original;
        original.format = -1;
        return {{size, QRect(QPoint(), size), {}, interpolation, -1}, original};
    }
    WebSettings settings = previewSettings(pane);
    return {{size, optimizationBounds(size), previewOptions(settings), interpolation,
             metadataLevel_}, std::move(settings)};
}

const SaveForWebDialog::PreviewResult* SaveForWebDialog::cachedPreview(const PreviewKey& key) const
{
    const auto found = std::find_if(previewCache_.cbegin(), previewCache_.cend(),
                                    [&key](const auto& entry) { return entry.key == key; });
    return found == previewCache_.cend() ? nullptr : &*found;
}

void SaveForWebDialog::storePreview(PreviewResult result)
{
    if (cachedPreview(result.key)) {
        return;
    }
    previewCache_.append(std::move(result));
    if (previewCache_.size() > cacheEntries) {
        previewCache_.removeFirst();
    }
}

SaveForWebDialog::PreviewResult SaveForWebDialog::renderPreview(const QImage& image,
                                                               const WebMetadata& metadata,
                                                               const PreviewInput& input)
{
    PreviewResult result;
    result.key = input.key;
    if (input.settings.format < 0) {
        result.image = scaledForDisplay(image);
        return result;
    }

    const QImage crop = input.key.bounds == image.rect() ? image : image.copy(input.key.bounds);
    if (crop.isNull()) {
        return result;
    }
    QByteArray encoded;
    if (indexedFormat(input.settings.format)) {
        const QByteArray packed = quantizeWebImage(crop, input.settings);
        result.palette = paletteFromPacked(packed);
        encoded = encodeIndexedWebImage(packed, crop.size(), input.settings);
        result.image = scaledForDisplay(indexedImageFromPacked(packed, crop.size()));
    } else {
        encoded = encodeWebImage(crop, input.settings);
        if (input.settings.format == Wbmp) {
            result.image = scaledForDisplay(decodeWbmp(encoded, crop.size()));
        } else {
            QBuffer buffer(&encoded);
            buffer.open(QIODevice::ReadOnly);
            QImageReader decoder(&buffer);
            if (crop.width() > previewEdge || crop.height() > previewEdge) {
                decoder.setScaledSize(crop.size().scaled(previewEdge, previewEdge,
                                                         Qt::KeepAspectRatio));
            }
            result.image = decoder.read();
        }
    }
    result.bytes = embedWebMetadata(encoded, webSuffix(input.settings),
                                    metadata, input.key.metadataLevel).size();
    return result;
}

void SaveForWebDialog::refreshPreview()
{
    const int tab = tabs_->currentIndex();
    const auto visible = [tab](int pane) {
        return tab == 0 ? pane == 0 : tab == 1 ? pane == 1 : tab == 2 ? pane < 2 : true;
    };
    QList<PreviewInput> missing;
    const bool indexed = indexedFormat(currentSettings(activePane_).format);
    const QSize requested(width_->value(), height_->value());
    const bool small = qint64(requested.width()) * requested.height() <= inlinePreviewPixels
        && qint64(original_.width()) * original_.height() <= inlinePreviewPixels;
    const auto lookup = [&](int pane) {
        const auto input = previewInput(pane);
        if (const auto* result = cachedPreview(input.key)) {
            return result;
        }
        if (small) {
            storePreview(renderPreview(sized(), rawMetadata_, input));
            return cachedPreview(input.key);
        }
        const auto duplicate = std::any_of(missing.cbegin(), missing.cend(),
            [&input](const PreviewInput& entry) { return entry.key == input.key; });
        if (!duplicate) {
            missing.append(input);
        }
        return static_cast<const PreviewResult*>(nullptr);
    };
    for (int pane = 0; pane < 4; ++pane) {
        views_[pane]->setVisible(visible(pane));
        infos_[pane]->setVisible(visible(pane));
        if (!visible(pane)) {
            continue;
        }
        const auto* result = lookup(pane);
        views_[pane]->present(result ? result->image : QImage(), pane == activePane_);
        QString info;
        if (!result) {
            info = tr("Updating preview…");
        } else if (result->image.isNull()) {
            info = tr("Preview unavailable");
        } else if (pane == 0) {
            info = tr("Original\n%1 x %2").arg(requested.width()).arg(requested.height());
        } else {
            const double seconds = result->bytes * 8.0 / 56600.0;
            info = tr("%1\n%2\n%3 sec @ 56.6 Kbps")
                .arg(formatName(currentSettings(pane).format), sizeText(result->bytes))
                .arg(qMax(1, qRound(seconds)));
        }
        infos_[pane]->setText(info);
    }

    if (visible(0)) {
        QList<QRect> outlines;
        QList<QRect> selected;
        const auto rows = selectedRows();
        for (int row = 0; row < exportSlices_.size(); ++row) {
            const QRect rect = scaledSlice(exportSlices_[row], requested);
            outlines.append(rect);
            if (rows.contains(row)) {
                selected.append(rect);
            }
        }
        views_[0]->setSlices(requested, std::move(outlines), std::move(selected));
    }

    if (indexed) {
        const auto* result = lookup(activePane_);
        const auto palette = result ? result->palette : QVector<QRgb>();
        if (colorTable_->colors() != palette) {
            colorTable_->setColors(palette);
        }
        colorTable_->setEnabled(result && !palette.isEmpty());
    }

    missingPreviews_ = std::move(missing);
    if (missingPreviews_.isEmpty()) {
        previewTimer_->stop();
        return;
    }
    if (!runningPreviews_.isEmpty()) {
        if (std::any_of(missingPreviews_.cbegin(), missingPreviews_.cend(),
                [this](const PreviewInput& input) { return !runningPreviews_.contains(input.key); })) {
            previewJob_->cancel();
        }
        return;
    }
    previewTimer_->start();
}

void SaveForWebDialog::startPreviewJob()
{
    if (missingPreviews_.isEmpty() || !runningPreviews_.isEmpty()) {
        return;
    }
    const auto inputs = missingPreviews_;
    for (const auto& input : inputs) {
        runningPreviews_.append(input.key);
    }
    auto promise = std::make_shared<QPromise<QList<PreviewResult>>>();
    promise->start();
    previewJob_->setFuture(promise->future());
    QThreadPool::globalInstance()->start([promise, source = original_, metadata = rawMetadata_, inputs] {
        QList<PreviewResult> results;
        if (!promise->isCanceled()) {
            const auto& key = inputs.first().key;
            const QImage image = source.size() == key.outputSize ? source
                : source.scaled(key.outputSize, Qt::IgnoreAspectRatio,
                    key.interpolation == 0 ? Qt::SmoothTransformation : Qt::FastTransformation)
                    .convertToFormat(QImage::Format_RGBA8888);
            for (const auto& input : inputs) {
                if (promise->isCanceled()) {
                    break;
                }
                results.append(renderPreview(image, metadata, input));
            }
            if (!promise->isCanceled()) {
                promise->addResult(std::move(results));
            }
        }
        promise->finish();
    });
}

void SaveForWebDialog::selectPreviewSlice(const QPoint& pos, Qt::KeyboardModifiers modifiers)
{
    const auto point = views_[0]->documentPoint(pos);
    if (point.x() < 0 || !sliceList_->isVisible()) {
        return;
    }
    const QSize size(width_->value(), height_->value());
    for (int row = 0; row < exportSlices_.size(); ++row) {
        if (!QRectF(scaledSlice(exportSlices_[row], size)).contains(point)) {
            continue;
        }
        sliceList_->setCurrentRow(row, modifiers.testFlag(Qt::ShiftModifier)
            ? QItemSelectionModel::Toggle : QItemSelectionModel::ClearAndSelect);
        return;
    }
}

bool SaveForWebDialog::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::MouseButtonPress) {
        const auto* mouse = static_cast<QMouseEvent*>(event);
        if (mouse->button() == Qt::LeftButton) {
            for (int pane = 0; pane < views_.size(); ++pane) {
                if (views_[pane] != watched) {
                    continue;
                }
                if (pane == 0) {
                    selectPreviewSlice(mouse->position().toPoint(), mouse->modifiers());
                } else {
                    setActivePane(pane);
                }
                break;
            }
        }
    }
    return QDialog::eventFilter(watched, event);
}

} // namespace pictura
