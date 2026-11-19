#include <cassert>
#include <chrono>
#include <iostream>
#include <thread>

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QMediaDevices>

#include "CameraIODevice.h"

import core.pipeline;
import core.video.frame;
import core.video.capture;

using namespace core::pipeline;
using namespace core::video;

/// Verifies real physical webcam streaming into VideoFrameCaptureStage.
int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);

    const auto cameras = QMediaDevices::videoInputs();
    if (cameras.isEmpty()) {
        std::cout << "No physical camera detected on system. Skipping live capture test." << std::endl;
        return 0;
    }

    std::cout << "Found camera: " << cameras.first().description().toStdString() << std::endl;

    CameraDeviceConfig camConfig {.width     = 1'920,
                                  .height    = 1'080,
                                  .frameRate = 30};

    CameraIODevice cameraDevice(camConfig);
    const bool opened = cameraDevice.open(QIODevice::ReadOnly);
    assert(opened);

    VideoCaptureConfig capConfig{
        .format             = {.width       = camConfig.width,
                               .height      = camConfig.height,
                               .frameRate   = camConfig.frameRate,
                               .pixelFormat = PixelFormat::Rgb24},

        .expectedFrameBytes = camConfig.expectedFrameBytes(3);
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
