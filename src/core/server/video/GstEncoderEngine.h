#pragma once

#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <gst/app/gstappsink.h>
#include <gst/app/gstappsrc.h>
#include <gst/gst.h>

namespace core::video {

/// Parameter bundle for initializing a GStreamer video encoder pipeline.
struct GstVideoEncoderParams {
    std::string encoderPlugin{"x264enc"};
    uint32_t inputWidth{640};
    uint32_t inputHeight{480};
    uint32_t outputWidth{640};
    uint32_t outputHeight{480};
    uint32_t fps{30};
    uint32_t bitrateKbps{2000};
};

/// Result produced by encoding a single raw RGB video frame.
struct EncodedFrameResult {
    std::vector<uint8_t> bytes{};
    bool isKeyFrame{false};
};

/// Native C++ RAII wrapper managing a GStreamer video encoding pipeline.
class GstEncoderEngine {
public:
    /// Constructs engine with given video encoder parameters.
    explicit GstEncoderEngine(GstVideoEncoderParams params);

    /// Destructor stops pipeline and releases all GStreamer references.
    ~GstEncoderEngine();

    /// Feeds raw RGB buffer into appsrc and pulls encoded packet from appsink.
    auto encodeFrame(const uint8_t* rawData, size_t size, uint64_t ptsUs) -> std::optional<EncodedFrameResult>;

    /// Dynamically updates target bitrate on the live encoder element.
    void updateBitrate(uint32_t bitrateKbps);

    /// Dynamically updates target output framerate without dropping the session.
    void updateFrameRate(uint32_t fps);

    /// Dynamically updates target output resolution via live pipeline scaling.
    void updateResolution(uint32_t width, uint32_t height);

    /// Checks if pipeline is initialized and operational.
    [[nodiscard]] auto isOperational() const noexcept -> bool;

private:
    /// Builds the GStreamer element chain from current parameters.
    void buildPipeline();

    /// Constructs the GStreamer launch pipeline description string.
    [[nodiscard]] auto createPipelineDescription() const -> std::string;

    /// Releases all GStreamer element and pipeline references safely.
    void tearDownPipeline();

    /// Checks whether a frame at ptsUs should be encoded under current output fps.
    [[nodiscard]] auto shouldEncodeFrame(uint64_t ptsUs) -> bool;

    /// Wraps raw RGB pixels into a timestamped GStreamer buffer.
    [[nodiscard]] auto createInputBuffer(const uint8_t* rawData, size_t size, uint64_t ptsUs) const -> GstBuffer*;

    /// Pulls and maps one encoded sample from appsink with bounded timeout.
    [[nodiscard]] auto pullEncodedSample() -> std::optional<EncodedFrameResult>;

    /// Updates input dimensions when incoming frame dimensions change.
    void syncInputDimensions(size_t frameSizeBytes);

    GstVideoEncoderParams m_params{};
    mutable std::mutex m_mutex{};
    GstElement* m_pipeline{nullptr};
    GstAppSrc* m_appSrc{nullptr};
    GstAppSink* m_appSink{nullptr};
    GstElement* m_encoderElement{nullptr};
    uint64_t m_lastEncodedPtsUs{0};
    bool m_hasEncodedFrame{false};
    bool m_operational{false};
};

} // namespace core::video
