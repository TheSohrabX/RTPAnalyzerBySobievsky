#include "GstAudioDecoderEngine.h"

#include <chrono>
#include <vector>

namespace core::audio {

namespace {

constexpr GstClockTime kAudioDecodePullTimeoutNs = 15 * GST_MSECOND;

/// Safely unreferences and clears a GStreamer element handle.
template <typename T>
void releaseGstRef(T*& ptr) noexcept {
    if (ptr) {
        gst_object_unref(ptr);
        ptr = nullptr;
    }
}

/// Returns monotonic steady-clock timestamp in microseconds.
auto currentSteadyUs() noexcept -> uint64_t {
    const auto epoch = std::chrono::steady_clock::now().time_since_epoch();
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(epoch).count());
}

} // namespace

/// Constructs audio decoder engine from RTP caps and depay/decode chain.
GstAudioDecoderEngine::GstAudioDecoderEngine(GstAudioDecoderParams params) : m_params{std::move(params)} {
    if (!gst_is_initialized()) {
        gst_init(nullptr, nullptr);
    }

    buildPipeline(m_params);
}

/// Destructor stops pipeline and releases all GStreamer references.
GstAudioDecoderEngine::~GstAudioDecoderEngine() {
    tearDownPipeline();
}

/// Returns true if the underlying GStreamer pipeline initialized cleanly.
auto GstAudioDecoderEngine::isOperational() const noexcept -> bool {
    return m_operational;
}

/// Pushes one RTP packet and pulls normalized decoded PCM frame if ready.
auto GstAudioDecoderEngine::decodeRtpPacket(const core::network::RtpPacket& packet) -> std::optional<RawAudioFrame> {
    if (!m_operational || !packet.isValid()) {
        return std::nullopt;
    }

    const auto wire = packet.serialize();
    GstBuffer* inBuffer = gst_buffer_new_allocate(nullptr, wire.size(), nullptr);
    gst_buffer_fill(inBuffer, 0, wire.data(), wire.size());

    if (gst_app_src_push_buffer(m_appSrc, inBuffer) != GST_FLOW_OK) {
        return std::nullopt;
    }

    GstSample* sample = gst_app_sink_try_pull_sample(m_appSink, kAudioDecodePullTimeoutNs);

    if (!sample) {
        return std::nullopt;
    }

    auto frame = extractAudioFrame(sample);
    gst_sample_unref(sample);
    return frame;
}

/// Extracts raw PCM payload from pulled GstSample.
auto GstAudioDecoderEngine::extractAudioFrame(GstSample* sample) const -> std::optional<RawAudioFrame> {
    GstBuffer* buffer = gst_sample_get_buffer(sample);
    GstMapInfo map{};

    if (!buffer || !gst_buffer_map(buffer, &map, GST_MAP_READ)) {
        return std::nullopt;
    }

    std::vector<uint8_t> pcm(map.data, map.data + map.size);
    gst_buffer_unmap(buffer, &map);
    const AudioFrameFormat fmt{m_params.outputSampleRate, m_params.outputChannels, 20, AudioSampleFormat::S16Le};
    return RawAudioFrame{fmt, std::move(pcm), currentSteadyUs()};
}

/// Builds GStreamer pipeline normalizing output to 48kHz stereo S16LE.
void GstAudioDecoderEngine::buildPipeline(const GstAudioDecoderParams& params) {
    tearDownPipeline();

    const std::string desc = "appsrc name=src is-live=true do-timestamp=true format=time caps=" + params.inputCaps +
                             " ! " + params.depayDecodeChain +
                             " ! audioconvert ! audioresample ! audio/x-raw,format=S16LE,rate=" +
                             std::to_string(params.outputSampleRate) + ",channels=" +
                             std::to_string(params.outputChannels) +
                             ",layout=interleaved ! appsink name=sink emit-signals=false sync=false drop=true "
                             "max-buffers=10";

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

/// Stops pipeline and unreferences all GStreamer handles cleanly.
void GstAudioDecoderEngine::tearDownPipeline() {
    m_operational = false;

    if (m_pipeline) {
        gst_element_set_state(m_pipeline, GST_STATE_NULL);
    }

    releaseGstRef(m_appSrc);
    releaseGstRef(m_appSink);
    releaseGstRef(m_pipeline);
}

} // namespace core::audio
