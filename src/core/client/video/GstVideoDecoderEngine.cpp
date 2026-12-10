#include "GstVideoDecoderEngine.h"

#include <chrono>
#include <cstring>
#include <vector>

#include <gst/video/video.h>

namespace core::video {

namespace {

constexpr GstClockTime kMarkerPullTimeoutNs = 5 * GST_MSECOND;

/// Safely unreferences and clears a GStreamer element handle.
template <typename T>
void releaseGstRef(T*& ptr) noexcept {
    if (ptr) {
        gst_object_unref(ptr);
        ptr = nullptr;
    }
}

/// Returns current steady-clock timestamp in microseconds.
auto currentSteadyUs() noexcept -> uint64_t {
    const auto epoch = std::chrono::steady_clock::now().time_since_epoch();
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(epoch).count());
}

} // namespace

/// Constructs decoder engine with RTP caps and depay/decode element chain.
GstVideoDecoderEngine::GstVideoDecoderEngine(GstVideoDecoderParams params) {
    if (!gst_is_initialized()) {
        gst_init(nullptr, nullptr);
    }

    buildPipeline(params);
}

/// Destructor stops pipeline and releases all GStreamer handles.
GstVideoDecoderEngine::~GstVideoDecoderEngine() {
    tearDownPipeline();
}

/// Returns true if the GStreamer pipeline initialized cleanly.
auto GstVideoDecoderEngine::isOperational() const noexcept -> bool {
    return m_operational;
}

/// Pushes one RTP packet into appsrc and pulls an RGBA RawVideoFrame if ready.
auto GstVideoDecoderEngine::decodeRtpPacket(const core::network::RtpPacket& packet) -> std::optional<RawVideoFrame> {
    if (!m_operational || !packet.isValid()) {
        return std::nullopt;
    }

    const auto wire = packet.serialize();
    GstBuffer* inBuffer = gst_buffer_new_allocate(nullptr, wire.size(), nullptr);
    gst_buffer_fill(inBuffer, 0, wire.data(), wire.size());

    if (gst_app_src_push_buffer(m_appSrc, inBuffer) != GST_FLOW_OK) {
        return std::nullopt;
    }

    const GstClockTime timeout = packet.marker() ? kMarkerPullTimeoutNs : 0;
    GstSample* sample = gst_app_sink_try_pull_sample(m_appSink, timeout);

    if (!sample) {
        return std::nullopt;
    }

    auto frame = extractRawFrame(sample);
    gst_sample_unref(sample);
    return frame;
}

/// Extracts tightly-packed RGBA frame and dynamic dimensions from GstSample.
auto GstVideoDecoderEngine::extractRawFrame(GstSample* sample) -> std::optional<RawVideoFrame> {
    GstCaps* caps = gst_sample_get_caps(sample);
    GstBuffer* buffer = gst_sample_get_buffer(sample);
    GstVideoInfo info{};

    if (!caps || !buffer || !gst_video_info_from_caps(&info, caps)) {
        return std::nullopt;
    }

    const uint32_t w = static_cast<uint32_t>(GST_VIDEO_INFO_WIDTH(&info));
    const uint32_t h = static_cast<uint32_t>(GST_VIDEO_INFO_HEIGHT(&info));
    const size_t rowBytes = static_cast<size_t>(w) * 4;
    const size_t stride = static_cast<size_t>(GST_VIDEO_INFO_PLANE_STRIDE(&info, 0));
    GstMapInfo map{};

    if (!gst_buffer_map(buffer, &map, GST_MAP_READ)) {
        return std::nullopt;
    }

    std::vector<uint8_t> pixels(rowBytes * h);

    for (uint32_t y = 0; y < h; ++y) {
        std::memcpy(pixels.data() + (y * rowBytes), map.data + (y * stride), rowBytes);
    }

    gst_buffer_unmap(buffer, &map);
    const VideoFrameFormat fmt{w, h, 30, PixelFormat::Rgba32};
    return RawVideoFrame{fmt, std::move(pixels), currentSteadyUs()};
}

/// Builds GStreamer pipeline from parameters.
void GstVideoDecoderEngine::buildPipeline(const GstVideoDecoderParams& params) {
    tearDownPipeline();

    const std::string desc = "appsrc name=src is-live=true do-timestamp=true format=time caps=" + params.inputCaps +
                             " ! " + params.depayDecodeChain +
                             " ! videoconvert n-threads=4 ! video/x-raw,format=RGBA ! appsink name=sink "
                             "emit-signals=false sync=false drop=true max-buffers=1";

    GError* error{nullptr};
    m_pipeline = gst_parse_launch(desc.c_str(), &error);

    if (error || !m_pipeline) {
        if (error) {
            g_error_free(error);
        }

        return;
    }

    m_appSrc = GST_APP_SRC(gst_bin_get_by_name(GST_BIN(m_pipeline), "src"));
    m_appSink = GST_APP_SINK(gst_bin_get_by_name(GST_BIN(m_pipeline), "sink"));
    gst_element_set_state(m_pipeline, GST_STATE_PLAYING);
    m_operational = (m_appSrc != nullptr && m_appSink != nullptr);
}

/// Stops pipeline and releases all GStreamer references safely.
void GstVideoDecoderEngine::tearDownPipeline() {
    m_operational = false;

    if (m_pipeline) {
        gst_element_set_state(m_pipeline, GST_STATE_NULL);
    }

    releaseGstRef(m_appSrc);
    releaseGstRef(m_appSink);
    releaseGstRef(m_pipeline);
}

} // namespace core::video
