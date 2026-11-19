#include <cassert>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <thread>

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QMediaDevices>

#include "AudioFrameCaptureStage.h"
#include "MicrophoneIODevice.h"
#include "Pipeline.h"
#include "RawAudioFrame.h"

using namespace core::pipeline;
using namespace core::audio;

static constexpr std::uint32_t sampleRate      = 48'000;
static constexpr std::uint32_t channelCount    = 2;
static constexpr std::uint32_t frameDurationMs = 20;

/// Verifies real physical microphone streaming into AudioFrameCaptureStage.
int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);

    const auto audioInputs = QMediaDevices::audioInputs();

    if (audioInputs.isEmpty()) {
        std::cout << "No physical audio input detected. Skipping microphone test." << std::endl;
        return 0;
    }

    std::cout << "Found microphone: " << audioInputs.first().description().toStdString() << std::endl;

    AudioFrameFormat audioFormat{
        .sampleRate      = sampleRate,
        .channelCount    = channelCount,
        .frameDurationMs = frameDurationMs,
        .sampleFormat    = AudioSampleFormat::S16Le
    };

    MicrophoneIODevice micDevice(audioFormat);
    const bool opened = micDevice.open(QIODevice::ReadOnly);
    assert(opened);

    const size_t frameBytes = audioFormat.expectedFrameBytes();
    auto capturePipe = makePipeline<QIODevice*, RawAudioFrame>(AudioFrameCaptureStage{audioFormat});

    size_t capturedFrames = 0;
    capturePipe.setOutputListener([&capturedFrames](const RawAudioFrame& frame) {
        if (frame.isValid()) {
            ++capturedFrames;
        }
    });

    QElapsedTimer timer;
    timer.start();

    // Pump Qt events for up to 3 seconds until audio samples arrive
    while (timer.elapsed() < 3000 && capturedFrames == 0) {
        app.processEvents();

        if (micDevice.bytesAvailable() >= static_cast<qint64>(frameBytes)) {
            capturePipe.process(&micDevice);
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }

    micDevice.close();

    std::cout << "Live microphone frames acquired: " << capturedFrames << std::endl;
    assert(capturedFrames > 0);

    std::cout << "Unit test: MicrophoneIODevice + AudioFrameCaptureStage passed!" << std::endl;
    return 0;
}
