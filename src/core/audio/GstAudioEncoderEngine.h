#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include <gst/gst.h>
#include <gst/app/gstappsrc.h>
#include <gst/app/gstappsink.h>

namespace core::audio {

/// Native C++ RAII wrapper managing a GStreamer audio encoding pipeline.
class GstAudioEncoderEngine {
public:
    /// Constructs engine with audio parameters.
    GstAudioEncoderEngine(const char* encoderPlugin, uint32_t sampleRate, uint32_t channels, uint32_t bitrateKbps);

    /// Destructor stops pipeline and releases GStreamer elements.
    ~GstAudioEncoderEngine();

    /// Feeds raw PCM buffer into appsrc and pulls encoded byte packet from appsink.
    auto encodeFrame(const uint8_t* rawData, size_t size, uint64_t ptsUs) -> std::optional<std::vector<uint8_t>>;

    /// Dynamically updates target bitrate on live encoder.
    void updateBitrate(uint32_t bitrateKbps);

    /// Checks if pipeline is initialized and operational.
    [[nodiscard]] auto isOperational() const noexcept -> bool;

private:
    /// Builds GStreamer element chain.
    void buildPipeline(const char* encoderPlugin, uint32_t sampleRate, uint32_t channels, uint32_t bitrateKbps);

    GstElement* m_pipeline{nullptr};
    GstAppSrc* m_appSrc{nullptr};
    GstAppSink* m_appSink{nullptr};
    GstElement* m_encoderElement{nullptr};
    bool m_operational{false};
};

} // namespace core::audio
