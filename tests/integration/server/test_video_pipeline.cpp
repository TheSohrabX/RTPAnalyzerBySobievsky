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

#include "CameraIODevice.h"
#include "Pipeline.h"
#include "RawVideoFrame.h"
#include "VideoFrameCaptureStage.h"
#include "EncodedVideoPacket.h"
#include "IVideoEncoderStage.h"
#include "H264EncoderStage.h"
#include "RtpPacket.h"
#include "VideoRtpPayloaderStage.h"
#include "UdpSenderStage.h"

using namespace core::pipeline;
using namespace core::video;
using namespace core::network;

static constexpr std::uint32_t imageWidth      = 1'920;
static constexpr std::uint32_t imageHeight     = 1'080;
static constexpr std::uint32_t frameRate       = 30;
static constexpr std::uint32_t bitrateKbps     = 2'000;
static constexpr std::uint16_t videoUdpPort    = 5'004;

/// Verifies complete video pipeline: Camera -> Capture -> H264 -> rtph264pay -> UDP Transmission.
int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);

    const auto cameras = QMediaDevices::videoInputs();
    if (cameras.isEmpty()) {
        std::cout << "No camera found. Skipping video RTP streaming test." << std::endl;
        return 0;
    }

    // Set up local receiver socket to verify UDP wire reception
    QUdpSocket rxSocket;
    assert(rxSocket.bind(QHostAddress::LocalHost, videoUdpPort));

    CameraDeviceConfig camConfig{
        .width     = static_cast<int>(imageWidth),
        .height    = static_cast<int>(imageHeight),
        .frameRate = static_cast<int>(frameRate)
    };

    CameraIODevice cameraDevice(camConfig);
    assert(cameraDevice.open(QIODevice::ReadOnly));

    const size_t frameBytes = camConfig.expectedFrameBytes(3);
    VideoCaptureConfig capConfig{
        .format = {
            .width       = imageWidth,
            .height      = imageHeight,
            .frameRate   = frameRate,
            .pixelFormat = PixelFormat::Rgb24
        },
        .expectedFrameBytes = frameBytes
    };

    VideoEncoderConfig encConfig{
        .codec       = VideoCodecType::H264,
        .width       = imageWidth,
        .height      = imageHeight,
        .frameRate   = frameRate,
        .bitrateKbps = bitrateKbps
    };

    VideoRtpConfig rtpConfig{
        .payloadTypeH264 = 96,
        .payloadTypeVp8  = 97,
        .ssrc            = 0x10203040
    };

    UdpTransportConfig udpConfig{
        .destinationIp   = "127.0.0.1",
        .destinationPort = videoUdpPort
    };

    // Construct full end-to-end pipeline:
    // Capture -> H264Encoder -> rtph264pay -> UDP Sender
    auto capturePipe = makePipeline<QIODevice*, RawVideoFrame>(VideoFrameCaptureStage{capConfig});
    auto encoderPipe = capturePipe.then<EncodedVideoPacket>(H264EncoderStage{encConfig});
    auto payloaderPipe = encoderPipe.then<std::vector<RtpPacket>>(VideoRtpPayloaderStage{rtpConfig});
    auto fullStreamerPipe = payloaderPipe.then<UdpSendSummary>(UdpSenderStage{udpConfig});

    size_t totalBytesTransmitted = 0;
    fullStreamerPipe.setOutputListener([&totalBytesTransmitted](const UdpSendSummary& summary) {
        totalBytesTransmitted += summary.totalWireBytes;
    });

    QElapsedTimer timer;
    timer.start();

    size_t rtpPacketsReceivedOnSocket = 0;

    while (timer.elapsed() < 4000 && rtpPacketsReceivedOnSocket == 0) {
        app.processEvents();

        if (cameraDevice.bytesAvailable() >= static_cast<qint64>(frameBytes)) {
            fullStreamerPipe.process(&cameraDevice);
        }

        while (rxSocket.hasPendingDatagrams()) {
            QByteArray datagram;
            datagram.resize(static_cast<int>(rxSocket.pendingDatagramSize()));
            rxSocket.readDatagram(datagram.data(), datagram.size());

            std::vector<uint8_t> wireBytes(datagram.begin(), datagram.end());
            auto rtp = RtpPacket::fromRawBytes(wireBytes);

            assert(rtp.isValid());
            assert(rtp.payloadType() == 96);
            assert(rtp.ssrc() == 0x10203040);
            ++rtpPacketsReceivedOnSocket;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }

    cameraDevice.close();
    rxSocket.close();

    std::cout << "Total RTP Video bytes sent over UDP: " << totalBytesTransmitted << std::endl;
    std::cout << "Valid RTP packets verified on socket: " << rtpPacketsReceivedOnSocket << std::endl;
    assert(rtpPacketsReceivedOnSocket > 0);

    std::cout << "Integration test: Webcam -> H.264 -> rtph264pay -> UDP passed!" << std::endl;
    return 0;
}
