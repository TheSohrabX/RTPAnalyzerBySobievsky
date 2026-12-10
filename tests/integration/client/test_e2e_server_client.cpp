#include <cassert>
#include <chrono>
#include <iostream>
#include <thread>

#include <QCoreApplication>

#include "ClientConfig.h"
#include "ClientDaemon.h"
#include "StreamerConfig.h"
#include "StreamerDaemon.h"

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);

    const QString videoFixture = QStringLiteral(TEST_FIXTURE_DIR) + "/sample_video.mp4";
    const QString audioFixture = QStringLiteral(TEST_FIXTURE_DIR) + "/sample_audio.wav";

    app::client::ClientConfig clientCfg{
        .videoPort = 18004,
        .videoRtcpPort = 18005,
        .audioPort = 18006,
        .audioRtcpPort = 18007,
        .jitterBufferMs = 50,
        .flushOnCodecSwitch = true,
        .enableAudioPlayback = false
    };

    app::server::StreamerConfig serverCfg{
        .destinationHost = "127.0.0.1",
        .videoPort = 18004,
        .videoRtcpPort = 18005,
        .audioPort = 18006,
        .audioRtcpPort = 18007,
        .videoSource = app::server::VideoSourceType::File,
        .videoFilePath = videoFixture,
        .videoCodec = core::video::VideoCodecType::H264,
        .videoBitrateKbps = 1000,
        .videoWidth = 640,
        .videoHeight = 480,
        .videoFps = 30,
        .audioSource = app::server::AudioSourceType::File,
        .audioFilePath = audioFixture,
        .audioCodec = core::audio::AudioCodecType::Opus,
        .audioQuality = core::audio::AudioQualityProfile::Music,
        .audioBitrateKbps = 64,
        .audioSampleRate = 48000,
        .audioChannels = 2
    };

    app::client::ClientDaemon client{};
    app::server::StreamerDaemon server{};

    int decodedVideoFrames = 0;
    app::client::ClientTelemetry latestClientTel{};
    app::server::StreamerTelemetry latestServerTel{};

    QObject::connect(&client, &app::client::ClientDaemon::videoFrameReady,
                     [&decodedVideoFrames](const QVideoFrame& frame) {
                         if (frame.isValid()) {
                             ++decodedVideoFrames;
                         }
                     });

    QObject::connect(&client, &app::client::ClientDaemon::telemetryUpdated,
                     [&latestClientTel](const app::client::ClientTelemetry& t) { latestClientTel = t; });

    QObject::connect(&server, &app::server::StreamerDaemon::telemetryUpdated,
                     [&latestServerTel](const app::server::StreamerTelemetry& t) { latestServerTel = t; });

    assert(client.start(clientCfg));
    assert(server.start(serverCfg));

    auto pump = [&](int ms) {
        const int steps = ms / 20;

        for (int i = 0; i < steps; ++i) {
            app.processEvents();
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
    };

    // Phase 1: H.264 640x480@30fps + Opus 64kbps + RTCP SR/RR handshake
    pump(2200);
    assert(decodedVideoFrames > 0);
    assert(latestClientTel.totalVideoPackets > 0);
    assert(latestClientTel.totalAudioPackets > 0);
    assert(latestClientTel.videoThroughputKbps > 0.0);
    assert(latestClientTel.audioThroughputKbps > 0.0);
    assert(latestClientTel.rtcpSrReceived > 0);

    // Phase 2: Live dynamic resolution, FPS, bitrate, codec, and jitter buffer switches
    server.setVideoBitrate(2000);
    server.setVideoFrameRate(15);
    server.setVideoResolution(1280, 720);
    server.setVideoCodec(core::video::VideoCodecType::VP8);
    server.setAudioCodec(core::audio::AudioCodecType::Pcmu);
    client.setJitterBufferMs(100);

    const int framesBeforeSwitch = decodedVideoFrames;
    pump(2200);

    assert(decodedVideoFrames > framesBeforeSwitch);
    assert(latestClientTel.activeVideoCodec == "VP8");
    assert(latestClientTel.activeVideoPt == 97);
    assert(latestClientTel.activeAudioCodec == "PCMU");
    assert(latestClientTel.activeAudioPt == 0);
    assert(latestClientTel.rtcpRrSent > 0);

    server.stop();
    client.stop();

    std::cout << "E2E Integration test (Server <-> Client + Dynamic Switches + RTCP SR/RR) passed! Decoded frames: "
              << decodedVideoFrames << std::endl;

    return 0;
}
