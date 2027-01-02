#include "acr_viewport.h"
#include "api/document_bridge.h"
#include "api/view_bridge.h"

#include <QPainter>
#include <algorithm>
#include <array>
#include <cmath>

namespace pictura
{

int rawViewportLevel(QSize native, QRect frame, double dpr)
{
    if (native.isEmpty() || frame.isEmpty())
        return 0;
    // The short axis may have been rounded up to one display pixel.
    const auto zoom = native.width() >= native.height() ? double(frame.width()) / native.width()
                                                        : double(frame.height()) / native.height();
    return qMax(0, int(std::floor(-std::log2(zoom * dpr))));
}

QRect rawViewportCrop(QRect frame, QRect area, QSize level)
{
    if (frame.isEmpty() || level.isEmpty())
        return { };
    const auto visible = area.intersected(frame).translated(-frame.topLeft());
    if (visible.isEmpty())
        return { };
    const double x = double(level.width()) / frame.width();
    const double y = double(level.height()) / frame.height();
    const auto crop
        = QRectF(visible.x() * x, visible.y() * y, visible.width() * x, visible.height() * y);
    return crop.toAlignedRect().intersected(QRect(QPoint(), level));
}

QList<QRect> rawViewportCells(QRect crop, QSize level)
{
    QList<QRect> cells;
    if (crop.isEmpty())
        return cells;
    const int extent = qMax(crop.width(), crop.height());
    const int side = extent <= 128 ? 64 : extent <= 384 ? 128 : extent <= 768 ? 256 : 512;
    for (int y = crop.y() / side * side; y <= crop.bottom(); y += side)
        for (int x = crop.x() / side * side; x <= crop.right(); x += side)
            cells.append(QRect(x, y, side, side).intersected(QRect(QPoint(), level)));
    return cells;
}

struct AcrViewport::State {
    struct Tile {
        QRect rect;
        QImage pixels, display;
    };
    struct Lane {
        Lane(PictureView& view, const QString& path, bool raw)
            : worker(raw_preview_detail_new(view, path, raw))
        {
        }
        ~Lane() { raw_preview_cancel(*worker); }
        ::rust::Box<RawPreviewDetail> worker;
        QRect busy;
        quint64 generation = 0;
        void stop()
        {
            raw_preview_cancel(*worker);
            busy = { };
        }
    };
    std::array<std::unique_ptr<Lane>, 3> lanes;
    QList<Tile> cells;
    QList<QRect> required;
    QString text;
    int flags = 0, level = -1;
    int submitted = 0;
    QSize levelSize;
    QRect crop;
    bool regional = false, wholeReady = false, complete = false, failed = false;
    Tile shown;
    QSize shownSize;

    void stop()
    {
        for (auto& lane : lanes)
            lane->stop();
        cells.clear();
        required.clear();
        crop = { };
        level = -1;
        complete = false;
        wholeReady = false;
        failed = false;
    }

    bool begin(const QString& settings, int mask, int nextLevel)
    {
        if (level == nextLevel && text == settings && flags == mask)
            return !failed;
        stop();
        text = settings;
        flags = mask;
        level = nextLevel;
        const auto info = raw_preview_tile_size(*lanes.front()->worker, text, level);
        if (info.size() != 3 || info[0] <= 0 || info[1] <= 0) {
            failed = true;
            return false;
        }
        levelSize = QSize(info[0], info[1]);
        regional = info[2] != 0;
        return true;
    }

    bool need(QRect rect) const
    {
        return std::none_of(cells.cbegin(), cells.cend(),
                   [&](const Tile& tile) { return tile.rect == rect; })
            && std::none_of(
                lanes.begin(), lanes.end(), [&](const auto& lane) { return lane->busy == rect; });
    }

    void collect()
    {
        for (auto& ptr : lanes) {
            auto& lane = *ptr;
            if (lane.busy.isEmpty())
                continue;
            const int status = raw_preview_ready(*lane.worker, lane.generation);
            if (!status)
                continue;
            if (status < 0) {
                failed = true;
                return;
            }
            if (regional) {
                const auto pixels = raw_preview_image(*lane.worker);
                const auto display = (flags & 11) ? raw_preview_display(*lane.worker) : pixels;
                if (pixels.size() != lane.busy.size() || display.size() != pixels.size()) {
                    failed = true;
                    return;
                }
                cells.append(Tile { lane.busy, pixels, display });
            } else {
                wholeReady = true;
            }
            lane.busy = { };
        }
    }

    void submit()
    {
        for (auto& ptr : lanes) {
            auto& lane = *ptr;
            if (!lane.busy.isEmpty())
                continue;
            const auto next = std::find_if(
                required.cbegin(), required.cend(), [this](QRect rect) { return need(rect); });
            if (next == required.cend())
                break;
            lane.busy = *next;
            ++submitted;
            raw_preview_tile_submit(*lane.worker, text, ++lane.generation, level, next->x(),
                next->y(), next->width(), next->height(), flags);
        }
    }

    void fallback()
    {
        auto& lane = *lanes.front();
        if (!wholeReady) {
            if (lane.busy.isEmpty()) {
                lane.busy = QRect(QPoint(), levelSize);
                raw_preview_submit(*lane.worker, text, ++lane.generation, 0, level, flags);
            }
            return;
        }
        for (const auto& rect : required) {
            if (!need(rect))
                continue;
            const auto pixels = raw_preview_detail_crop(
                *lane.worker, rect.x(), rect.y(), rect.width(), rect.height());
            const auto display = (flags & 11) ? raw_preview_display_crop(*lane.worker, rect.x(),
                                                    rect.y(), rect.width(), rect.height())
                                              : pixels;
            if (pixels.size() != rect.size() || display.size() != pixels.size()) {
                failed = true;
                return;
            }
            cells.append(Tile { rect, pixels, display });
        }
    }

    QImage assemble(bool display) const
    {
        // Stitch in level pixels. One sampling transform across the composed
        // image avoids subpixel cracks and separate alpha blending at cell edges.
        QImage result(crop.size(), QImage::Format_RGBA8888);
        if (result.isNull())
            return { };
        QPainter painter(&result);
        painter.setCompositionMode(QPainter::CompositionMode_Source);
        for (const auto& tile : cells)
            painter.drawImage(
                tile.rect.topLeft() - crop.topLeft(), display ? tile.display : tile.pixels);
        painter.end();
        return result;
    }

    void advance()
    {
        collect();
        if (failed)
            return;
        if (regional)
            submit();
        else
            fallback();
        if (failed || cells.size() != required.size())
            return;
        auto pixels = assemble(false);
        auto display = (flags & 11) ? assemble(true) : pixels;
        if (pixels.isNull() || display.isNull()) {
            failed = true;
            return;
        }
        shown = Tile { crop, pixels, display };
        shownSize = levelSize;
        complete = true;
    }
};

AcrViewport::AcrViewport(PictureView& view, const QString& path, bool raw)
    : state_(std::make_unique<State>())
{
    for (auto& lane : state_->lanes)
        lane = std::make_unique<State::Lane>(view, path, raw);
    poll.setInterval(4);
    QObject::connect(&poll, &QTimer::timeout, &poll, [this] {
        state_->advance();
        if (state_->failed || state_->complete) {
            poll.stop();
            if (changed)
                changed();
        }
    });
}

AcrViewport::~AcrViewport() = default;

void AcrViewport::request(
    const QString& text, int flags, QSize native, QRect frame, QRect area, double dpr)
{
    auto& s = *state_;
    const int level = rawViewportLevel(native, frame, dpr);
    if (!s.begin(text, flags, level)) {
        poll.stop();
        return;
    }
    auto crop = rawViewportCrop(frame, area, s.levelSize);
    if (crop.isEmpty()) {
        cancel();
        return;
    }
    // Include the adjacent sample for filtering at a fractional boundary.
    if (frame.width() * dpr < s.levelSize.width() || frame.height() * dpr < s.levelSize.height())
        crop = crop.adjusted(-1, -1, 1, 1).intersected(QRect(QPoint(), s.levelSize));
    if (crop == s.crop)
        return;
    s.crop = crop;
    s.complete = false;
    s.required = rawViewportCells(crop, s.levelSize);
    s.cells.removeIf([&](const auto& tile) { return !s.required.contains(tile.rect); });
    if (s.regional) {
        for (auto& lane : s.lanes)
            if (!lane->busy.isEmpty() && !s.required.contains(lane->busy))
                lane->stop();
    }
    s.advance();
    if (s.complete || s.failed)
        poll.stop();
    else if (!poll.isActive())
        poll.start();
}

void AcrViewport::cancel()
{
    poll.stop();
    state_->stop();
}

bool AcrViewport::complete() const
{
    return state_->complete;
}
int AcrViewport::submitted() const
{
    return state_->submitted;
}
const QImage& AcrViewport::image() const
{
    return state_->shown.pixels;
}
const QImage& AcrViewport::display() const
{
    return state_->shown.display;
}
QRectF AcrViewport::target(QRect frame) const
{
    if (state_->shownSize.isEmpty())
        return { };
    const auto& rect = state_->shown.rect;
    const auto sx = double(frame.width()) / state_->shownSize.width();
    const auto sy = double(frame.height()) / state_->shownSize.height();
    return { frame.x() + rect.x() * sx, frame.y() + rect.y() * sy, rect.width() * sx,
        rect.height() * sy };
}

} // namespace pictura
