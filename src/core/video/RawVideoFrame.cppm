module;

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

export module core.video.frame;

export namespace core::video {

/// Pixel format enumeration for uncompressed video frames.
enum class PixelFormat {
    Rgb24,
    Rgba32,
    Yuv420p,
    Nv12
};

/// Video frame metadata descriptor.
struct VideoFrameFormat {
    uint32_t width{0};
    uint32_t height{0};
    uint32_t frameRate{30};
    PixelFormat pixelFormat{PixelFormat::Rgb24};
};

/// Value object representing an uncompressed raw video frame.
class RawVideoFrame {
public:
    /// Default constructor.
    RawVideoFrame() = default;

    /// Parameterized constructor taking format, data, and presentation timestamp.
    RawVideoFrame(VideoFrameFormat format, std::vector<uint8_t> payload, uint64_t ptsUs)
        : m_format{format}, m_payload{std::move(payload)}, m_ptsUs{ptsUs} {
    }

    /// Retrieves frame format descriptor.
    [[nodiscard]] auto format() const noexcept -> const VideoFrameFormat& {
        return m_format;
    }

    /// Retrieves const reference to raw pixel buffer.
    [[nodiscard]] auto payload() const noexcept -> const std::vector<uint8_t>& {
        return m_payload;
    }

    /// Retrieves frame presentation timestamp in microseconds.
    [[nodiscard]] auto ptsUs() const noexcept -> uint64_t {
        return m_ptsUs;
    }

    /// Checks if frame payload is non-empty.
    [[nodiscard]] auto isValid() const noexcept -> bool {
        return !m_payload.empty();
    }

private:
    VideoFrameFormat m_format{};
    std::vector<uint8_t> m_payload{};
    uint64_t m_ptsUs{0};
};

} // namespace core::video
