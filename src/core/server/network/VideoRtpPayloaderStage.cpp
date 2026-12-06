#include "VideoRtpPayloaderStage.h"

namespace core::network {

namespace {

/// Builds H.264 RTP payloader parameters with periodic SPS/PPS config repetition.
auto makeH264PayloaderParams(const VideoRtpConfig& config) -> GstPayloaderParams {
    return GstPayloaderParams{
        .payloaderChain = "h264parse config-interval=-1 ! rtph264pay config-interval=-1",
        .inputCaps = "video/x-h264,stream-format=byte-stream",
        .payloadType = config.payloadTypeH264,
        .ssrc = config.ssrc
    };
}

/// Builds VP8 RTP payloader parameters.
auto makeVp8PayloaderParams(const VideoRtpConfig& config) -> GstPayloaderParams {
    return GstPayloaderParams{
        .payloaderChain = "rtpvp8pay",
        .inputCaps = "video/x-vp8",
        .payloadType = config.payloadTypeVp8,
        .ssrc = config.ssrc
    };
}

} // namespace

/// Constructs stage with configuration.
VideoRtpPayloaderStage::VideoRtpPayloaderStage(VideoRtpConfig config)
    : m_config{config},
      m_h264Engine{std::make_unique<GstRtpPayloaderEngine>(makeH264PayloaderParams(config))},
      m_vp8Engine{std::make_unique<GstRtpPayloaderEngine>(makeVp8PayloaderParams(config))} {
}

/// Destructor.
VideoRtpPayloaderStage::~VideoRtpPayloaderStage() = default;

/// Move constructor.
VideoRtpPayloaderStage::VideoRtpPayloaderStage(VideoRtpPayloaderStage&&) noexcept = default;

/// Move assignment.
auto VideoRtpPayloaderStage::operator=(VideoRtpPayloaderStage&&) noexcept -> VideoRtpPayloaderStage& = default;

/// Payloads encoded video packet into one or more RTP packets.
auto VideoRtpPayloaderStage::process(core::video::EncodedVideoPacket packet) -> std::optional<std::vector<RtpPacket>> {
    if (!packet.isValid()) {
        return std::nullopt;
    }

    auto& engine = (packet.codec() == core::video::VideoCodecType::H264) ? m_h264Engine : m_vp8Engine;

    if (!engine || !engine->isOperational()) {
        return std::nullopt;
    }

    const auto& payload = packet.payload();
    auto packets = engine->packetize(payload.data(), payload.size(), packet.ptsUs());

    if (packets.empty()) {
        return std::nullopt;
    }

    stampContinuousSequence(packets);
    return packets;
}

/// Applies continuous monotonic sequence numbers across codec switches.
void VideoRtpPayloaderStage::stampContinuousSequence(std::vector<RtpPacket>& packets) noexcept {
    for (auto& packet : packets) {
        packet.setSequenceNumber(m_nextSequenceNumber++);
    }
}

/// Dynamically updates active SSRC.
void VideoRtpPayloaderStage::setSsrc(uint32_t ssrc) {
    m_config.ssrc = ssrc;

    if (m_h264Engine) {
        m_h264Engine->updateSsrc(ssrc);
    }

    if (m_vp8Engine) {
        m_vp8Engine->updateSsrc(ssrc);
    }
}

/// Dynamically updates dynamic payload type for H.264.
void VideoRtpPayloaderStage::setPayloadTypeH264(uint8_t pt) {
    m_config.payloadTypeH264 = pt;

    if (m_h264Engine) {
        m_h264Engine->updatePayloadType(pt);
    }
}

/// Dynamically updates dynamic payload type for VP8.
void VideoRtpPayloaderStage::setPayloadTypeVp8(uint8_t pt) {
    m_config.payloadTypeVp8 = pt;

    if (m_vp8Engine) {
        m_vp8Engine->updatePayloadType(pt);
    }
}

} // namespace core::network
