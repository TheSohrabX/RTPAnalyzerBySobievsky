#include <cassert>
#include <chrono>
#include <iostream>
#include <thread>

#include <QCoreApplication>
#include <QFileInfo>

#include "AudioFrameCaptureStage.h"
#include "FileAudioDevice.h"
#include "Pipeline.h"
#include "RawAudioFrame.h"

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);

    static constexpr int kSampleRate = 48'000;
    static constexpr int kChannels = 2;
    static constexpr int kBitsPerSample = 16;
    static constexpr int kFrameDurationMs = 20;
    static constexpr int kMaxRetries = 50;
    static constexpr auto kRetryDelay = std::chrono::milliseconds(50);

    const QString fixturePath = QStringLiteral(TEST_FIXTURE_DIR) + "/sample_audio.wav";
    assert(QFileInfo::exists(fixturePath));

    core::audio::AudioFrameFormat audioFormat{
        .sampleRate = kSampleRate,
        .channelCount = kChannels,
        .frameDurationMs = kFrameDurationMs,
        .sampleFormat = core::audio::AudioSampleFormat::S16Le
    };

    core::audio::FileAudioConfig fileConfig{
        .filePath = fixturePath,
        .format = audioFormat,
        .loop = true
    };

    core::audio::FileAudioDevice fileDevice{fileConfig};
    assert(fileDevice.open(QIODevice::ReadOnly));

    core::audio::AudioFrameCaptureStage captureStage{audioFormat};

    std::optional<core::audio::RawAudioFrame> frameOpt;
    std::uint32_t                             frameCount = 0;
    for (int i = 0; i < kMaxRetries && !frameOpt.has_value(); ++i) {
        app.processEvents();
        frameOpt = captureStage.process(&fileDevice);

        if (!frameOpt.has_value()) {
            std::this_thread::sleep_for(kRetryDelay);
        }
        else
        {
            frameCount++;
        }
    }

    assert(frameOpt.has_value());
    assert(frameOpt->format().sampleRate == kSampleRate);
    assert(frameOpt->format().channelCount == kChannels);
    assert(frameOpt->payload().size() == audioFormat.expectedFrameBytes());

    fileDevice.close();
    std::cout << "Unit test for FileAudioDevice passed successfully!"
              << "frame count:" << frameCount << std::endl;

    return 0;
}
