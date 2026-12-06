#pragma once

#include <memory>
#include <optional>
#include <utility>

#include "IAudioEncoderStage.h"
#include "OpusEncoderStage.h"
#include "PcmuEncoderStage.h"

namespace core::audio {

/// Dynamic audio encoder switcher (Strategy Pattern) supporting on-the-fly codec changes.
class DynamicAudioEncoderStage : public IAudioEncoderStage {
public:
    /// Constructs dispatcher with initial configuration.
    explicit DynamicAudioEncoderStage(AudioEncoderConfig config);

    /// Destructor.
    ~DynamicAudioEncoderStage() override;

    /// Encodes a raw audio frame using active strategy.
    auto process(RawAudioFrame frame) -> std::optional<EncodedAudioPacket> override;

    /// Dynamically switches codec without stopping pipeline.
    void switchCodec(AudioCodecType newCodec);

    /// Dynamically updates target bitrate.
    void setBitrate(uint32_t bitrateKbps) override;

    /// Dynamically updates audio quality profile.
    void setQualityProfile(AudioQualityProfile profile) override;

    /// Returns current active codec.
    [[nodiscard]] auto codec() const noexcept -> AudioCodecType override;

private:
    /// Re-creates encoder according to selected codec.
    void recreateEncoder();

    AudioEncoderConfig m_config{};
    std::unique_ptr<IAudioEncoderStage> m_activeEncoder{};
};

} // namespace core::audio
