#include "GstEncoderEngine.h"

#include <cstring>
#include <string>

namespace core::video {

/// Constructs engine with given video parameters.
GstEncoderEngine::GstEncoderEngine(const char* encoder, uint32_t w, uint32_t h, uint32_t fps, uint32_t bitrate)
    : m_fps{fps} {
    if (!gst_is_initialized()) {
        gst_init(nullptr, nullptr);
    }

    buildPipeline(encoder, w, h, fps, bitrate);
}

/// Destructor stops pipeline and releases GStreamer elements.
GstEncoderEngine::~GstEncoderEngine() {
    if (m_pipeline) {
        gst_element_set_state(m_pipeline, GST_STATE_NULL);
        gst_object_unref(m_pipeline);
    }
}

/// Dynamically updates target bitrate on live encoder element.
void GstEncoderEngine::updateBitrate(uint32_t bitrateKbps) {
    if (!m_encoderElement) {
        return;
    }

    if (g_object_class_find_property(G_OBJECT_GET_CLASS(m_encoderElement), "bitrate")) {
        g_object_set(G_OBJECT(m_encoderElement), "bitrate", bitrateKbps, nullptr);
    } else if (g_object_class_find_property(G_OBJECT_GET_CLASS(m_encoderElement), "target-bitrate")) {
        g_object_set(G_OBJECT(m_encoderElement), "target-bitrate", bitrateKbps * 1000, nullptr);
    }
}

void
GstEncoderEngine::updateFrameRate(uint32_t fps)
{
    if(!m_encoderElement)
    {
        return;
    }

    m_fps = fps;

    if(g_object_class_find_property(G_OBJECT_GET_CLASS(m_encoderElement),
                                    "framerate"))
    {
        g_object_set(G_OBJECT(m_encoderElement), "framerate", fps, nullptr);
    }
}

void
GstEncoderEngine::updateResolution(uint32_t width, uint32_t height)
{
    if(!m_encoderElement)
    {
        return;
    }

    if(g_object_class_find_property(G_OBJECT_GET_CLASS(m_encoderElement),
                                    "width") &&
       g_object_class_find_property(G_OBJECT_GET_CLASS(m_encoderElement),
                                    "height"))
    {
        g_object_set(G_OBJECT(m_encoderElement), "width", width, nullptr);
        g_object_set(G_OBJECT(m_encoderElement), "height", height, nullptr);
    }
}

/// Checks if pipeline is initialized and operational.
auto GstEncoderEngine::isOperational() const noexcept -> bool {
    return m_operational;
}

/// Feeds raw RGB buffer into appsrc and retrieves encoded byte packet from appsink.
auto
GstEncoderEngine::encodeFrame(const uint8_t* rawData, size_t size,
                              uint64_t ptsUs)
  -> std::optional<std::pair<std::vector<uint8_t>, IsKeyFrame>>
{
    if (!m_operational || !rawData || size == 0) {
        return std::nullopt;
    }

    GstBuffer* inBuffer = gst_buffer_new_allocate(nullptr, size, nullptr);
    gst_buffer_fill(inBuffer, 0, rawData, size);
    GST_BUFFER_PTS(inBuffer) = ptsUs * 1000;
    GST_BUFFER_DTS(inBuffer) = ptsUs * 1000;
    GST_BUFFER_DURATION(inBuffer) = gst_util_uint64_scale_int(1, GST_SECOND, m_fps > 0 ? m_fps : 30);

    if (gst_app_src_push_buffer(m_appSrc, inBuffer) != GST_FLOW_OK) {
        return std::nullopt;
    }

    GstSample* sample = gst_app_sink_pull_sample(m_appSink);
    if (!sample) {
        return std::nullopt;
    }

    GstBuffer* outBuffer = gst_sample_get_buffer(sample);
    GstMapInfo map;
    gst_buffer_map(outBuffer, &map, GST_MAP_READ);

    std::vector<uint8_t> result(map.data, map.data + map.size);
    gst_buffer_unmap(outBuffer, &map);
    gst_sample_unref(sample);

    // is key frame?
    IsKeyFrame isKeyFrame = false;
    auto       flags      = GST_BUFFER_FLAGS(outBuffer);
    if(flags & GST_BUFFER_FLAG_DELTA_UNIT)
    {
        isKeyFrame = false;
    }
    else
    {
        isKeyFrame = true;
    }

    return std::make_pair(result, isKeyFrame);
}

/// Builds GStreamer element chain.
void GstEncoderEngine::buildPipeline(const char* enc, uint32_t w, uint32_t h, uint32_t fps, uint32_t bitrate) {
    std::string pipeStr = "appsrc name=src is-live=true format=time caps=video/x-raw,format=RGB,width=";
    pipeStr += std::to_string(w) + ",height=" + std::to_string(h) + ",framerate=" + std::to_string(fps) + "/1 ! ";
    pipeStr += "videoconvert ! video/x-raw,format=I420 ! ";

    if (std::string(enc) == "x264enc") {
        pipeStr += "x264enc name=enc tune=zerolatency speed-preset=ultrafast key-int-max=" + std::to_string(fps) +
                   " bitrate=" + std::to_string(bitrate) + " ! ";
        pipeStr += "video/x-h264,stream-format=byte-stream,profile=constrained-baseline ! ";
    } else {
        pipeStr += "vp8enc name=enc deadline=1 keyframe-max-dist=" + std::to_string(fps) +
                   " target-bitrate=" + std::to_string(bitrate * 1000) + " ! ";
    }

    pipeStr += "appsink name=sink emit-signals=false sync=false drop=false max-buffers=5";

    GError* error = nullptr;
    m_pipeline = gst_parse_launch(pipeStr.c_str(), &error);

    if (error || !m_pipeline) {
        if (error) g_error_free(error);
        return;
    }

    m_appSrc = GST_APP_SRC(gst_bin_get_by_name(GST_BIN(m_pipeline), "src"));
    m_appSink = GST_APP_SINK(gst_bin_get_by_name(GST_BIN(m_pipeline), "sink"));
    m_encoderElement = gst_bin_get_by_name(GST_BIN(m_pipeline), "enc");

    gst_element_set_state(m_pipeline, GST_STATE_PLAYING);
    m_operational = (m_appSrc && m_appSink && m_encoderElement);
}

} // namespace core::video
