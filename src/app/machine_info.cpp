#include "app/machine_info.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QLocale>
#include <QSet>
#include <QSettings>
#include <QTimer>

#include <algorithm>
#include <deque>
#include <thread>
#include <vector>

#if defined(Q_OS_WIN)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <powrprof.h>
#elif defined(Q_OS_MACOS)
#include <mach/mach.h>
#include <sys/resource.h>
#include <sys/sysctl.h>
#else
#include <QDir>
#include <sys/resource.h>
#endif

namespace styxmtr::app::machine {

namespace {

QString percent(double fraction) {
    return QLocale::c().toString(std::clamp(fraction, 0.0, 9.99) * 100.0, 'f', 0) + QStringLiteral(" %");
}

#if defined(Q_OS_WIN)

double seconds(const FILETIME& time) {
    ULARGE_INTEGER value;
    value.LowPart = time.dwLowDateTime;
    value.HighPart = time.dwHighDateTime;
    return double(value.QuadPart) / 1e7;
}

void cpuTopology(Info& out) {
    DWORD length = 0;
    GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &length);
    if (length == 0) {
        return;
    }
    std::vector<char> buffer(length);
    auto* first = reinterpret_cast<SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(buffer.data());
    if (!GetLogicalProcessorInformationEx(RelationProcessorCore, first, &length)) {
        return;
    }
    std::vector<BYTE> classes;
    int threads = 0;
    for (DWORD offset = 0; offset < length;) {
        const auto* entry = reinterpret_cast<const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(buffer.data() + offset);
        if (entry->Relationship == RelationProcessorCore) {
            classes.push_back(entry->Processor.EfficiencyClass);
            for (WORD group = 0; group < entry->Processor.GroupCount; ++group) {
                KAFFINITY mask = entry->Processor.GroupMask[group].Mask;
                for (; mask != 0; mask &= mask - 1) {
                    ++threads;
                }
            }
        }
        offset += entry->Size;
    }
    out.cores = int(classes.size());
    out.threads = threads;
    // Hybrid processors: the performance cores have the higher class.
    if (!classes.empty()) {
        const BYTE top = *std::max_element(classes.begin(), classes.end());
        out.efficiencyCores = int(std::count_if(classes.begin(), classes.end(), [top](BYTE c) { return c < top; }));
    }
}

QString powerState() {
    QString out;
    SYSTEM_POWER_STATUS status;
    if (GetSystemPowerStatus(&status)) {
        const bool battery = (status.BatteryFlag & 128) == 0 && status.BatteryFlag != 255;
        if (status.ACLineStatus == 1) {
            out = QStringLiteral("Netz");
        } else if (status.ACLineStatus == 0) {
            out = QStringLiteral("Akku");
        }
        if (battery && status.BatteryLifePercent <= 100) {
            out += (out.isEmpty() ? QString() : QStringLiteral(", ")) +
                   QStringLiteral("Akku %1 %").arg(int(status.BatteryLifePercent));
        }
        if (status.SystemStatusFlag == 1) {
            out += QStringLiteral(", Energiesparmodus an");
        }
    }
    GUID* scheme = nullptr;
    if (PowerGetActiveScheme(nullptr, &scheme) == ERROR_SUCCESS && scheme != nullptr) {
        DWORD size = 0;
        if (PowerReadFriendlyName(nullptr, scheme, nullptr, nullptr, nullptr, &size) == ERROR_SUCCESS && size > 0) {
            std::vector<UCHAR> name(size);
            if (PowerReadFriendlyName(nullptr, scheme, nullptr, nullptr, name.data(), &size) == ERROR_SUCCESS) {
                out += (out.isEmpty() ? QString() : QStringLiteral(", ")) + QStringLiteral("Energieplan „") +
                       QString::fromWCharArray(reinterpret_cast<const wchar_t*>(name.data())) +
                       QStringLiteral("“");
            }
        }
        LocalFree(scheme);
    }
    return out;
}

#elif defined(Q_OS_MACOS)

QString sysctlText(const char* name) {
    size_t size = 0;
    if (sysctlbyname(name, nullptr, &size, nullptr, 0) != 0 || size == 0) {
        return {};
    }
    std::vector<char> value(size);
    if (sysctlbyname(name, value.data(), &size, nullptr, 0) != 0) {
        return {};
    }
    return QString::fromUtf8(value.data()).trimmed();
}

template <typename T>
T sysctlValue(const char* name) {
    T value{};
    size_t size = sizeof(value);
    return sysctlbyname(name, &value, &size, nullptr, 0) == 0 ? value : T{};
}

#else // Linux

QString readText(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return QString::fromUtf8(file.readAll()).remove(QChar(0)).trimmed();
}

// "key : value" lines of /proc/cpuinfo or /proc/meminfo.
QString field(const QString& line) {
    return line.section(QLatin1Char(':'), 1).trimmed();
}

QString batteryState() {
    const QDir dir(QStringLiteral("/sys/class/power_supply"));
    QString out;
    for (const QString& name : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString base = dir.filePath(name) + QLatin1Char('/');
        const QString type = readText(base + QStringLiteral("type"));
        if (type == QLatin1String("Mains") && readText(base + QStringLiteral("online")) == QLatin1String("1")) {
            out = QStringLiteral("Netz") + (out.isEmpty() ? QString() : QStringLiteral(", ") + out);
        } else if (type == QLatin1String("Battery")) {
            const QString capacity = readText(base + QStringLiteral("capacity"));
            if (!capacity.isEmpty()) {
                out += (out.isEmpty() ? QString() : QStringLiteral(", ")) + QStringLiteral("Akku %1 %").arg(capacity);
            }
        }
    }
    return out;
}

#endif

// -- Sampler ------------------------------------------------------------------

struct Sample {
    double wall = 0.0;
    double process = 0.0;
    std::optional<SystemTimes> system;
};

constexpr int kSampleMs = 5000;
constexpr double kKeepS = 600.0;

struct Sampler {
    QElapsedTimer clock;
    double startProcess = 0.0;
    std::deque<Sample> samples;
    QTimer* timer = nullptr;
};

Sampler& sampler() {
    static Sampler s;
    return s;
}

void takeSample() {
    Sampler& s = sampler();
    const auto process = processCpuSeconds();
    if (!process) {
        return;
    }
    s.samples.push_back({double(s.clock.nsecsElapsed()) / 1e9, *process, systemTimes()});
    while (s.samples.size() > 2 && s.samples.back().wall - s.samples.front().wall > kKeepS + 1.0) {
        s.samples.pop_front();
    }
}

} // namespace

std::optional<double> processCpuSeconds() {
#if defined(Q_OS_WIN)
    FILETIME created, exited, kernel, user;
    if (!GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user)) {
        return std::nullopt;
    }
    return seconds(kernel) + seconds(user);
#else
    rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage) != 0) {
        return std::nullopt;
    }
    const auto time = [](const timeval& t) { return double(t.tv_sec) + double(t.tv_usec) / 1e6; };
    return time(usage.ru_utime) + time(usage.ru_stime);
#endif
}

std::optional<SystemTimes> systemTimes() {
#if defined(Q_OS_WIN)
    FILETIME idle, kernel, user;
    if (!GetSystemTimes(&idle, &kernel, &user)) {
        return std::nullopt;
    }
    const double total = seconds(kernel) + seconds(user); // kernel includes idle
    return SystemTimes{total - seconds(idle), total};
#elif defined(Q_OS_MACOS)
    host_cpu_load_info_data_t load;
    mach_msg_type_number_t count = HOST_CPU_LOAD_INFO_COUNT;
    if (host_statistics(mach_host_self(), HOST_CPU_LOAD_INFO, reinterpret_cast<host_info_t>(&load), &count) !=
        KERN_SUCCESS) {
        return std::nullopt;
    }
    const double user = load.cpu_ticks[CPU_STATE_USER], system = load.cpu_ticks[CPU_STATE_SYSTEM];
    const double nice = load.cpu_ticks[CPU_STATE_NICE], idle = load.cpu_ticks[CPU_STATE_IDLE];
    return SystemTimes{user + system + nice, user + system + nice + idle}; // ticks: only the ratio counts
#else
    QFile file(QStringLiteral("/proc/stat"));
    if (!file.open(QIODevice::ReadOnly)) {
        return std::nullopt;
    }
    const QStringList parts = QString::fromLatin1(file.readLine()).simplified().split(QLatin1Char(' '));
    if (parts.size() < 5 || parts.front() != QLatin1String("cpu")) {
        return std::nullopt;
    }
    double total = 0.0;
    for (int i = 1; i < std::min<int>(parts.size(), 9); ++i) { // up to steal; guest is inside user
        total += parts.at(i).toDouble();
    }
    const double idle = parts.at(4).toDouble() + (parts.size() > 5 ? parts.at(5).toDouble() : 0.0);
    return SystemTimes{total - idle, total}; // jiffies: only the ratio counts
#endif
}

Info info() {
    Info out;
    out.threads = int(std::thread::hardware_concurrency());
#if defined(Q_OS_WIN)
    const QSettings cpu(QStringLiteral("HKEY_LOCAL_MACHINE\\HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0"),
                        QSettings::NativeFormat);
    out.cpu = cpu.value(QStringLiteral("ProcessorNameString")).toString().simplified();
    cpuTopology(out);
    MEMORYSTATUSEX memory{};
    memory.dwLength = sizeof(memory);
    if (GlobalMemoryStatusEx(&memory)) {
        out.memoryTotal = memory.ullTotalPhys;
        out.memoryAvailable = memory.ullAvailPhys;
    }
    out.power = powerState();
#elif defined(Q_OS_MACOS)
    out.cpu = sysctlText("machdep.cpu.brand_string");
    out.cores = int(sysctlValue<int32_t>("hw.physicalcpu"));
    out.threads = std::max(out.threads, int(sysctlValue<int32_t>("hw.logicalcpu")));
    // Apple silicon: level 0 are the performance cores, level 1 the efficiency cores.
    if (sysctlValue<int32_t>("hw.nperflevels") > 1) {
        out.efficiencyCores = int(sysctlValue<int32_t>("hw.perflevel1.physicalcpu"));
    }
    out.memoryTotal = sysctlValue<uint64_t>("hw.memsize");
    vm_statistics64_data_t vm;
    mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
    if (host_statistics64(mach_host_self(), HOST_VM_INFO64, reinterpret_cast<host_info64_t>(&vm), &count) ==
        KERN_SUCCESS) {
        out.memoryAvailable = (uint64_t(vm.free_count) + uint64_t(vm.inactive_count)) * uint64_t(vm_page_size);
    }
#else
    QSet<QString> cores;
    QString physical;
    QFile cpuinfo(QStringLiteral("/proc/cpuinfo"));
    if (cpuinfo.open(QIODevice::ReadOnly)) {
        for (const QString& line : QString::fromUtf8(cpuinfo.readAll()).split(QLatin1Char('\n'))) {
            if (out.cpu.isEmpty() && line.startsWith(QStringLiteral("model name"))) {
                out.cpu = field(line).simplified();
            } else if (line.startsWith(QStringLiteral("physical id"))) {
                physical = field(line);
            } else if (line.startsWith(QStringLiteral("core id"))) {
                cores.insert(physical + QLatin1Char('/') + field(line));
            }
        }
    }
    out.cores = int(cores.size()); // ARM (Pi) lists no core id: then unknown
    // The board name says more on ARM than the cores: "Raspberry Pi 5 Model B Rev 1.0".
    const QString board = readText(QStringLiteral("/proc/device-tree/model"));
    if (!board.isEmpty()) {
        out.cpu = out.cpu.isEmpty() ? board : board + QStringLiteral(", ") + out.cpu;
    }
    QFile meminfo(QStringLiteral("/proc/meminfo"));
    if (meminfo.open(QIODevice::ReadOnly)) {
        for (const QString& line : QString::fromLatin1(meminfo.readAll()).split(QLatin1Char('\n'))) {
            const auto kilobytes = [&line] { return field(line).section(QLatin1Char(' '), 0, 0).toULongLong() * 1024; };
            if (line.startsWith(QStringLiteral("MemTotal:"))) {
                out.memoryTotal = kilobytes();
            } else if (line.startsWith(QStringLiteral("MemAvailable:"))) {
                out.memoryAvailable = kilobytes();
            }
        }
    }
    out.power = batteryState();
#endif
    return out;
}

void startLoadSampling() {
    Sampler& s = sampler();
    if (s.timer != nullptr || QCoreApplication::instance() == nullptr) {
        return;
    }
    s.clock.start();
    s.startProcess = processCpuSeconds().value_or(0.0);
    s.timer = new QTimer(QCoreApplication::instance());
    s.timer->setInterval(kSampleMs);
    QObject::connect(s.timer, &QTimer::timeout, s.timer, &takeSample);
    s.timer->start();
    takeSample();
}

std::optional<Load> recentLoad() {
    const Sampler& s = sampler();
    const auto process = processCpuSeconds();
    if (s.timer == nullptr || s.samples.empty() || !process) {
        return std::nullopt;
    }
    const Sample now{double(s.clock.nsecsElapsed()) / 1e9, *process, systemTimes()};
    // The newest sample at least 10 s old, otherwise the oldest.
    const Sample* from = &s.samples.front();
    for (const Sample& sample : s.samples) {
        if (now.wall - sample.wall >= 10.0) {
            from = &sample;
        }
    }
    if (now.wall - from->wall < 2.0) {
        return std::nullopt;
    }
    const int threads = std::max(1, int(std::thread::hardware_concurrency()));
    Load out;
    out.own = std::max(0.0, (now.process - from->process) / ((now.wall - from->wall) * threads));
    if (now.system && from->system && now.system->total > from->system->total) {
        out.all = (now.system->busy - from->system->busy) / (now.system->total - from->system->total);
    }
    return out;
}

QString loadText() {
    Sampler& s = sampler();
    if (s.timer == nullptr) {
        return QStringLiteral("Last: nur im laufenden Programm (Einstellungen > Fehlerbericht)\n");
    }
    takeSample();
    const int threads = std::max(1, int(std::thread::hardware_concurrency()));
    const std::deque<Sample>& samples = s.samples;
    const Sample& last = samples.back();
    // Share of the whole machine, as the Task Manager counts it.
    const auto own = [threads](const Sample& a, const Sample& b) {
        return b.wall > a.wall ? (b.process - a.process) / ((b.wall - a.wall) * threads) : 0.0;
    };
    const auto all = [](const Sample& a, const Sample& b) -> std::optional<double> {
        if (!a.system || !b.system || b.system->total <= a.system->total) {
            return std::nullopt;
        }
        return (b.system->busy - a.system->busy) / (b.system->total - a.system->total);
    };
    // The first sample at least 60 s back, otherwise the oldest.
    auto minuteStart = samples.begin();
    for (auto it = samples.begin(); it != samples.end(); ++it) {
        if (last.wall - it->wall >= 60.0) {
            minuteStart = it;
        }
    }
    double peakOwn = 0.0;
    double peakAll = 0.0;
    for (size_t i = 1; i < samples.size(); ++i) {
        peakOwn = std::max(peakOwn, own(samples[i - 1], samples[i]));
        peakAll = std::max(peakAll, all(samples[i - 1], samples[i]).value_or(0.0));
    }
    const double span = last.wall - minuteStart->wall;
    const double window = last.wall - samples.front().wall;
    QString out;
    const auto addLine = [&out](const QString& name, const QString& value) {
        out += name + QStringLiteral(": ") + value + QLatin1Char('\n');
    };
    if (span >= 1.0) {
        const double minute = own(*minuteStart, last);
        addLine(QStringLiteral("Last StyXmtr"),
                QStringLiteral("%1 des Rechners über die letzten %2 s (so viel wie %3 voll ausgelastete Threads), höchstens %4 in 5 s "
                               "der letzten %5 min")
                    .arg(percent(minute))
                    .arg(int(span))
                    .arg(QLocale::c().toString(minute * threads, 'f', 1))
                    .arg(percent(peakOwn))
                    .arg(std::max(1, int(window / 60.0 + 0.5))));
        if (const auto machine = all(*minuteStart, last)) {
            addLine(QStringLiteral("Last gesamt"), QStringLiteral("%1 über die letzten %2 s, höchstens %3 in 5 s "
                                                                  "(alle Programme)")
                                                       .arg(percent(*machine))
                                                       .arg(int(span))
                                                       .arg(percent(peakAll)));
        }
    }
    if (last.wall >= 1.0) {
        addLine(QStringLiteral("Last seit Start"),
                QStringLiteral("%1 des Rechners in %2 min")
                    .arg(percent((last.process - s.startProcess) / (last.wall * threads)))
                    .arg(QLocale::c().toString(last.wall / 60.0, 'f', 1)));
    }
    return out;
}

QString gigabytes(std::uint64_t bytes) {
    return QLocale::c().toString(double(bytes) / (1024.0 * 1024.0 * 1024.0), 'f', 1) + QStringLiteral(" GB");
}

} // namespace styxmtr::app::machine
