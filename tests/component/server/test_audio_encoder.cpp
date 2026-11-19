#include <cassert>
#include <cstdint>
#include <iostream>
#include <vector>

#include "Pipeline.h"
#include "RawAudioFrame.h"
#include "EncodedAudioPacket.h"
#include "IAudioEncoderStage.h"
#include "OpusEncoderStage.h"
#include "PcmuEncoderStage.h"

using namespace core::pipeline;
using namespace core::audio;

static constexpr std::uint32_t sampleRate      = 48'000;
static constexpr std::uint32_t channelCount    = 2;
static constexpr std::uint32_t frameDurationMs = 20;
static constexpr std::uint32_t bitrateKbps     = 64;

/// Verifies standalone Opus and PCMU audio encoder stages.
int main() {
    AudioEncoderConfig opusConfig{
        .codec        = AudioCodecType::Opus,
        .sampleRate   = sampleRate,
        .channelCount = channelCount,
        .bitrateKbps  = bitrateKbps
    };

    OpusEncoderStage opusEncoder(opusConfig);
    assert(opusEncoder.isOperational());

    AudioFrameFormat audioFormat{
        .sampleRate      = sampleRate,
        .channelCount    = channelCount,
        .frameDurationMs = frameDurationMs,
        .sampleFormat    = AudioSampleFormat::S16Le
    };

    const size_t rawBytes = audioFormat.expectedFrameBytes();
    std::vector<uint8_t> pcmBuffer(rawBytes, 0x1A);

    RawAudioFrame rawFrame(audioFormat, std::move(pcmBuffer), 2000);
    auto opusEncoded = opusEncoder.process(rawFrame);

    assert(opusEncoded.has_value());
    assert(opusEncoded->isValid());
    assert(opusEncoded->codec() == AudioCodecType::Opus);
    std::cout << "Encoded Opus packet size: " << opusEncoded->payload().size() << " bytes" << std::endl;

    // Test PCMU (G.711u)
    AudioEncoderConfig pcmuConfig{
        .codec        = AudioCodecType::Pcmu,
        .sampleRate   = 8'000,
        .channelCount = 1,
        .bitrateKbps  = 64
    };

    PcmuEncoderStage pcmuEncoder(pcmuConfig);
    assert(pcmuEncoder.isOperational());

    AudioFrameFormat pcmuFormat{
        .sampleRate      = 8'000,
        .channelCount    = 1,
        .frameDurationMs = 20,
        .sampleFormat    = AudioSampleFormat::S16Le
    };

    std::vector<uint8_t> pcmuPcmBuffer(pcmuFormat.expectedFrameBytes(), 0x3F);
    RawAudioFrame pcmuRawFrame(pcmuFormat, std::move(pcmuPcmBuffer), 4000);
    auto pcmuEncoded = pcmuEncoder.process(pcmuRawFrame);

    assert(pcmuEncoded.has_value());
    assert(pcmuEncoded->isValid());
    assert(pcmuEncoded->codec() == AudioCodecType::Pcmu);
    std::cout << "Encoded PCMU packet size: " << pcmuEncoded->payload().size() << " bytes" << std::endl;

    std::cout << "Component test: Audio Encoders (Opus & PCMU) passed!" << std::endl;
    return 0;
}
