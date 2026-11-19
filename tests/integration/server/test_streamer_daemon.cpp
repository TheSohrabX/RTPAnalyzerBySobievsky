#include <cassert>
#include <chrono>
#include <iostream>
#include <thread>

#include <QCoreApplication>

#include "StreamerConfig.h"
#include "StreamerDaemon.h"

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);

    static constexpr int kMaxIterations = 40;
    static constexpr auto kTickDelay = std::chrono::milliseconds(50);

    const QString videoFixture = QStringLiteral(TEST_FIXTURE_DIR) + "/sample_video.mp4";
    const QString audioFixture = QStringLiteral(TEST_FIXTURE_DIR) + "/sample_audio.wav";

    app::server::StreamerConfig config{
        .destinationHost = "127.0.0.1",
        .videoPort = 16004,
        .videoRtcpPort = 16005,
        .audioPort = 16006,
        .audioRtcpPort = 16007,
        .videoSource = app::server::VideoSourceType::File,
        .videoFilePath = videoFixture,
        .videoCodec = core::video::VideoCodecType::H264,
        .videoBitrateKbps = 1500,
        .videoWidth = 320,
        .videoHeight = 240,
        .videoFps = 30,
        .audioSource = app::server::AudioSourceType::File,
        .audioFilePath = audioFixture,
        .audioCodec = core::audio::AudioCodecType::Opus,
        .audioBitrateKbps = 64,
        .audioSampleRate = 48000,
        .audioChannels = 2
    };

    app::server::StreamerDaemon daemon{};
    assert(!daemon.isStreaming());

    assert(daemon.start(config));
    assert(daemon.isStreaming());

    // Allow streaming to run for a brief moment
    for (int i = 0; i < kMaxIterations; ++i) {
        app.processEvents();
        std::this_thread::sleep_for(kTickDelay);
    }

    // Test dynamic bitrate adjustment
    daemon.setVideoBitrate(2500);
    daemon.setAudioBitrate(96);

    // Test dynamic codec switching
    daemon.setVideoCodec(core::video::VideoCodecType::VP8);
    daemon.setAudioCodec(core::audio::AudioCodecType::Pcmu);

    for (int i = 0; i < 20; ++i) {
        app.processEvents();
        std::this_thread::sleep_for(kTickDelay);
    }

    daemon.stop();
    assert(!daemon.isStreaming());

    std::cout << "Integration test for StreamerDaemon passed successfully!" << std::endl;

    return 0;
}
