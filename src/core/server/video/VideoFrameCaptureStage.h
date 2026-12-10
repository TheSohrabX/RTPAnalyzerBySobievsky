#pragma once

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <QByteArray>
#include <QIODevice>

#include "Pipeline.h"
#include "RawVideoFrame.h"

namespace core::video {

/// Configuration parameters for video frame acquisition.
struct VideoCaptureConfig {
    VideoFrameFormat format{};
    size_t expectedFrameBytes{0};
};

/// Video frame capture stage that consumes raw bytes from a QIODevice and outputs RawVideoFrame.
class VideoFrameCaptureStage : public core::pipeline::IPipelineStage<QIODevice*, RawVideoFrame> {
public:
    /// Constructs capture stage with given configuration.
    explicit VideoFrameCaptureStage(VideoCaptureConfig config) : m_config{std::move(config)} {
    }

    /// Reads one full video frame from the input device.
    auto process(QIODevice* device) -> std::optional<RawVideoFrame> override {
        if (!device || !device->isOpen() || !device->isReadable()) {
            return std::nullopt;
        }

        const auto neededBytes = calculateNeededBytes();

        if (device->bytesAvailable() < static_cast<qint64>(neededBytes)) {
            return std::nullopt;
        }

        QByteArray rawBytes = device->read(static_cast<qint64>(neededBytes));

        if (rawBytes.size() != static_cast<int>(neededBytes)) {
            return std::nullopt;
        }

        std::vector<uint8_t> buffer(rawBytes.begin(), rawBytes.end());
        const auto timestampUs = currentTimestampUs();

        return RawVideoFrame{m_config.format, std::move(buffer), timestampUs};
    }

    /// Updates dynamic capture format without breaking pipeline.
    void updateFormat(const VideoFrameFormat& format) noexcept {
        m_config.format = format;
        m_config.expectedFrameBytes = 0;
    }

    /// Retrieves current capture configuration.
    [[nodiscard]] auto config() const noexcept -> const VideoCaptureConfig& {
        return m_config;
    }

private:
    /// Computes expected byte length for one raw frame.
    [[nodiscard]] auto calculateNeededBytes() const noexcept -> size_t {
        if (m_config.expectedFrameBytes > 0) {
            return m_config.expectedFrameBytes;
        }

        const size_t pixelCount = static_cast<size_t>(m_config.format.width) * m_config.format.height;

        if (m_config.format.pixelFormat == PixelFormat::Rgba32) {
            return pixelCount * 4;
        }

        if (m_config.format.pixelFormat == PixelFormat::Rgb24) {
            return pixelCount * 3;
        }

        // YUV
        return (pixelCount * 3) / 2;
    }

    /// Produces steady clock timestamp in microseconds.
    [[nodiscard]] static auto currentTimestampUs() noexcept -> uint64_t {
        const auto now = std::chrono::steady_clock::now();
        const auto epoch = now.time_since_epoch();

        return std::chrono::duration_cast<std::chrono::microseconds>(epoch).count();
    }

    VideoCaptureConfig m_config{};
};

} // namespace core::video
