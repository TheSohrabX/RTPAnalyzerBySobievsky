#include <cassert>
#include <chrono>
#include <iostream>
#include <thread>

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QMediaDevices>

#include "CameraIODevice.h"
#include "Pipeline.h"
#include "RawVideoFrame.h"
#include "VideoFrameCaptureStage.h"
#include "EncodedVideoPacket.h"
#include "IVideoEncoderStage.h"
#include "H264EncoderStage.h"

using namespace core::pipeline;
using namespace core::video;

static constexpr std::uint32_t imageWidth  = 1'920;
static constexpr std::uint32_t imageHeight = 1'080;
static constexpr std::uint32_t frameRate   = 30;
static constexpr std::uint32_t bitrateKbps = 2'000;

/// Verifies chained Pipeline: CameraIODevice -> VideoFrameCaptureStage -> H264EncoderStage -> Signal.
int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);

    const auto cameras = QMediaDevices::videoInputs();
    if (cameras.isEmpty()) {
        std::cout << "No camera found. Skipping pipeline integration test." << std::endl;
        return 0;
    }

    CameraDeviceConfig camConfig {.width     = imageWidth,
                                  .height    = imageHeight,
                                  .frameRate = frameRate};

    CameraIODevice     cameraDevice(camConfig);
    assert(cameraDevice.open(QIODevice::ReadOnly));


    VideoCaptureConfig capConfig {
     .format             = {.width       = imageWidth,
                            .height      = imageHeight,
                            .frameRate   = frameRate,
                            .pixelFormat = PixelFormat::Rgb24},

     .expectedFrameBytes = camConfig.expectedFrameBytes(3)
    };

    VideoEncoderConfig encConfig {.codec       = VideoCodecType::H264,
                                  .width       = imageWidth,
                                  .height      = imageHeight,
                                  .frameRate   = frameRate,
                                  .bitrateKbps = bitrateKbps};

    // Construct full pipeline chain: CaptureStage -> H264EncoderStage
    auto capturePipe = makePipeline<QIODevice*, RawVideoFrame>(VideoFrameCaptureStage{capConfig});
    auto transmitterPipe = capturePipe.then<EncodedVideoPacket>(H264EncoderStage{encConfig});

    size_t encodedPacketsReceived = 0;
    transmitterPipe.setOutputListener([&encodedPacketsReceived](const EncodedVideoPacket& packet) {
        if (packet.isValid() && packet.codec() == VideoCodecType::H264) {
            ++encodedPacketsReceived;
        }
    });

    QElapsedTimer timer;
    timer.start();

    // Pump Qt events and stream through pipeline until live encoded packet is emitted
    while (timer.elapsed() < 4000 && encodedPacketsReceived == 0) {
        app.processEvents();

        if(cameraDevice.bytesAvailable() >=
           static_cast<qint64>(camConfig.expectedFrameBytes(3)))
        {
            transmitterPipe.process(&cameraDevice);
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }

    cameraDevice.close();

    std::cout << "Transmitter Pipeline live encoded H.264 packets: " << encodedPacketsReceived << std::endl;
    assert(encodedPacketsReceived > 0);

    std::cout << "Pipeline integration test: Camera -> Capture -> H264Encoder passed!" << std::endl;
    return 0;
}
