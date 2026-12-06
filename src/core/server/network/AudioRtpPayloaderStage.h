#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "EncodedAudioPacket.h"
#include "GstRtpPayloaderEngine.h"
#include "Pipeline.h"
#include "RtpPacket.h"

namespace core::network {

/// Configuration for Audio RTP payloading.
struct AudioRtpConfig {
    uint8_t payloadTypeOpus{98};
    uint8_t payloadTypePcmu{0}; // Static PT 0 per RFC 3551
    uint32_t ssrc{0x50607080};
};

/// Stage taking EncodedAudioPacket and producing RTP packets (rtpopuspay / rtppcmupay).
class AudioRtpPayloaderStage
    : public core::pipeline::IPipelineStage<core::audio::EncodedAudioPacket, std::vector<RtpPacket>> {
public:
    /// Constructs audio RTP payloader stage.
    explicit AudioRtpPayloaderStage(AudioRtpConfig config);

    /// Destructor.
    ~AudioRtpPayloaderStage() override;

    /// Move constructor.
    AudioRtpPayloaderStage(AudioRtpPayloaderStage&&) noexcept;

    /// Move assignment.
    auto operator=(AudioRtpPayloaderStage&&) noexcept -> AudioRtpPayloaderStage&;


    /// Payloads encoded audio packet into RTP packets.
    auto process(core::audio::EncodedAudioPacket packet) -> std::optional<std::vector<RtpPacket>> override;

    /// Dynamically updates SSRC.
    void setSsrc(uint32_t ssrc);

    /// Dynamically updates dynamic payload type for Opus.
    void setPayloadTypeOpus(uint8_t pt);

private:
    /// Applies continuous monotonic sequence numbers across codec switches.
    void stampContinuousSequence(std::vector<RtpPacket>& packets) noexcept;

    AudioRtpConfig m_config{};
    std::unique_ptr<GstRtpPayloaderEngine> m_opusEngine{};
    std::unique_ptr<GstRtpPayloaderEngine> m_pcmuEngine{};
    uint16_t m_nextSequenceNumber{1};
};

} // namespace core::network
