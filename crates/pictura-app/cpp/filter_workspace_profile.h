#pragma once

#include <QtCore/QDebug>
#include <QtCore/QElapsedTimer>

namespace pictura {

class FilterWorkspaceStage {
public:
    explicit FilterWorkspaceStage(const char* name, qint64 count = 0, const char* unit = "count")
        : name_(name), unit_(unit), count_(count)
    {
        if (enabled()) { timer_.start(); }
    }

    FilterWorkspaceStage(const char* name, qint64 baseBytes, qint64 patchBytes)
        : FilterWorkspaceStage(name)
    {
        baseBytes_ = baseBytes;
        patchBytes_ = patchBytes;
    }

    FilterWorkspaceStage(const FilterWorkspaceStage&) = delete;
    FilterWorkspaceStage& operator=(const FilterWorkspaceStage&) = delete;

    ~FilterWorkspaceStage() { finish(); }

    static bool enabled()
    {
        static const bool profile = qEnvironmentVariableIsSet("PICTURA_PROFILE_FILTER_WORKSPACES");
        return profile;
    }

    void setMergeResult(const char* status, qint64 outputBytes)
    {
        mergeStatus_ = status;
        outputBytes_ = outputBytes;
    }

    void finish()
    {
        if (!timer_.isValid()) { return; }
        const qint64 elapsed = timer_.nsecsElapsed();
        timer_.invalidate();
        if (baseBytes_ > 0) {
            qInfo("pictura workspace stage=%s thread=worker elapsed_ns=%lld"
                  " status=%s base_bytes=%lld patch_bytes=%lld output_bytes=%lld",
                  name_, elapsed, mergeStatus_, baseBytes_, patchBytes_, outputBytes_);
        } else {
            qInfo("pictura workspace stage=%s thread=ui elapsed_ns=%lld %s=%lld",
                  name_, elapsed, unit_, count_);
        }
    }

private:
    const char* name_;
    const char* unit_;
    qint64 count_;
    qint64 baseBytes_ = 0;
    qint64 patchBytes_ = 0;
    qint64 outputBytes_ = 0;
    const char* mergeStatus_ = "incomplete";
    QElapsedTimer timer_;
};

} // namespace pictura
