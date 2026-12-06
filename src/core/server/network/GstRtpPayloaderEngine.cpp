#include "GstRtpPayloaderEngine.h"

namespace core::network {

namespace {

/// Safely unreferences and nulls a GStreamer element handle.
template <typename T>
void releaseGstHandle(T*& handle) noexcept {
    if (handle) {
        gst_object_unref(handle);
        handle = nullptr;
    }
}

} // namespace

/// Constructs engine with payloader element and RTP clock configuration.
GstRtpPayloaderEngine::GstRtpPayloaderEngine(GstPayloaderParams params) {
    if (!gst_is_initialized()) {
        gst_init(nullptr, nullptr);
    }

    buildPipeline(params);
}

/// Destructor stops pipeline and releases all GStreamer references.
GstRtpPayloaderEngine::~GstRtpPayloaderEngine() {
    tearDownPipeline();
}

/// Dynamically updates RTP payload type (PT) on the live pipeline.
void GstRtpPayloaderEngine::updatePayloadType(uint8_t pt) {
    if (m_payloaderElement) {
        g_object_set(G_OBJECT(m_payloaderElement), "pt", static_cast<guint>(pt), nullptr);
    }
}

/// Dynamically updates SSRC on the live pipeline.
void GstRtpPayloaderEngine::updateSsrc(uint32_t ssrc) {
    if (m_payloaderElement) {
        g_object_set(G_OBJECT(m_payloaderElement), "ssrc", static_cast<guint>(ssrc), nullptr);
    }
}

/// Checks if engine is operational.
auto GstRtpPayloaderEngine::isOperational() const noexcept -> bool {
    return m_operational;
}

/// Encapsulates raw codec payload bytes into standard RTP datagram packets.
auto GstRtpPayloaderEngine::packetize(const uint8_t* data, size_t size, uint64_t ptsUs) -> std::vector<RtpPacket> {
    std::vector<RtpPacket> packets;

    if (!m_operational || !data || size == 0) {
        return packets;
    }

    GstBuffer* inBuffer = gst_buffer_new_allocate(nullptr, size, nullptr);
    gst_buffer_fill(inBuffer, 0, data, size);
    GST_BUFFER_PTS(inBuffer) = ptsUs * 1000;
    GST_BUFFER_DTS(inBuffer) = ptsUs * 1000;

    if (gst_app_src_push_buffer(m_appSrc, inBuffer) == GST_FLOW_OK) {
        pullRtpPackets(packets);
    }

    return packets;
}

/// Drains all available RTP packets from appsink.
void GstRtpPayloaderEngine::pullRtpPackets(std::vector<RtpPacket>& packets) {
    GstClockTime timeout = 15 * GST_MSECOND;

    while (true) {
        GstSample* sample = gst_app_sink_try_pull_sample(m_appSink, timeout);

        if (!sample) {
            break;
        }

        timeout = 0;
        auto parsed = RtpPacket::fromRawBytes(extractSampleBytes(sample));

        if (parsed.isValid()) {
            packets.push_back(std::move(parsed));
        }
    }
}

/// Extracts raw bytes from GStreamer sample.
auto GstRtpPayloaderEngine::extractSampleBytes(GstSample* sample) -> std::vector<uint8_t> {
    GstBuffer* outBuffer = gst_sample_get_buffer(sample);
    GstMapInfo map{};
    gst_buffer_map(outBuffer, &map, GST_MAP_READ);
    std::vector<uint8_t> rtpBytes(map.data, map.data + map.size);
    gst_buffer_unmap(outBuffer, &map);
    gst_sample_unref(sample);
    return rtpBytes;
}

/// Builds GStreamer element chain from configured parameters.
void GstRtpPayloaderEngine::buildPipeline(const GstPayloaderParams& params) {
    const std::string pipeStr = "appsrc name=src is-live=true format=time caps=" + params.inputCaps + " ! " +
                                params.payloaderChain + " name=pay pt=" + std::to_string(params.payloadType) +
                                " ssrc=" + std::to_string(params.ssrc) +
                                " timestamp-offset=0 ! appsink name=sink emit-signals=false sync=false drop=false "
                                "max-buffers=0";

    GError* error = nullptr;
    m_pipeline = gst_parse_launch(pipeStr.c_str(), &error);

    if (error || !m_pipeline) {
        if (error) {
            g_error_free(error);
        }

        return;
    }

    m_appSrc = GST_APP_SRC(gst_bin_get_by_name(GST_BIN(m_pipeline), "src"));
    m_appSink = GST_APP_SINK(gst_bin_get_by_name(GST_BIN(m_pipeline), "sink"));
    m_payloaderElement = gst_bin_get_by_name(GST_BIN(m_pipeline), "pay");
    gst_element_set_state(m_pipeline, GST_STATE_PLAYING);
    m_operational = (m_appSrc != nullptr && m_appSink != nullptr && m_payloaderElement != nullptr);
}

/// Releases all GStreamer object references cleanly.
void GstRtpPayloaderEngine::tearDownPipeline() {
    m_operational = false;

    if (m_pipeline) {
        gst_element_set_state(m_pipeline, GST_STATE_NULL);
    }

    releaseGstHandle(m_appSrc);
    releaseGstHandle(m_appSink);
    releaseGstHandle(m_payloaderElement);
    releaseGstHandle(m_pipeline);
}

} // namespace core::network
