#include "CsvMetricsLogger.h"

#include <filesystem>

namespace core::utils {

/// Destructor flushes and closes active file stream.
CsvMetricsLogger::~CsvMetricsLogger() {
    stop();
}

/// Opens output CSV file and writes the header row.
auto CsvMetricsLogger::start(const std::string& filePath, const std::string& headerLine) -> bool {
    std::lock_guard<std::mutex> lock{m_mutex};

    if (m_stream.is_open()) {
        m_stream.close();
    }

    const std::filesystem::path targetPath{filePath};

    if (targetPath.has_parent_path()) {
        std::error_code ec{};
        std::filesystem::create_directories(targetPath.parent_path(), ec);
    }

    m_stream.open(filePath, std::ios::out | std::ios::trunc);

    if (!m_stream.is_open()) {
        m_active = false;
        return false;
    }

    m_stream << headerLine << '\n';
    m_stream.flush();
    m_active = true;
    return true;
}

/// Appends one comma-separated telemetry row and flushes immediately.
void CsvMetricsLogger::writeRow(const std::string& csvRow) {
    std::lock_guard<std::mutex> lock{m_mutex};

    if (!m_active || !m_stream.is_open()) {
        return;
    }

    m_stream << csvRow << '\n';
    m_stream.flush();
}

/// Closes active CSV output file.
void CsvMetricsLogger::stop() {
    std::lock_guard<std::mutex> lock{m_mutex};
    m_active = false;

    if (m_stream.is_open()) {
        m_stream.flush();
        m_stream.close();
    }
}

/// Returns true when logging is currently active.
auto CsvMetricsLogger::isActive() const noexcept -> bool {
    std::lock_guard<std::mutex> lock{m_mutex};
    return m_active;
}

} // namespace core::utils
