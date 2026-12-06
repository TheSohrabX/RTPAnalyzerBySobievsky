#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <gst/app/gstappsink.h>
#include <gst/app/gstappsrc.h>
#include <gst/gst.h>

#include "IAudioEncoderStage.h"

namespace core::audio {

/// Parameter bundle for initializing a GStreamer audio encoder pipeline.
struct GstAudioEncoderParams {
    std::string encoderPlugin{"opusenc"};
    uint32_t sampleRate{48'000};
    uint32_t channels{2};
    uint32_t bitrateKbps{64};
    AudioQualityProfile qualityProfile{AudioQualityProfile::Music};
};

/// Native C++ RAII wrapper managing a GStreamer audio encoding pipeline.
class GstAudioEncoderEngine {
public:
    /// Constructs engine with audio encoder parameters.
    explicit GstAudioEncoderEngine(GstAudioEncoderParams params);

    /// Destructor stops pipeline and releases all GStreamer references.
    ~GstAudioEncoderEngine();

    /// Feeds raw PCM buffer into appsrc and pulls encoded byte packet from appsink.
    auto encodeFrame(const uint8_t* rawData, size_t size, uint64_t ptsUs) -> std::optional<std::vector<uint8_t>>;

    /// Dynamically updates target bitrate on live encoder.
    void updateBitrate(uint32_t bitrateKbps);

    /// Dynamically updates Opus quality profile (Voice vs. Music).
    void updateQualityProfile(AudioQualityProfile profile);

    /// Checks if pipeline is initialized and operational.
    [[nodiscard]] auto isOperational() const noexcept -> bool;

private:
    /// Builds GStreamer element chain from current parameters.
    void buildPipeline(const GstAudioEncoderParams& params);

    /// Releases all GStreamer handles cleanly.
    void tearDownPipeline();

    /// Applies Opus bandwidth, complexity, and audio-type settings.
    void applyOpusQuality(AudioQualityProfile profile);

    GstElement* m_pipeline{nullptr};
    GstAppSrc* m_appSrc{nullptr};
    GstAppSink* m_appSink{nullptr};
    GstElement* m_encoderElement{nullptr};
    bool m_isOpus{false};
    bool m_operational{false};
};

} // namespace core::audio
