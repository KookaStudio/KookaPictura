#pragma once

#include <QtCore/QRect>
#include <QtGui/QImage>

#include <cstddef>
#include <memory>

namespace pictura {

class VpPreviewMerge {
public:
    struct State;

    VpPreviewMerge();
    ~VpPreviewMerge();
    VpPreviewMerge(const VpPreviewMerge&) = delete;
    VpPreviewMerge& operator=(const VpPreviewMerge&) = delete;

    bool start(const QImage& base, const QImage& patch, const QRect& rect);
    void cancel();
    void retire();
    bool busy() const;
    bool finished() const;
    bool computedForTest() const;
    QImage take(bool* failed);
    static void retireImage(QImage image);
    static void failNextImageRetireForTest();
    static std::size_t retiredImageCountForTest();
    static void holdWorkerForTest();
    static bool workerHeldForTest();
    static void releaseWorkerForTest();
    static bool readyForMerge();
    static bool reap();

private:
    std::shared_ptr<State> state_;
};

} // namespace pictura
