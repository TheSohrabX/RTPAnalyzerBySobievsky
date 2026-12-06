#pragma once

#include <cstdint>
#include <optional>

#include "EncodedAudioPacket.h"
#include "Pipeline.h"
#include "RawAudioFrame.h"

namespace core::audio {

/// Distinct Opus quality profiles for audio quality evaluation.
enum class AudioQualityProfile {
    Voice,
    Music
};

/// Dynamic audio encoder configuration parameters.
struct AudioEncoderConfig {
    AudioCodecType codec{AudioCodecType::Opus};
    uint32_t sampleRate{48'000};
    uint32_t channelCount{2};
    uint32_t bitrateKbps{64};
    AudioQualityProfile qualityProfile{AudioQualityProfile::Music};
};

/// Pure abstract interface for audio encoder stages (Strategy Pattern).
class IAudioEncoderStage : public core::pipeline::IPipelineStage<RawAudioFrame, EncodedAudioPacket> {
public:
    /// Virtual destructor.
    ~IAudioEncoderStage() override = default;

    /// Encodes a raw audio frame into an encoded packet.
    auto process(RawAudioFrame frame) -> std::optional<EncodedAudioPacket> override = 0;

    /// Dynamically updates target bitrate in kbps.
    virtual void setBitrate(uint32_t bitrateKbps) = 0;

    /// Dynamically updates audio quality profile (e.g., Voice vs. Music).
    virtual void setQualityProfile(AudioQualityProfile profile) = 0;

    /// Queries current codec type.
    [[nodiscard]] virtual auto codec() const noexcept -> AudioCodecType = 0;
};

} // namespace core::audio
