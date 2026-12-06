#pragma once

#include <fstream>
#include <mutex>
#include <string>

namespace core::utils {

/// Thread-safe RAII CSV file writer for recording 1-Hz experimental telemetry.
class CsvMetricsLogger {
public:
    /// Default constructor.
    CsvMetricsLogger() = default;

    /// Destructor flushes and closes active file stream.
    ~CsvMetricsLogger();

    /// Opens output CSV file and writes the header row.
    auto start(const std::string& filePath, const std::string& headerLine) -> bool;

    /// Appends one comma-separated telemetry row and flushes immediately.
    void writeRow(const std::string& csvRow);

    /// Closes active CSV output file.
    void stop();

    /// Returns true when logging is currently active.
    [[nodiscard]] auto isActive() const noexcept -> bool;

private:
    mutable std::mutex m_mutex{};
    std::ofstream m_stream{};
    bool m_active{false};
};

} // namespace core::utils
