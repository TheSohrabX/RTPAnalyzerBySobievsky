#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include <gst/app/gstappsink.h>
#include <gst/app/gstappsrc.h>
#include <gst/gst.h>

#include "RawAudioFrame.h"
#include "RtpPacket.h"

namespace core::audio {

/// Parameter bundle for constructing a GStreamer RTP audio decoder pipeline.
struct GstAudioDecoderParams {
    std::string inputCaps{};
    std::string depayDecodeChain{};
    uint32_t outputSampleRate{48'000};
    uint32_t outputChannels{2};
};

/// RAII GStreamer RTP audio depayloader and decoder outputting normalized S16LE PCM.
class GstAudioDecoderEngine {
public:
    /// Constructs audio decoder engine from RTP caps and depay/decode chain.
    explicit GstAudioDecoderEngine(GstAudioDecoderParams params);

    /// Destructor stops pipeline and releases all GStreamer references.
    ~GstAudioDecoderEngine();

    /// Pushes one RTP packet and pulls normalized decoded PCM frame if ready.
    auto decodeRtpPacket(const core::network::RtpPacket& packet) -> std::optional<RawAudioFrame>;

    /// Returns true if the underlying GStreamer pipeline initialized cleanly.
    [[nodiscard]] auto isOperational() const noexcept -> bool;

private:
    /// Builds GStreamer pipeline normalizing output to 48kHz stereo S16LE.
    void buildPipeline(const GstAudioDecoderParams& params);

    /// Stops pipeline and unreferences all GStreamer handles cleanly.
    void tearDownPipeline();

    /// Extracts raw PCM payload from pulled GstSample.
    [[nodiscard]] auto extractAudioFrame(GstSample* sample) const -> std::optional<RawAudioFrame>;

    GstAudioDecoderParams m_params{};
    GstElement* m_pipeline{nullptr};
    GstAppSrc* m_appSrc{nullptr};
    GstAppSink* m_appSink{nullptr};
    bool m_operational{false};
};

} // namespace core::audio
