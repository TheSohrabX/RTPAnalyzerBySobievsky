#pragma once

#include <cstdint>
#include <functional>
#include <memory>

#include "IAudioDecoderStage.h"

namespace core::audio {

/// Payload-type mapping configuration for dynamic audio decoder switching.
struct AudioDecoderMapConfig {
    uint8_t payloadTypeOpus{98};
    uint8_t payloadTypePcmu{0};
};

/// Event emitted when dynamic audio decoder completes a codec switch.
struct AudioCodecSwitchEvent {
    AudioCodecType previousCodec{AudioCodecType::Opus};
    AudioCodecType newCodec{AudioCodecType::Opus};
    uint8_t payloadType{98};
    double recoveryPauseMs{0.0};
};

/// Dynamic audio decoder stage auto-switching strategy based on RTP Payload Type.
class DynamicAudioDecoderStage final : public IAudioDecoderStage {
public:
    using SwitchCallback = std::function<void(const AudioCodecSwitchEvent&)>;

    /// Constructs dynamic audio decoder with payload type mapping.
    explicit DynamicAudioDecoderStage(AudioDecoderMapConfig config = {});

    /// Destructor.
    ~DynamicAudioDecoderStage() override;

    /// Detects payload type, switches decoder if needed, and decodes RTP packet.
    auto process(core::network::RtpPacket packet) -> std::optional<DecodedAudioFrame> override;

    /// Returns currently active audio codec.
    [[nodiscard]] auto codec() const noexcept -> AudioCodecType override;

    /// Checks whether active decoder strategy is operational.
    [[nodiscard]] auto isOperational() const noexcept -> bool override;

    /// Registers callback invoked once first frame after codec switch decodes.
    void setCodecSwitchCallback(SwitchCallback callback);

private:
    /// Maps an RTP payload type to a supported AudioCodecType.
    [[nodiscard]] auto resolveCodec(uint8_t payloadType) const noexcept -> std::optional<AudioCodecType>;

    /// Instantiates a fresh decoder strategy for the specified codec.
    void activateDecoder(AudioCodecType codec, uint8_t payloadType);

    /// Returns monotonic steady-clock timestamp in microseconds.
    [[nodiscard]] static auto currentSteadyUs() noexcept -> uint64_t;

    AudioDecoderMapConfig m_config{};
    AudioCodecType m_activeCodec{AudioCodecType::Opus};
    AudioCodecType m_previousCodec{AudioCodecType::Opus};
    uint8_t m_activePayloadType{98};
    bool m_hasActiveDecoder{false};
    bool m_awaitingSwitchRecovery{false};
    uint64_t m_switchStartUs{0};
    std::unique_ptr<IAudioDecoderStage> m_activeDecoder{};
    SwitchCallback m_switchCallback{};
};

} // namespace core::audio
