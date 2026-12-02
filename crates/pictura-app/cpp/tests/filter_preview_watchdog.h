#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <utility>
#include <mutex>
#include <thread>

#include "api/filters_bridge.h"

namespace pictura::test {

class WorkerWatchdog {
public:
    explicit WorkerWatchdog(std::function<void()> release,
                            std::chrono::seconds timeout = std::chrono::seconds(8))
        : release_(std::move(release)), thread_([this, timeout] {
            std::unique_lock lock(mutex_);
            if (!condition_.wait_for(lock, timeout, [this] { return done_; })) {
                fired_.store(true);
                lock.unlock();
                release_();
            }
        }) {}
    ~WorkerWatchdog()
    {
        stop();
        release_();
    }
    void stop()
    {
        {
            std::lock_guard lock(mutex_);
            done_ = true;
        }
        condition_.notify_one();
        if (thread_.joinable()) {
            thread_.join();
        }
    }
    bool fired() const { return fired_.load(); }

private:
    std::function<void()> release_;
    std::mutex mutex_;
    std::condition_variable condition_;
    bool done_ = false;
    std::atomic_bool fired_ = false;
    std::thread thread_;
};

} // namespace pictura::test
