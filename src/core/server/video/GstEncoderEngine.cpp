#include "GstEncoderEngine.h"

#include <cstring>

namespace core::video {

namespace {

constexpr GstClockTime kPullSampleTimeoutNs = 150 * GST_MSECOND;
constexpr uint64_t kHighFpsMinIntervalUs = 20'000ULL;
constexpr uint64_t kLowFpsToleranceNum = 750'000ULL;

/// Safely unreferences and clears a GStreamer element pointer.
template <typename T>
void releaseGstRef(T*& ptr) noexcept {
    if (ptr) {
        gst_object_unref(ptr);
        ptr = nullptr;
    }
}

/// Builds the codec-specific GStreamer encoder segment with accurate rate control.
auto buildEncoderSegment(const GstVideoEncoderParams& params, uint32_t fps) -> std::string {
    if (params.encoderPlugin == "x264enc") {
        return "x264enc name=enc tune=zerolatency speed-preset=ultrafast aud=true vbv-buf-capacity=300 "
               "key-int-max=" + std::to_string(fps) + " bitrate=" + std::to_string(params.bitrateKbps) +
               " ! video/x-h264,stream-format=byte-stream,profile=constrained-baseline ! ";
    }

    return "vp8enc name=enc deadline=1 cpu-used=10 threads=4 token-partitions=2 end-usage=cbr "
           "buffer-initial-size=500 buffer-optimal-size=600 buffer-size=1000 undershoot=25 overshoot=25 "
           "max-intra-bitrate=300 keyframe-max-dist=" + std::to_string(fps) +
           " target-bitrate=" + std::to_string(params.bitrateKbps * 1000) + " ! ";
}

} // namespace

/// Constructs engine with given video encoder parameters.
GstEncoderEngine::GstEncoderEngine(GstVideoEncoderParams params) : m_params{std::move(params)} {
    if (!gst_is_initialized()) {
        gst_init(nullptr, nullptr);
    }

    buildPipeline();
}

/// Destructor stops pipeline and releases all GStreamer references.
GstEncoderEngine::~GstEncoderEngine() {
    std::lock_guard<std::mutex> lock{m_mutex};
    tearDownPipeline();
}

/// Dynamically updates target bitrate on the live encoder element.
void GstEncoderEngine::updateBitrate(uint32_t bitrateKbps) {
    std::lock_guard<std::mutex> lock{m_mutex};
    m_params.bitrateKbps = bitrateKbps;

    if (!m_encoderElement) {
        return;
    }

    if (g_object_class_find_property(G_OBJECT_GET_CLASS(m_encoderElement), "bitrate")) {
        g_object_set(G_OBJECT(m_encoderElement), "bitrate", static_cast<guint>(bitrateKbps), nullptr);
    } else if (g_object_class_find_property(G_OBJECT_GET_CLASS(m_encoderElement), "target-bitrate")) {
        g_object_set(G_OBJECT(m_encoderElement), "target-bitrate", static_cast<gint>(bitrateKbps * 1000), nullptr);
    }
}

/// Dynamically updates target output framerate and caps without dropping session.
void GstEncoderEngine::updateFrameRate(uint32_t fps) {
    std::lock_guard<std::mutex> lock{m_mutex};

    if (fps == 0 || m_params.fps == fps) {
        return;
    }

    m_params.fps = fps;
    m_hasEncodedFrame = false;
    buildPipeline();
}

/// Dynamically updates target output resolution via live pipeline scaling.
void GstEncoderEngine::updateResolution(uint32_t width, uint32_t height) {
    std::lock_guard<std::mutex> lock{m_mutex};

    if (width == 0 || height == 0) {
        return;
    }

    if (m_params.outputWidth == width && m_params.outputHeight == height) {
        return;
    }

    m_params.outputWidth = width;
    m_params.outputHeight = height;
    buildPipeline();
}

/// Checks if pipeline is initialized and operational.
auto GstEncoderEngine::isOperational() const noexcept -> bool {
    std::lock_guard<std::mutex> lock{m_mutex};
    return m_operational;
}

/// Feeds raw RGB buffer into appsrc and pulls encoded packet from appsink.
auto GstEncoderEngine::encodeFrame(const uint8_t* rawData, size_t size, uint64_t ptsUs)
    -> std::optional<EncodedFrameResult> {
    std::lock_guard<std::mutex> lock{m_mutex};

    if (!m_operational || !rawData || size == 0 || !shouldEncodeFrame(ptsUs)) {
        return std::nullopt;
    }

    syncInputDimensions(size);
    GstBuffer* inBuffer = createInputBuffer(rawData, size, ptsUs);

    if (gst_app_src_push_buffer(m_appSrc, inBuffer) != GST_FLOW_OK) {
        return std::nullopt;
    }

    return pullEncodedSample();
}

/// Checks whether a frame at ptsUs should be encoded under current output fps.
auto GstEncoderEngine::shouldEncodeFrame(uint64_t ptsUs) -> bool {
    const uint32_t targetFps = (m_params.fps > 0) ? m_params.fps : 30;
    const uint64_t minIntervalUs = (targetFps >= 30) ? kHighFpsMinIntervalUs : (kLowFpsToleranceNum / targetFps);

    if (m_hasEncodedFrame && ptsUs >= m_lastEncodedPtsUs && (ptsUs - m_lastEncodedPtsUs) < minIntervalUs) {
        return false;
    }

    m_lastEncodedPtsUs = ptsUs;
    m_hasEncodedFrame = true;
    return true;
}

/// Updates input dimensions when incoming frame dimensions change.
void GstEncoderEngine::syncInputDimensions(size_t frameSizeBytes) {
    const size_t expected = static_cast<size_t>(m_params.inputWidth) * m_params.inputHeight * 3;

    if (frameSizeBytes == expected) {
        return;
    }

    if (frameSizeBytes == static_cast<size_t>(m_params.outputWidth) * m_params.outputHeight * 3) {
        m_params.inputWidth = m_params.outputWidth;
        m_params.inputHeight = m_params.outputHeight;
        buildPipeline();
    }
}

/// Wraps raw RGB pixels into a timestamped GStreamer buffer.
auto GstEncoderEngine::createInputBuffer(const uint8_t* rawData, size_t size, uint64_t ptsUs) const -> GstBuffer* {
    const uint32_t targetFps = (m_params.fps > 0) ? m_params.fps : 30;
    GstBuffer* inBuffer = gst_buffer_new_allocate(nullptr, size, nullptr);
    gst_buffer_fill(inBuffer, 0, rawData, size);
    GST_BUFFER_PTS(inBuffer) = ptsUs * 1000;
    GST_BUFFER_DTS(inBuffer) = ptsUs * 1000;
    GST_BUFFER_DURATION(inBuffer) = gst_util_uint64_scale_int(1, GST_SECOND, static_cast<gint>(targetFps));
    return inBuffer;
}

/// Pulls and maps one encoded sample from appsink with bounded timeout.
auto GstEncoderEngine::pullEncodedSample() -> std::optional<EncodedFrameResult> {
    GstSample* sample = gst_app_sink_try_pull_sample(m_appSink, kPullSampleTimeoutNs);

    if (!sample) {
        return std::nullopt;
    }

    GstBuffer* outBuffer = gst_sample_get_buffer(sample);
    const bool isKeyFrame = !GST_BUFFER_FLAG_IS_SET(outBuffer, GST_BUFFER_FLAG_DELTA_UNIT);
    GstMapInfo map{};
    gst_buffer_map(outBuffer, &map, GST_MAP_READ);
    std::vector<uint8_t> bytes(map.data, map.data + map.size);
    gst_buffer_unmap(outBuffer, &map);
    gst_sample_unref(sample);
    return EncodedFrameResult{std::move(bytes), isKeyFrame};
}

/// Constructs the GStreamer launch pipeline description string.
auto GstEncoderEngine::createPipelineDescription() const -> std::string {
    const uint32_t fps = (m_params.fps > 0) ? m_params.fps : 30;
    const std::string capsTail = ",framerate=" + std::to_string(fps) + "/1,pixel-aspect-ratio=1/1";
    const bool needsScale = (m_params.inputWidth != m_params.outputWidth) ||
                            (m_params.inputHeight != m_params.outputHeight);

    const std::string scaleStage = needsScale ? " ! videoscale n-threads=4 add-borders=true" : "";

    std::string desc = "appsrc name=src is-live=true block=false format=time caps=video/x-raw,format=RGB,width=" +
                       std::to_string(m_params.inputWidth) + ",height=" + std::to_string(m_params.inputHeight) +
                       capsTail + " ! videoconvert n-threads=4" + scaleStage + " ! video/x-raw,format=I420,width=" +
                       std::to_string(m_params.outputWidth) + ",height=" + std::to_string(m_params.outputHeight) +
                       capsTail + " ! " + buildEncoderSegment(m_params, fps);

    return desc + "appsink name=sink emit-signals=false sync=false drop=true max-buffers=1";
}

/// Builds the GStreamer element chain from current parameters.
void GstEncoderEngine::buildPipeline() {
    tearDownPipeline();
    GError* error = nullptr;
    m_pipeline = gst_parse_launch(createPipelineDescription().c_str(), &error);

    if (error || !m_pipeline) {
        if (error) {
            g_error_free(error);
        }

        return;
    }

    m_appSrc = GST_APP_SRC(gst_bin_get_by_name(GST_BIN(m_pipeline), "src"));
    m_appSink = GST_APP_SINK(gst_bin_get_by_name(GST_BIN(m_pipeline), "sink"));
    m_encoderElement = gst_bin_get_by_name(GST_BIN(m_pipeline), "enc");
    gst_element_set_state(m_pipeline, GST_STATE_PLAYING);
    m_operational = (m_appSrc != nullptr && m_appSink != nullptr && m_encoderElement != nullptr);
}

/// Releases all GStreamer element and pipeline references safely.
void GstEncoderEngine::tearDownPipeline() {
    m_operational = false;

    if (m_pipeline) {
        gst_element_set_state(m_pipeline, GST_STATE_NULL);
    }

    releaseGstRef(m_appSrc);
    releaseGstRef(m_appSink);
    releaseGstRef(m_encoderElement);
    releaseGstRef(m_pipeline);
}

} // namespace core::video
