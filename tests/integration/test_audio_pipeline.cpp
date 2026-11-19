#include <cassert>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <thread>

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QMediaDevices>

#include "AudioFrameCaptureStage.h"
#include "EncodedAudioPacket.h"
#include "MicrophoneIODevice.h"
#include "OpusEncoderStage.h"
#include "Pipeline.h"
#include "RawAudioFrame.h"

using namespace core::pipeline;
using namespace core::audio;

static constexpr std::uint32_t sampleRate      = 48'000;
static constexpr std::uint32_t channelCount    = 2;
static constexpr std::uint32_t frameDurationMs = 20;
static constexpr std::uint32_t bitrateKbps     = 64;

/// Verifies chained Audio Pipeline: MicrophoneIODevice -> AudioFrameCaptureStage -> OpusEncoderStage -> Signal.
int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);

    const auto audioInputs = QMediaDevices::audioInputs();
    if (audioInputs.isEmpty()) {
        std::cout << "No audio inputs found. Skipping integration test." << std::endl;
        return 0;
    }

    AudioFrameFormat audioFormat{
        .sampleRate      = sampleRate,
        .channelCount    = channelCount,
        .frameDurationMs = frameDurationMs,
        .sampleFormat    = AudioSampleFormat::S16Le
    };

    MicrophoneIODevice micDevice(audioFormat);
    assert(micDevice.open(QIODevice::ReadOnly));

    AudioEncoderConfig encConfig{
        .codec        = AudioCodecType::Opus,
        .sampleRate   = sampleRate,
        .channelCount = channelCount,
        .bitrateKbps  = bitrateKbps
    };

    // Construct full pipeline chain: AudioCapture -> OpusEncoder
    auto capturePipe = makePipeline<QIODevice*, RawAudioFrame>(AudioFrameCaptureStage{audioFormat});
    auto audioTransmitterPipe = capturePipe.then<EncodedAudioPacket>(OpusEncoderStage{encConfig});

    size_t encodedPacketsReceived = 0;
    audioTransmitterPipe.setOutputListener([&encodedPacketsReceived](const EncodedAudioPacket& packet) {
        if (packet.isValid() && packet.codec() == AudioCodecType::Opus) {
            ++encodedPacketsReceived;
        }
    });

    const size_t frameBytes = audioFormat.expectedFrameBytes();
    QElapsedTimer timer;
    timer.start();

    // Pump Qt events and stream through pipeline until live Opus packet is produced
    while (timer.elapsed() < 4000 && encodedPacketsReceived == 0) {
        app.processEvents();

        if (micDevice.bytesAvailable() >= static_cast<qint64>(frameBytes)) {
            audioTransmitterPipe.process(&micDevice);
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }

    micDevice.close();

    std::cout << "Transmitter Pipeline live encoded Opus packets: " << encodedPacketsReceived << std::endl;
    assert(encodedPacketsReceived > 0);

    std::cout << "Pipeline integration test: Microphone -> Capture -> OpusEncoder passed!" << std::endl;
    return 0;
}
