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
#include "RawAudioFrame.h"

namespace core::audio {

/// Audio frame capture stage consuming raw PCM bytes from a QIODevice.
class AudioFrameCaptureStage : public core::pipeline::IPipelineStage<QIODevice*, RawAudioFrame> {
public:
    /// Constructs capture stage with audio format.
    explicit AudioFrameCaptureStage(AudioFrameFormat format) : m_format{format} {
    }

    /// Reads one full audio frame chunk from device.
    auto process(QIODevice* device) -> std::optional<RawAudioFrame> override {
        if (!device || !device->isOpen() || !device->isReadable()) {
            return std::nullopt;
        }

        const auto neededBytes = m_format.expectedFrameBytes();

        if (device->bytesAvailable() < static_cast<qint64>(neededBytes)) {
            return std::nullopt;
        }

        QByteArray rawBytes = device->read(static_cast<qint64>(neededBytes));

        if (rawBytes.size() != static_cast<int>(neededBytes)) {
            return std::nullopt;
        }

        std::vector<uint8_t> buffer(rawBytes.begin(), rawBytes.end());
        const auto timestampUs = currentTimestampUs();

        return RawAudioFrame{m_format, std::move(buffer), timestampUs};
    }

    /// Dynamically updates audio format.
    void updateFormat(const AudioFrameFormat& format) noexcept {
        m_format = format;
    }

    /// Returns current audio format.
    [[nodiscard]] auto format() const noexcept -> const AudioFrameFormat& {
        return m_format;
    }

private:
    /// Returns steady clock timestamp in microseconds.
    [[nodiscard]] static auto currentTimestampUs() noexcept -> uint64_t {
        const auto now = std::chrono::steady_clock::now();
        const auto epoch = now.time_since_epoch();
        return std::chrono::duration_cast<std::chrono::microseconds>(epoch).count();
    }

    AudioFrameFormat m_format{};
};

} // namespace core::audio
