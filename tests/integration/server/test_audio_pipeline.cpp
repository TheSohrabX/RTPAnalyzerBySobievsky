#include <cassert>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <thread>

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QHostAddress>
#include <QMediaDevices>
#include <QUdpSocket>

#include "AudioFrameCaptureStage.h"
#include "AudioRtpPayloaderStage.h"
#include "EncodedAudioPacket.h"
#include "MicrophoneIODevice.h"
#include "OpusEncoderStage.h"
#include "Pipeline.h"
#include "RawAudioFrame.h"
#include "RtpPacket.h"
#include "UdpSenderStage.h"

using namespace core::pipeline;
using namespace core::audio;
using namespace core::network;

static constexpr std::uint32_t sampleRate      = 48'000;
static constexpr std::uint32_t channelCount    = 2;
static constexpr std::uint32_t frameDurationMs = 20;
static constexpr std::uint32_t bitrateKbps     = 64;
static constexpr std::uint16_t audioUdpPort    = 5'006;

/// Verifies complete audio pipeline: Mic -> Capture -> Opus -> rtpopuspay -> UDP Transmission.
int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);

    const auto audioInputs = QMediaDevices::audioInputs();
    if (audioInputs.isEmpty()) {
        std::cout << "No audio inputs found. Skipping audio RTP streaming test." << std::endl;
        return 0;
    }

    // Set up local receiver socket to verify UDP wire reception
    QUdpSocket rxSocket;
    assert(rxSocket.bind(QHostAddress::LocalHost, audioUdpPort));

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

    AudioRtpConfig rtpConfig{
        .payloadTypeOpus = 98,
        .payloadTypePcmu = 0,
        .ssrc            = 0x50607080
    };

    UdpTransportConfig udpConfig{
        .destinationIp   = "127.0.0.1",
        .destinationPort = audioUdpPort
    };

    // Construct full end-to-end pipeline:
    // AudioCapture -> OpusEncoder -> rtpopuspay -> UDP Sender
    auto capturePipe = makePipeline<QIODevice*, RawAudioFrame>(AudioFrameCaptureStage{audioFormat});
    auto encoderPipe = capturePipe.then<EncodedAudioPacket>(OpusEncoderStage{encConfig});
    auto payloaderPipe = encoderPipe.then<std::vector<RtpPacket>>(AudioRtpPayloaderStage{rtpConfig});
    auto fullStreamerPipe = payloaderPipe.then<UdpSendSummary>(UdpSenderStage{udpConfig});

    size_t totalBytesTransmitted = 0;
    fullStreamerPipe.setOutputListener([&totalBytesTransmitted](const UdpSendSummary& summary) {
        totalBytesTransmitted += summary.totalWireBytes;
    });

    const size_t frameBytes = audioFormat.expectedFrameBytes();
    QElapsedTimer timer;
    timer.start();

    size_t rtpPacketsReceivedOnSocket = 0;

    while (timer.elapsed() < 4000 && rtpPacketsReceivedOnSocket == 0) {
        app.processEvents();

        if (micDevice.bytesAvailable() >= static_cast<qint64>(frameBytes)) {
            fullStreamerPipe.process(&micDevice);
        }

        while (rxSocket.hasPendingDatagrams()) {
            QByteArray datagram;
            datagram.resize(static_cast<int>(rxSocket.pendingDatagramSize()));
            rxSocket.readDatagram(datagram.data(), datagram.size());

            std::vector<uint8_t> wireBytes(datagram.begin(), datagram.end());
            auto rtp = RtpPacket::fromRawBytes(wireBytes);

            assert(rtp.isValid());
            assert(rtp.payloadType() == 98);
            assert(rtp.ssrc() == 0x50607080);
            ++rtpPacketsReceivedOnSocket;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }

    micDevice.close();
    rxSocket.close();

    std::cout << "Total RTP Audio bytes sent over UDP: " << totalBytesTransmitted << std::endl;
    std::cout << "Valid RTP audio packets verified on socket: " << rtpPacketsReceivedOnSocket << std::endl;
    assert(rtpPacketsReceivedOnSocket > 0);

    std::cout << "Integration test: Microphone -> Opus -> rtpopuspay -> UDP passed!" << std::endl;
    return 0;
}
