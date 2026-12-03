#include "vp_preview_merge.h"
#include "filter_workspace_profile.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <limits>
#include <list>
#include <mutex>
#include <thread>
#include <utility>

namespace pictura {

struct VpPreviewMerge::State {
    std::atomic_bool cancelled{false};
    std::atomic_bool done{false};
    std::atomic_bool joined{false};
    bool failed = false;
    bool joinerStarted = false; // Accessed only by the UI thread.
    std::shared_ptr<std::thread> worker;
    QImage result;
};

namespace {

// The active canvas and its cleanup timer access this list only on the UI thread.
std::list<std::shared_ptr<VpPreviewMerge::State>>& retired()
{
    static auto* list = new std::list<std::shared_ptr<VpPreviewMerge::State>>();
    return *list;
}

struct ImageRetire {
    std::mutex mutex;
    QImage image;
    std::atomic_bool done{false};
    bool started = false; // Accessed only by the UI thread.
};

std::list<std::shared_ptr<ImageRetire>>& retiredImages()
{
    static auto* list = new std::list<std::shared_ptr<ImageRetire>>();
    return *list;
}

bool failNextImageRetire = false; // UI-thread test seam.
std::atomic_bool holdWorker{false};
std::atomic_bool workerHeld{false};

void startImageRetire(const std::shared_ptr<ImageRetire>& entry)
{
    if (entry->started) { return; }
    if (failNextImageRetire) { failNextImageRetire = false; return; }
    try {
        std::thread([entry] {
            {
                QImage image;
                {
                    std::lock_guard lock(entry->mutex);
                    image.swap(entry->image);
                }
            }
            entry->done.store(true, std::memory_order_release);
        }).detach();
        entry->started = true;
    } catch (...) {
        // The UI timer retries without freeing the image on the UI thread.
    }
}

void startJoiner(const std::shared_ptr<VpPreviewMerge::State>& state)
{
    if (!state || state->joinerStarted) { return; }
    try {
        std::thread([state] {
            state->worker->join();
            state->joined.store(true, std::memory_order_release);
        }).detach();
        state->joinerStarted = true;
    } catch (...) {
        // The UI timer retries without joining the worker on the UI thread.
    }
}

} // namespace

VpPreviewMerge::VpPreviewMerge() = default;
VpPreviewMerge::~VpPreviewMerge() { retire(); }

void VpPreviewMerge::retire()
{
    cancel();
    if (state_ && !state_->joined.load(std::memory_order_acquire)) {
        retired().push_back(state_);
    }
    if (state_ && state_->joined.load(std::memory_order_acquire)) {
        retireImage(std::move(state_->result));
    }
    state_.reset();
}

bool VpPreviewMerge::start(const QImage& base, const QImage& patch, const QRect& rect)
{
    if (state_ || base.isNull() || patch.isNull() || rect.isEmpty() ||
        base.format() != QImage::Format_RGBA8888 || patch.format() != QImage::Format_RGBA8888 ||
        base.width() > std::numeric_limits<int>::max() / 4 ||
        patch.size() != rect.size() || !base.rect().contains(rect)) {
        return false;
    }
    auto state = std::make_shared<State>();
    try {
        state->worker = std::make_shared<std::thread>([state, base, patch, rect]() mutable {
            {
                QImage source = std::move(base);
                QImage delta = std::move(patch);
                FilterWorkspaceStage profile("vp-preview-merge", source.sizeInBytes(), delta.sizeInBytes());
                qint64 outputBytes = 0;
                try {
                    QImage out(source.size(), QImage::Format_RGBA8888);
                    if (out.isNull()) {
                        state->failed = true;
                    } else {
                        outputBytes = out.sizeInBytes();
                        const int bytes = source.width() * 4;
                        for (int y = 0; y < source.height() && !state->cancelled.load(); ++y) {
                            const uchar* src = source.constScanLine(y);
                            uchar* dst = out.scanLine(y);
                            for (int x = 0; x < bytes && !state->cancelled.load(); x += 4096) {
                                const int count = std::min(4096, bytes - x);
                                std::memcpy(dst + x, src + x, static_cast<size_t>(count));
                                if (y == 0 && x == 0 && FilterWorkspaceCancellation::armed()) {
                                    FilterWorkspaceCancellation::requestMerge(state->cancelled, count);
                                }
                                if (holdWorker.load(std::memory_order_acquire)) {
                                    workerHeld.store(true, std::memory_order_release);
                                    while (holdWorker.load(std::memory_order_acquire)) { std::this_thread::yield(); }
                                }
                            }
                        }
                        const int patchBytes = delta.width() * 4;
                        for (int y = 0; y < delta.height() && !state->cancelled.load(); ++y) {
                            const uchar* src = delta.constScanLine(y);
                            uchar* dst = out.scanLine(rect.y() + y) + rect.x() * 4;
                            for (int x = 0; x < patchBytes && !state->cancelled.load(); x += 4096) {
                                std::memcpy(dst + x, src + x, static_cast<size_t>(std::min(4096, patchBytes - x)));
                            }
                        }
                        if (!state->cancelled.load()) { state->result = std::move(out); }
                    }
                } catch (...) {
                    state->failed = true;
                }
                const char* status = "cancelled";
                if (state->failed) {
                    status = "failed";
                } else if (!state->result.isNull()) {
                    status = "completed";
                }
                profile.setMergeResult(status, outputBytes);
            }
            state->done.store(true, std::memory_order_release);
        });
    } catch (...) {
        return false;
    }
    state_ = std::move(state);
    startJoiner(state_);
    return true;
}

void VpPreviewMerge::cancel()
{
    if (state_) { state_->cancelled.store(true); }
}

bool VpPreviewMerge::busy() const { return bool(state_); }

bool VpPreviewMerge::finished() const
{
    startJoiner(state_);
    return state_ && state_->joined.load(std::memory_order_acquire);
}

bool VpPreviewMerge::computedForTest() const
{
    return state_ && state_->done.load(std::memory_order_acquire);
}

QImage VpPreviewMerge::take(bool* failed)
{
    if (!finished()) { return {}; }
    const bool bad = state_->failed;
    QImage result;
    if (state_->cancelled.load()) { retireImage(std::move(state_->result)); }
    else { result = std::move(state_->result); }
    state_.reset();
    if (failed) { *failed = bad; }
    return result;
}

void VpPreviewMerge::retireImage(QImage image)
{
    if (image.isNull()) { return; }
    auto entry = std::make_shared<ImageRetire>();
    entry->image = std::move(image);
    retiredImages().push_back(entry);
    startImageRetire(entry);
}

void VpPreviewMerge::failNextImageRetireForTest() { failNextImageRetire = true; }

std::size_t VpPreviewMerge::retiredImageCountForTest() { return retiredImages().size(); }
void VpPreviewMerge::holdWorkerForTest() { workerHeld.store(false); holdWorker.store(true); }
bool VpPreviewMerge::workerHeldForTest() { return workerHeld.load(std::memory_order_acquire); }
void VpPreviewMerge::releaseWorkerForTest() { holdWorker.store(false, std::memory_order_release); }

bool VpPreviewMerge::readyForMerge()
{
    reap();
    return retired().empty();
}

bool VpPreviewMerge::reap()
{
    auto& list = retired();
    const size_t count = std::min<size_t>(32, list.size());
    for (size_t i = 0; i < count; ++i) {
        auto it = list.begin();
        startJoiner(*it);
        if ((*it)->joined.load(std::memory_order_acquire)) {
            retireImage(std::move((*it)->result));
            list.erase(it);
        } else {
            list.splice(list.end(), list, it);
        }
    }
    auto& images = retiredImages();
    const size_t imageCount = std::min<size_t>(32, images.size());
    for (size_t i = 0; i < imageCount; ++i) {
        auto it = images.begin();
        startImageRetire(*it);
        if ((*it)->done.load(std::memory_order_acquire)) { images.erase(it); }
        else { images.splice(images.end(), images, it); }
    }
    return list.empty() && images.empty();
}

} // namespace pictura
