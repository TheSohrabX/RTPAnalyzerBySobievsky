#include <cassert>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <thread>

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QMediaDevices>

#include "CameraIODevice.h"
#include "Pipeline.h"
#include "RawVideoFrame.h"
#include "VideoFrameCaptureStage.h"

using namespace core::pipeline;
using namespace core::video;

static constexpr std::uint32_t imageWidth  = 1'920;
static constexpr std::uint32_t imageHeight = 1'080;
static constexpr std::uint32_t frameRate   = 30;

/// Verifies real physical webcam streaming into VideoFrameCaptureStage.
int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);

    const auto cameras = QMediaDevices::videoInputs();

    if (cameras.isEmpty()) {
        std::cout << "No physical camera detected on system. Skipping live capture test." << std::endl;
        return 0;
    }

    std::cout << "Found camera: " << cameras.first().description().toStdString() << std::endl;

    CameraDeviceConfig camConfig{
        .width     = static_cast<int>(imageWidth),
        .height    = static_cast<int>(imageHeight),
        .frameRate = static_cast<int>(frameRate)
    };

    CameraIODevice cameraDevice(camConfig);
    const bool opened = cameraDevice.open(QIODevice::ReadOnly);
    assert(opened);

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

    auto capturePipe = makePipeline<QIODevice*, RawVideoFrame>(VideoFrameCaptureStage{capConfig});

    size_t capturedFrames = 0;
    capturePipe.setOutputListener([&capturedFrames](const RawVideoFrame& frame) {
        if (frame.isValid()) {
            ++capturedFrames;
        }
    });

    QElapsedTimer timer;
    timer.start();

    // Pump Qt event loop for up to 3 seconds until a real frame arrives
    while (timer.elapsed() < 3000 && capturedFrames == 0) {
        app.processEvents();

        if (cameraDevice.bytesAvailable() >= static_cast<qint64>(frameBytes)) {
            capturePipe.process(&cameraDevice);
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }

    cameraDevice.close();

    std::cout << "Live webcam frames acquired: " << capturedFrames << std::endl;
    assert(capturedFrames > 0);

    std::cout << "Live CameraIODevice + VideoFrameCaptureStage test passed!" << std::endl;
    return 0;
}
