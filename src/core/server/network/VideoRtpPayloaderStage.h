#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "EncodedVideoPacket.h"
#include "GstRtpPayloaderEngine.h"
#include "Pipeline.h"
#include "RtpPacket.h"

namespace core::network {

/// Configuration for Video RTP payloading.
struct VideoRtpConfig {
    uint8_t payloadTypeH264{96};
    uint8_t payloadTypeVp8{97};
    uint32_t ssrc{0x10203040};
};

/// Stage taking EncodedVideoPacket and producing RTP packets (rtph264pay / rtpvp8pay).
class VideoRtpPayloaderStage
    : public core::pipeline::IPipelineStage<core::video::EncodedVideoPacket, std::vector<RtpPacket>> {
public:
    /// Constructs stage with configuration.
    explicit VideoRtpPayloaderStage(VideoRtpConfig config);

    /// Destructor.
    ~VideoRtpPayloaderStage() override;

    /// Move constructor.
    VideoRtpPayloaderStage(VideoRtpPayloaderStage&&) noexcept;

    /// Move assignment.
    auto operator=(VideoRtpPayloaderStage&&) noexcept -> VideoRtpPayloaderStage&;


    /// Payloads encoded video packet into one or more RTP packets (handles MTU packetization).
    auto process(core::video::EncodedVideoPacket packet) -> std::optional<std::vector<RtpPacket>> override;

    /// Dynamically updates active SSRC.
    void setSsrc(uint32_t ssrc);

    /// Dynamically updates dynamic payload type for H.264.
    void setPayloadTypeH264(uint8_t pt);

    /// Dynamically updates dynamic payload type for VP8.
    void setPayloadTypeVp8(uint8_t pt);

private:
    /// Applies continuous monotonic sequence numbers across codec switches.
    void stampContinuousSequence(std::vector<RtpPacket>& packets) noexcept;

    VideoRtpConfig m_config{};
    std::unique_ptr<GstRtpPayloaderEngine> m_h264Engine{};
    std::unique_ptr<GstRtpPayloaderEngine> m_vp8Engine{};
    uint16_t m_nextSequenceNumber{1};
};

} // namespace core::network
