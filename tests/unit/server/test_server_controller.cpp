#include <cassert>
#include <chrono>
#include <iostream>
#include <thread>

#include <QCoreApplication>

#include "StreamingServerController.h"

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);

    app::gui::StreamingServerController controller;

    // Default configuration assertions
    assert(!controller.isStreaming());
    assert(controller.destinationHost() == "127.0.0.1");
    assert(controller.videoPort() == 5004);
    assert(controller.audioPort() == 5006);
    assert(controller.videoCodec() == "H264");
    assert(controller.videoBitrate() == 2000);
    assert(controller.audioCodec() == "Opus");
    assert(controller.audioBitrate() == 64);

    // Bundled benchmark/sample files should auto-populate cleanly
    assert(!controller.videoFilePath().isEmpty());
    assert(controller.videoFileExists());
    assert(!controller.audioFilePath().isEmpty());
    assert(controller.audioFileExists());

    // Missing file path must be rejected and surface a clear UI error
    controller.setVideoSourceType(1);
    controller.setVideoFilePath("C:/non_existent_acn1_missing_video.mp4");
    assert(!controller.videoFileExists());
    controller.startStreaming();

    for (int i = 0; i < 20 && controller.lastError().isEmpty(); ++i) {
        app.processEvents();
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
    }

    assert(!controller.isStreaming());
    assert(!controller.lastError().isEmpty());
    controller.clearError();
    assert(controller.lastError().isEmpty());

    // Test setters and signal emission
    bool hostChanged = false;
    QObject::connect(&controller, &app::gui::StreamingServerController::destinationHostChanged,
                     [&hostChanged]() { hostChanged = true; });
    controller.setDestinationHost("192.168.1.150");
    assert(controller.destinationHost() == "192.168.1.150");
    assert(hostChanged);

    bool bitrateChanged = false;
    QObject::connect(&controller, &app::gui::StreamingServerController::videoBitrateChanged,
                     [&bitrateChanged]() { bitrateChanged = true; });
    controller.setVideoBitrate(3000);
    assert(controller.videoBitrate() == 3000);
    assert(bitrateChanged);

    bool codecChanged = false;
    QObject::connect(&controller, &app::gui::StreamingServerController::videoCodecChanged,
                     [&codecChanged]() { codecChanged = true; });
    controller.setVideoCodec("VP8");
    assert(controller.videoCodec() == "VP8");
    assert(codecChanged);

    // Start streaming with sample file fixtures
    const QString videoFixture = QStringLiteral(TEST_FIXTURE_DIR) + "/sample_video.mp4";
    const QString audioFixture = QStringLiteral(TEST_FIXTURE_DIR) + "/sample_audio.wav";

    controller.setDestinationHost("127.0.0.1");
    controller.setVideoPort(17004);
    controller.setAudioPort(17006);
    controller.setVideoSourceType(1); // File
    controller.setVideoFilePath(videoFixture);
    controller.setAudioSourceType(1); // File
    controller.setAudioFilePath(audioFixture);

    bool stateChanged = false;
    QObject::connect(&controller, &app::gui::StreamingServerController::streamingStateChanged,
                     [&stateChanged]() { stateChanged = true; });
    controller.startStreaming();

    // Process event loop until worker thread initializes and signals streaming active
    for (int i = 0; i < 40 && !controller.isStreaming(); ++i) {
        app.processEvents();
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    assert(controller.isStreaming());
    assert(stateChanged);

    // Let streaming run briefly
    for (int i = 0; i < 20; ++i) {
        app.processEvents();
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    // Stop streaming
    controller.stopStreaming();

    for (int i = 0; i < 40 && controller.isStreaming(); ++i) {
        app.processEvents();
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    assert(!controller.isStreaming());

    std::cout << "Unit test for StreamingServerController passed successfully!" << std::endl;

    return 0;
}
