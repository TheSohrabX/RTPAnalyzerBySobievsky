#pragma once

#include <cstdint>
#include <vector>

namespace core::audio {

/// Supported audio codecs per project requirements.
enum class AudioCodecType {
    Opus,
    Pcmu
};

/// Value object representing an encoded audio packet.
class EncodedAudioPacket {
public:
    /// Default constructor.
    EncodedAudioPacket() = default;

    /// Parameterized constructor.
    EncodedAudioPacket(AudioCodecType codec, std::vector<uint8_t> payload, uint64_t ptsUs)
        : m_codec{codec}, m_payload{std::move(payload)}, m_ptsUs{ptsUs} {
    }

    /// Returns the codec used to encode this audio packet.
    [[nodiscard]] auto codec() const noexcept -> AudioCodecType {
        return m_codec;
    }

    /// Returns const reference to encoded payload bytes.
    [[nodiscard]] auto payload() const noexcept -> const std::vector<uint8_t>& {
        return m_payload;
    }

    /// Returns microsecond presentation timestamp.
    [[nodiscard]] auto ptsUs() const noexcept -> uint64_t {
        return m_ptsUs;
    }

    /// Checks if packet carries valid non-empty data.
    [[nodiscard]] auto isValid() const noexcept -> bool {
        return !m_payload.empty();
    }

private:
    AudioCodecType m_codec{AudioCodecType::Opus};
    std::vector<uint8_t> m_payload{};
    uint64_t m_ptsUs{0};
};

} // namespace core::audio
