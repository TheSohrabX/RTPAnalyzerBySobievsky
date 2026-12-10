#pragma once

#include <cstdint>

#include <QString>

namespace app::client {

/// Configuration parameters for a client RTP/RTCP reception session.
struct ClientConfig {
    QString serverHost{"127.0.0.1"};
    quint16 videoPort{5004};
    quint16 videoRtcpPort{5005};
    quint16 audioPort{5006};
    quint16 audioRtcpPort{5007};
    uint32_t jitterBufferMs{100};
    bool flushOnCodecSwitch{true};
    bool enableAudioPlayback{true};
};

/// Real-time 1-Hz client telemetry covering all 10 ACN1 evaluation metrics.
struct ClientTelemetry {
    double endToEndLatencyMs{0.0};
    double videoPacketLossPercent{0.0};
    double audioPacketLossPercent{0.0};
    double videoJitterMs{0.0};
    double audioJitterMs{0.0};
    double videoThroughputKbps{0.0};
    double audioThroughputKbps{0.0};
    double totalThroughputKbps{0.0};
    double videoPacketRatePps{0.0};
    double audioPacketRatePps{0.0};
    double totalPacketRatePps{0.0};

    double bufferOccupancyMs{0.0};
    double bufferOccupancyPercent{0.0};
    uint64_t bufferQueuedPackets{0};
    uint64_t bufferUnderflowCount{0};
    uint64_t bufferLateDropCount{0};
    uint64_t bufferReorderedCount{0};
    uint64_t bufferFlushedCount{0};
    uint32_t targetBufferMs{100};

    double renderedVideoFps{0.0};
    uint32_t videoWidth{0};
    uint32_t videoHeight{0};
    QString activeVideoCodec{"Waiting"};
    uint8_t activeVideoPt{0};
    QString activeAudioCodec{"Waiting"};
    uint8_t activeAudioPt{0};

    double clientCpuPercent{0.0};
    float audioPeakLevel{0.0F};
    uint64_t totalVideoPackets{0};
    uint64_t totalAudioPackets{0};
    uint64_t rtcpSrReceived{0};
    uint64_t rtcpRrSent{0};
    uint32_t videoSsrc{0};
    uint32_t audioSsrc{0};
};

} // namespace app::client
