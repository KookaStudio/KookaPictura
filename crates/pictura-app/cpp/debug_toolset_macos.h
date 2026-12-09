#pragma once

#include <QtCore/QList>
#include <QtCore/QString>

#include "debug_toolset.h"

namespace pictura {

struct MacThreadCounters {
    quint64 id = 0;
    QString name;
    quint64 cpuMicros = 0;
};

// One processor's Mach load ticks.
struct MacCpuTicks {
    quint64 user = 0;
    quint64 nice = 0;
    quint64 system = 0;
    quint64 idle = 0;
};

// The numbers macOS reports for one Pictura Metrics refresh (#1778).
struct MacCounters {
    int pid = 0;
    // The GUI thread's Mach thread id; 0 when unknown.
    quint64 mainThreadId = 0;
    qint64 monotonicNs = 0;
    quint64 residentBytes = 0;
    quint64 anonymousBytes = 0;
    quint64 fileBytes = 0;
    quint64 cpuMicros = 0;
    quint64 minorFaults = 0;
    quint64 majorFaults = 0;
    quint64 diskReadBytes = 0;
    quint64 diskWriteBytes = 0;
    int openFds = 0;
    quint64 pageBytes = 4096;
    quint64 memTotalBytes = 0;
    quint64 memUsedBytes = 0;
    quint64 memCachedBytes = 0;
    quint64 swapTotalBytes = 0;
    quint64 swapUsedBytes = 0;
    QString swapLocation;
    quint64 swapInPages = 0;
    quint64 swapOutPages = 0;
    QList<MacCpuTicks> cpus;
    double load1 = 0.0;
    double load5 = 0.0;
    double load15 = 0.0;
    QList<MacThreadCounters> threads;
};

// `counters` written as the procfs text `DebugSampler` parses: CPU time in
// microsecond ticks, memory in kB lines, the GUI thread keyed by the pid. It
// carries no per-process swap, context switches, or thread start times.
DebugReadings macReadings(const MacCounters& counters);

// Read the live counters; empty on any platform but macOS.
MacCounters readMacCounters();

} // namespace pictura
