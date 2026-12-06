#pragma once

#include <cstdint>

namespace core::utils {

/// Cross-call process CPU utilization sampler using Win32 kernel/user times.
class ProcessCpuMonitor {
public:
    /// Constructs monitor and captures initial CPU time baseline.
    ProcessCpuMonitor();

    /// Samples percentage of total system CPU consumed by this process since last call.
    [[nodiscard]] auto sampleCpuPercent() noexcept -> double;

    /// Resets baseline counters to current timestamps.
    void reset() noexcept;

private:
    /// Reads current process kernel+user time and wall clock in 100ns ticks.
    static auto readTicks(uint64_t& processTicks, uint64_t& wallTicks) noexcept -> bool;

    uint32_t m_processorCount{1};
    uint64_t m_lastProcessTicks{0};
    uint64_t m_lastWallTicks{0};
    bool m_initialized{false};
};

} // namespace core::utils
