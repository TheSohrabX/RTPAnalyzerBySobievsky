#pragma once

#include <cstdint>
#include <vector>

namespace core::audio {

/// Sample format for raw audio PCM frames.
enum class AudioSampleFormat {
    S16Le,
    F32Le
};

/// Descriptor for audio frame properties.
struct AudioFrameFormat {
    uint32_t sampleRate{48'000};
    uint32_t channelCount{2};
    uint32_t frameDurationMs{20};
    AudioSampleFormat sampleFormat{AudioSampleFormat::S16Le};

    /// Calculates required bytes per audio frame duration.
    [[nodiscard]] constexpr auto expectedFrameBytes() const noexcept -> std::size_t {
        const std::size_t bytesPerSample = (sampleFormat == AudioSampleFormat::S16Le) ? 2 : 4;
        const std::size_t samplesPerChannel = (sampleRate * frameDurationMs) / 1000;
        return samplesPerChannel * channelCount * bytesPerSample;
    }
};

/// Value object representing an uncompressed PCM audio frame.
class RawAudioFrame {
public:
    /// Default constructor.
    RawAudioFrame() = default;

    /// Parameterized constructor.
    RawAudioFrame(AudioFrameFormat format, std::vector<uint8_t> payload, uint64_t ptsUs)
        : m_format{format}, m_payload{std::move(payload)}, m_ptsUs{ptsUs} {
    }

    /// Returns audio format descriptor.
    [[nodiscard]] auto format() const noexcept -> const AudioFrameFormat& {
        return m_format;
    }

    /// Returns const reference to raw PCM payload bytes.
    [[nodiscard]] auto payload() const noexcept -> const std::vector<uint8_t>& {
        return m_payload;
    }

    /// Returns presentation timestamp in microseconds.
    [[nodiscard]] auto ptsUs() const noexcept -> uint64_t {
        return m_ptsUs;
    }

    /// Checks if frame contains valid audio samples.
    [[nodiscard]] auto isValid() const noexcept -> bool {
        return !m_payload.empty();
    }

private:
    AudioFrameFormat m_format{};
    std::vector<uint8_t> m_payload{};
    uint64_t m_ptsUs{0};
};

} // namespace core::audio
