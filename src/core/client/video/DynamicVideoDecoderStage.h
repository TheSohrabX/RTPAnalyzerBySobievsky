#pragma once

#include <cstdint>
#include <functional>
#include <memory>

#include "IVideoDecoderStage.h"

namespace core::video {

/// Payload-type mapping configuration for dynamic video decoder switching.
struct VideoDecoderMapConfig {
    uint8_t payloadTypeH264{96};
    uint8_t payloadTypeVp8{97};
};

/// Event emitted when dynamic video decoder completes a codec switch.
struct VideoCodecSwitchEvent {
    VideoCodecType previousCodec{VideoCodecType::H264};
    VideoCodecType newCodec{VideoCodecType::H264};
    uint8_t payloadType{96};
    double recoveryPauseMs{0.0};
};

/// Dynamic video decoder stage auto-switching strategy based on RTP Payload Type.
class DynamicVideoDecoderStage final : public IVideoDecoderStage {
public:
    using SwitchCallback = std::function<void(const VideoCodecSwitchEvent&)>;

    /// Constructs dynamic video decoder with payload type mapping.
    explicit DynamicVideoDecoderStage(VideoDecoderMapConfig config = {});

    /// Destructor.
    ~DynamicVideoDecoderStage() override;

    /// Detects payload type, switches decoder if needed, and decodes RTP packet.
    auto process(core::network::RtpPacket packet) -> std::optional<DecodedVideoFrame> override;

    /// Returns currently active video codec.
    [[nodiscard]] auto codec() const noexcept -> VideoCodecType override;

    /// Checks whether active decoder strategy is operational.
    [[nodiscard]] auto isOperational() const noexcept -> bool override;

    /// Registers callback invoked once first frame after codec switch decodes.
    void setCodecSwitchCallback(SwitchCallback callback);

private:
    /// Maps an RTP payload type to a supported VideoCodecType.
    [[nodiscard]] auto resolveCodec(uint8_t payloadType) const noexcept -> std::optional<VideoCodecType>;

    /// Instantiates a fresh decoder strategy for the specified codec.
    void activateDecoder(VideoCodecType codec, uint8_t payloadType);

    /// Returns monotonic steady-clock timestamp in microseconds.
    [[nodiscard]] static auto currentSteadyUs() noexcept -> uint64_t;

    VideoDecoderMapConfig m_config{};
    VideoCodecType m_activeCodec{VideoCodecType::H264};
    VideoCodecType m_previousCodec{VideoCodecType::H264};
    uint8_t m_activePayloadType{96};
    bool m_hasActiveDecoder{false};
    bool m_awaitingSwitchRecovery{false};
    uint64_t m_switchStartUs{0};
    std::unique_ptr<IVideoDecoderStage> m_activeDecoder{};
    SwitchCallback m_switchCallback{};
};

} // namespace core::video
