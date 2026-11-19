#pragma once

#include <cstdint>
#include <vector>

namespace core::video {

/// Supported video encoding codecs.
enum class VideoCodecType {
    H264,
    VP8
};

/// Encapsulates an encoded video packet (H.264 NALUs or VP8 frames).
class EncodedVideoPacket {
public:
    /// Default constructor.
    EncodedVideoPacket() = default;

    /// Parameterized constructor.
    EncodedVideoPacket(VideoCodecType codec, std::vector<uint8_t> payload, uint64_t ptsUs, bool isKeyframe)
        : m_codec{codec}, m_payload{std::move(payload)}, m_ptsUs{ptsUs}, m_isKeyframe{isKeyframe} {
    }

    /// Returns the codec used to encode this packet.
    [[nodiscard]] auto codec() const noexcept -> VideoCodecType {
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

    /// Indicates whether packet represents an IDR / Keyframe.
    [[nodiscard]] auto isKeyframe() const noexcept -> bool {
        return m_isKeyframe;
    }

    /// Returns true if packet carries non-empty data.
    [[nodiscard]] auto isValid() const noexcept -> bool {
        return !m_payload.empty();
    }

private:
    VideoCodecType m_codec{VideoCodecType::H264};
    std::vector<uint8_t> m_payload{};
    uint64_t m_ptsUs{0};
    bool m_isKeyframe{false};
};

} // namespace core::video
