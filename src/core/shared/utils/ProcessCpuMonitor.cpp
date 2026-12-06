#include "ProcessCpuMonitor.h"

#include <algorithm>

#include <windows.h>

namespace core::utils {

namespace {

/// Converts a Win32 FILETIME structure to 64-bit 100-nanosecond ticks.
auto fileTimeToTicks(const FILETIME& ft) noexcept -> uint64_t {
    return (static_cast<uint64_t>(ft.dwHighDateTime) << 32) | static_cast<uint64_t>(ft.dwLowDateTime);
}

} // namespace

/// Constructs monitor and captures initial CPU time baseline.
ProcessCpuMonitor::ProcessCpuMonitor() {
    SYSTEM_INFO sysInfo{};
    GetSystemInfo(&sysInfo);
    m_processorCount = (sysInfo.dwNumberOfProcessors > 0) ? sysInfo.dwNumberOfProcessors : 1U;
    reset();
}

/// Resets baseline counters to current timestamps.
void ProcessCpuMonitor::reset() noexcept {
    m_initialized = readTicks(m_lastProcessTicks, m_lastWallTicks);
}

/// Reads current process kernel+user time and wall clock in 100ns ticks.
auto ProcessCpuMonitor::readTicks(uint64_t& processTicks, uint64_t& wallTicks) noexcept -> bool {
    FILETIME creation{};
    FILETIME exitTime{};
    FILETIME kernel{};
    FILETIME user{};
    FILETIME nowFt{};

    if (!GetProcessTimes(GetCurrentProcess(), &creation, &exitTime, &kernel, &user)) {
        return false;
    }

    GetSystemTimeAsFileTime(&nowFt);
    processTicks = fileTimeToTicks(kernel) + fileTimeToTicks(user);
    wallTicks = fileTimeToTicks(nowFt);
    return true;
}

/// Samples percentage of total system CPU consumed by this process since last call.
auto ProcessCpuMonitor::sampleCpuPercent() noexcept -> double {
    uint64_t curProc{0};
    uint64_t curWall{0};

    if (!readTicks(curProc, curWall)) {
        return 0.0;
    }

    if (!m_initialized || curWall <= m_lastWallTicks || curProc < m_lastProcessTicks) {
        m_lastProcessTicks = curProc;
        m_lastWallTicks = curWall;
        m_initialized = true;
        return 0.0;
    }

    const double procDelta = static_cast<double>(curProc - m_lastProcessTicks);
    const double wallDelta = static_cast<double>(curWall - m_lastWallTicks);
    m_lastProcessTicks = curProc;
    m_lastWallTicks = curWall;
    const double pct = (procDelta * 100.0) / (wallDelta * static_cast<double>(m_processorCount));
    return std::clamp(pct, 0.0, 100.0);
}

} // namespace core::utils
