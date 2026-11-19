#include "GstAudioEncoderEngine.h"

#include <cstring>
#include <string>

namespace core::audio {

/// Constructs engine with audio parameters.
GstAudioEncoderEngine::GstAudioEncoderEngine(const char* enc, uint32_t rate, uint32_t ch, uint32_t bitrate) {
    if (!gst_is_initialized()) {
        gst_init(nullptr, nullptr);
    }

    buildPipeline(enc, rate, ch, bitrate);
}

/// Destructor stops pipeline and releases GStreamer elements.
GstAudioEncoderEngine::~GstAudioEncoderEngine() {
    if (m_pipeline) {
        gst_element_set_state(m_pipeline, GST_STATE_NULL);
        gst_object_unref(m_pipeline);
    }
}

/// Dynamically updates target bitrate on live encoder.
void GstAudioEncoderEngine::updateBitrate(uint32_t bitrateKbps) {
    if (!m_encoderElement) {
        return;
    }

    if (g_object_class_find_property(G_OBJECT_GET_CLASS(m_encoderElement), "bitrate")) {
        g_object_set(G_OBJECT(m_encoderElement), "bitrate", bitrateKbps * 1000, nullptr);
    }
}

/// Checks if pipeline is initialized and operational.
auto GstAudioEncoderEngine::isOperational() const noexcept -> bool {
    return m_operational;
}

/// Feeds raw PCM buffer into appsrc and pulls encoded byte packet from appsink.
auto GstAudioEncoderEngine::encodeFrame(const uint8_t* rawData, size_t size, uint64_t ptsUs)
    -> std::optional<std::vector<uint8_t>> {
    if (!m_operational || !rawData || size == 0) {
        return std::nullopt;
    }

    GstBuffer* inBuffer = gst_buffer_new_allocate(nullptr, size, nullptr);
    gst_buffer_fill(inBuffer, 0, rawData, size);
    GST_BUFFER_PTS(inBuffer) = ptsUs * 1000;
    GST_BUFFER_DTS(inBuffer) = ptsUs * 1000;
    GST_BUFFER_DURATION(inBuffer) = 20 * GST_MSECOND;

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

    return result;
}

/// Builds GStreamer element chain.
void GstAudioEncoderEngine::buildPipeline(const char* enc, uint32_t rate, uint32_t ch, uint32_t bitrate) {
    std::string pipeStr = "appsrc name=src is-live=true format=time caps=audio/x-raw,format=S16LE,layout=interleaved,rate=";
    pipeStr += std::to_string(rate) + ",channels=" + std::to_string(ch) + " ! ";
    pipeStr += "audioconvert ! ";

    if (std::string(enc) == "opusenc") {
        pipeStr += "audioresample ! ";
        pipeStr += "opusenc name=enc bitrate=" + std::to_string(bitrate * 1000) + " audio-type=generic ! ";
    } else {
        pipeStr += "audioresample ! audioconvert ! audio/x-raw,format=S16LE,rate=8000,channels=1 ! ";
        pipeStr += "mulawenc name=enc ! ";
    }

    pipeStr += "appsink name=sink emit-signals=false sync=false drop=false max-buffers=10";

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

} // namespace core::audio
