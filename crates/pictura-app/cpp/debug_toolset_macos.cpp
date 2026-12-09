#include "debug_toolset_macos.h"

#include <QtCore/QStringList>

#include <algorithm>

#ifdef Q_OS_MACOS
#include <QtCore/QElapsedTimer>
#include <QtCore/QFileInfo>

#include <libproc.h>
#include <mach/mach.h>
#include <pthread.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <sys/sysctl.h>
#include <unistd.h>

#include <vector>
#endif

namespace pictura {

namespace {

constexpr double kMicrosPerSecond = 1e6;

quint64 kilobytes(quint64 bytes)
{
    return bytes / 1024;
}

// A `/proc/<id>/stat` line: fields past the comm are state, then minflt at
// index 7, majflt at 9, utime at 11 and stime at 12, starttime at 19.
QString statLine(int id, const QString& comm, quint64 ticks, quint64 minor, quint64 major)
{
    QStringList fields(20, QStringLiteral("0"));
    fields[0] = QStringLiteral("S");
    fields[7] = QString::number(minor);
    fields[9] = QString::number(major);
    fields[11] = QString::number(ticks);
    return QStringLiteral("%1 (%2) %3").arg(id).arg(comm, fields.join(QLatin1Char(' ')));
}

// Mach thread ids are 64-bit; the sampler keys tasks by int. The GUI thread
// takes the pid, as on Linux.
int taskId(const MacCounters& c, quint64 threadId)
{
    if (c.mainThreadId != 0 && threadId == c.mainThreadId) {
        return c.pid;
    }
    return static_cast<int>(threadId & 0x7fffffff);
}

} // namespace

DebugReadings macReadings(const MacCounters& c)
{
    DebugReadings r;
    r.pid = c.pid;
    r.monotonicNs = c.monotonicNs;
    r.clockTicksPerSecond = kMicrosPerSecond;
    r.pageBytes = std::max<quint64>(c.pageBytes, 1);
    r.taskStartKnown = false;
    r.status = QStringLiteral("VmRSS:\t%1 kB\nRssAnon:\t%2 kB\nRssFile:\t%3 kB\nThreads:\t%4\n")
                   .arg(kilobytes(c.residentBytes))
                   .arg(kilobytes(c.anonymousBytes))
                   .arg(kilobytes(c.fileBytes))
                   .arg(c.threads.size());
    r.processStat =
        statLine(c.pid, QStringLiteral("pictura"), c.cpuMicros, c.minorFaults, c.majorFaults);
    const quint64 available =
        c.memTotalBytes > c.memUsedBytes ? c.memTotalBytes - c.memUsedBytes : 0;
    const quint64 swapFree =
        c.swapTotalBytes > c.swapUsedBytes ? c.swapTotalBytes - c.swapUsedBytes : 0;
    r.memInfo = QStringLiteral("MemTotal: %1 kB\nMemAvailable: %2 kB\nCached: %3 kB\n"
                               "SwapTotal: %4 kB\nSwapFree: %5 kB\n")
                    .arg(kilobytes(c.memTotalBytes))
                    .arg(kilobytes(available))
                    .arg(kilobytes(c.memCachedBytes))
                    .arg(kilobytes(c.swapTotalBytes))
                    .arg(kilobytes(swapFree));
    r.swaps = QStringLiteral("Filename Type Size Used Priority\n");
    if (!c.swapLocation.isEmpty()) {
        r.swaps += c.swapLocation + QStringLiteral(" file %1 %2 0\n")
                                        .arg(kilobytes(c.swapTotalBytes))
                                        .arg(kilobytes(c.swapUsedBytes));
    }
    r.vmStat = QStringLiteral("pswpin %1\npswpout %2\n").arg(c.swapInPages).arg(c.swapOutPages);
    MacCpuTicks total;
    QString perCpu;
    for (int i = 0; i < c.cpus.size(); ++i) {
        const MacCpuTicks& cpu = c.cpus.at(i);
        total.user += cpu.user;
        total.nice += cpu.nice;
        total.system += cpu.system;
        total.idle += cpu.idle;
        perCpu += QStringLiteral("cpu%1 %2 %3 %4 %5 0\n")
                      .arg(i)
                      .arg(cpu.user)
                      .arg(cpu.nice)
                      .arg(cpu.system)
                      .arg(cpu.idle);
    }
    r.cpuStat = QStringLiteral("cpu  %1 %2 %3 %4 0\n")
                    .arg(total.user)
                    .arg(total.nice)
                    .arg(total.system)
                    .arg(total.idle)
        + perCpu;
    r.loadAvg = QStringLiteral("%1 %2 %3 0/0 0\n")
                    .arg(c.load1, 0, 'f', 2)
                    .arg(c.load5, 0, 'f', 2)
                    .arg(c.load15, 0, 'f', 2);
    r.io = QStringLiteral("read_bytes: %1\nwrite_bytes: %2\n")
               .arg(c.diskReadBytes)
               .arg(c.diskWriteBytes);
    r.openFds = c.openFds;
    r.uptimeSeconds = static_cast<double>(c.monotonicNs) / 1e9;
    for (const MacThreadCounters& thread : c.threads) {
        const int id = taskId(c, thread.id);
        r.tasks.append({id, statLine(id, thread.name, thread.cpuMicros, 0, 0), {}});
    }
    return r;
}

#ifdef Q_OS_MACOS

namespace {

quint64 micros(const time_value_t& t)
{
    return static_cast<quint64>(t.seconds) * 1000000ULL + static_cast<quint64>(t.microseconds);
}

quint64 micros(const timeval& t)
{
    return static_cast<quint64>(t.tv_sec) * 1000000ULL + static_cast<quint64>(t.tv_usec);
}

void readThreads(MacCounters& c)
{
    thread_act_array_t list = nullptr;
    mach_msg_type_number_t count = 0;
    if (task_threads(mach_task_self(), &list, &count) != KERN_SUCCESS) {
        return;
    }
    for (mach_msg_type_number_t i = 0; i < count; ++i) {
        thread_identifier_info_data_t ident{};
        mach_msg_type_number_t identCount = THREAD_IDENTIFIER_INFO_COUNT;
        thread_basic_info_data_t basic{};
        mach_msg_type_number_t basicCount = THREAD_BASIC_INFO_COUNT;
        if (thread_info(list[i], THREAD_IDENTIFIER_INFO, reinterpret_cast<thread_info_t>(&ident),
                        &identCount) == KERN_SUCCESS
            && thread_info(list[i], THREAD_BASIC_INFO, reinterpret_cast<thread_info_t>(&basic),
                           &basicCount) == KERN_SUCCESS) {
            MacThreadCounters thread;
            thread.id = ident.thread_id;
            thread.cpuMicros = micros(basic.user_time) + micros(basic.system_time);
            thread_extended_info_data_t extended{};
            mach_msg_type_number_t extendedCount = THREAD_EXTENDED_INFO_COUNT;
            if (thread_info(list[i], THREAD_EXTENDED_INFO,
                            reinterpret_cast<thread_info_t>(&extended), &extendedCount)
                == KERN_SUCCESS) {
                thread.name = QString::fromUtf8(extended.pth_name);
            }
            c.threads.append(thread);
        }
        mach_port_deallocate(mach_task_self(), list[i]);
    }
    vm_deallocate(mach_task_self(), reinterpret_cast<vm_address_t>(list),
                  count * sizeof(thread_act_t));
}

void readSystemMemory(MacCounters& c, mach_port_t host)
{
    quint64 memsize = 0;
    size_t size = sizeof(memsize);
    if (sysctlbyname("hw.memsize", &memsize, &size, nullptr, 0) == 0) {
        c.memTotalBytes = memsize;
    }
    vm_size_t pageSize = 0;
    if (host_page_size(host, &pageSize) == KERN_SUCCESS && pageSize > 0) {
        c.pageBytes = pageSize;
    }
    vm_statistics64_data_t vm{};
    mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
    if (host_statistics64(host, HOST_VM_INFO64, reinterpret_cast<host_info64_t>(&vm), &count)
        == KERN_SUCCESS) {
        // As Activity Monitor: app memory (anonymous less purgeable), wired and
        // compressed pages are used; file-backed pages are cached.
        const quint64 app = vm.internal_page_count > vm.purgeable_count
            ? vm.internal_page_count - vm.purgeable_count
            : 0;
        c.memUsedBytes = (app + vm.wire_count + vm.compressor_page_count) * c.pageBytes;
        c.memCachedBytes = static_cast<quint64>(vm.external_page_count) * c.pageBytes;
        c.swapInPages = vm.swapins;
        c.swapOutPages = vm.swapouts;
    }
    xsw_usage swap{};
    size = sizeof(swap);
    if (sysctlbyname("vm.swapusage", &swap, &size, nullptr, 0) == 0) {
        c.swapTotalBytes = swap.xsu_total;
        c.swapUsedBytes = swap.xsu_used;
    }
    char prefix[PATH_MAX] = {};
    size = sizeof(prefix);
    if (sysctlbyname("vm.swapfileprefix", prefix, &size, nullptr, 0) == 0) {
        c.swapLocation = QFileInfo(QString::fromUtf8(prefix)).path();
    }
}

void readCpus(MacCounters& c, mach_port_t host)
{
    natural_t cpuCount = 0;
    processor_info_array_t info = nullptr;
    mach_msg_type_number_t infoCount = 0;
    if (host_processor_info(host, PROCESSOR_CPU_LOAD_INFO, &cpuCount, &info, &infoCount)
        != KERN_SUCCESS) {
        return;
    }
    const auto* loads = reinterpret_cast<const processor_cpu_load_info_data_t*>(info);
    for (natural_t i = 0; i < cpuCount; ++i) {
        c.cpus.append({loads[i].cpu_ticks[CPU_STATE_USER], loads[i].cpu_ticks[CPU_STATE_NICE],
                       loads[i].cpu_ticks[CPU_STATE_SYSTEM], loads[i].cpu_ticks[CPU_STATE_IDLE]});
    }
    vm_deallocate(mach_task_self(), reinterpret_cast<vm_address_t>(info),
                  infoCount * sizeof(integer_t));
}

int openDescriptors(int pid)
{
    const int bytes = proc_pidinfo(pid, PROC_PIDLISTFDS, 0, nullptr, 0);
    if (bytes <= 0) {
        return 0;
    }
    std::vector<proc_fdinfo> fds(static_cast<size_t>(bytes) / sizeof(proc_fdinfo) + 16);
    const int used = proc_pidinfo(pid, PROC_PIDLISTFDS, 0, fds.data(),
                                  static_cast<int>(fds.size() * sizeof(proc_fdinfo)));
    return used > 0 ? used / static_cast<int>(PROC_PIDLISTFD_SIZE) : 0;
}

} // namespace

MacCounters readMacCounters()
{
    static const QElapsedTimer clock = [] {
        QElapsedTimer timer;
        timer.start();
        return timer;
    }();
    // mach_host_self() hands out a send right per call; keep one.
    static const mach_port_t host = mach_host_self();
    MacCounters c;
    c.pid = static_cast<int>(::getpid());
    c.monotonicNs = clock.nsecsElapsed();
    if (pthread_main_np() != 0) {
        uint64_t self = 0;
        if (pthread_threadid_np(nullptr, &self) == 0) {
            c.mainThreadId = self;
        }
    }
    task_vm_info_data_t vm{};
    mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
    if (task_info(mach_task_self(), TASK_VM_INFO, reinterpret_cast<task_info_t>(&vm), &count)
        == KERN_SUCCESS) {
        c.residentBytes = vm.resident_size;
        c.anonymousBytes = vm.internal;
        c.fileBytes = vm.external;
    }
    rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage) == 0) {
        c.cpuMicros = micros(usage.ru_utime) + micros(usage.ru_stime);
        c.minorFaults = static_cast<quint64>(usage.ru_minflt);
        c.majorFaults = static_cast<quint64>(usage.ru_majflt);
    }
    rusage_info_v2 io{};
    if (proc_pid_rusage(c.pid, RUSAGE_INFO_V2, reinterpret_cast<rusage_info_t*>(&io)) == 0) {
        c.diskReadBytes = io.ri_diskio_bytesread;
        c.diskWriteBytes = io.ri_diskio_byteswritten;
    }
    c.openFds = openDescriptors(c.pid);
    readThreads(c);
    readSystemMemory(c, host);
    readCpus(c, host);
    double load[3] = {};
    if (getloadavg(load, 3) == 3) {
        c.load1 = load[0];
        c.load5 = load[1];
        c.load15 = load[2];
    }
    return c;
}

#else

MacCounters readMacCounters()
{
    return {};
}

#endif

} // namespace pictura
