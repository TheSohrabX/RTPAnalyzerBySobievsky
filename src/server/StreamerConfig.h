#pragma once

#include <cstdint>
#include <QString>

#include "DynamicAudioEncoderStage.h"
#include "DynamicVideoEncoderStage.h"

namespace app::server {

/// Video input source type.
enum class VideoSourceType {
    Webcam,
    File
};

/// Audio input source type.
enum class AudioSourceType {
    Microphone,
    File
};

/// Configuration parameters for streaming session.
struct StreamerConfig {
    QString destinationHost{"127.0.0.1"};
    quint16 videoPort{5004};
    quint16 videoRtcpPort{5005};
    quint16 audioPort{5006};
    quint16 audioRtcpPort{5007};

    VideoSourceType videoSource{VideoSourceType::Webcam};
    QString videoFilePath{};
    core::video::VideoCodecType videoCodec{core::video::VideoCodecType::H264};
    uint32_t videoBitrateKbps{2000};
    int videoWidth{640};
    int videoHeight{480};
    int videoFps{30};

    AudioSourceType audioSource{AudioSourceType::Microphone};
    QString audioFilePath{};
    core::audio::AudioCodecType audioCodec{core::audio::AudioCodecType::Opus};
    uint32_t audioBitrateKbps{64};
    uint32_t audioSampleRate{48000};
    uint32_t audioChannels{2};
};

/// Real-time stream telemetry metrics emitted to UI.
struct StreamerTelemetry {
    uint64_t totalVideoPacketsSent{0};
    uint64_t totalVideoBytesSent{0};
    uint64_t totalAudioPacketsSent{0};
    uint64_t totalAudioBytesSent{0};
    double currentBitrateKbps{0.0};
};

} // namespace app::server
