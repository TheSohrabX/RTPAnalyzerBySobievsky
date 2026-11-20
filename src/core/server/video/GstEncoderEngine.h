#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include <gst/gst.h>
#include <gst/app/gstappsrc.h>
#include <gst/app/gstappsink.h>

namespace core::video {

/// Native C++ RAII wrapper managing a GStreamer encoding pipeline.
class GstEncoderEngine {
    using IsKeyFrame = bool;

public:
    /// Constructs engine with given video parameters.
    GstEncoderEngine(const char* encoderPlugin, uint32_t width, uint32_t height, uint32_t fps, uint32_t bitrateKbps);

    /// Destructor stops pipeline and releases GStreamer elements.
    ~GstEncoderEngine();

    /// Feeds raw RGB buffer into appsrc and retrieves encoded byte packet from appsink.
    auto encodeFrame(const uint8_t* rawData, size_t size, uint64_t ptsUs)
      -> std::optional<std::pair<std::vector<uint8_t>, IsKeyFrame>>;

    /// Dynamically updates target bitrate on live encoder element.
    void updateBitrate(uint32_t bitrateKbps);

    /// Checks if pipeline is initialized and operational.
    [[nodiscard]] auto isOperational() const noexcept -> bool;

private:
    /// Builds GStreamer element chain.
    void buildPipeline(const char* encoderPlugin, uint32_t width, uint32_t height, uint32_t fps, uint32_t bitrateKbps);

    GstElement* m_pipeline{nullptr};
    GstAppSrc* m_appSrc{nullptr};
    GstAppSink* m_appSink{nullptr};
    GstElement* m_encoderElement{nullptr};
    uint32_t m_fps{30};
    bool m_operational{false};
};

} // namespace core::video
