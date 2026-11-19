#include <cassert>
#include <chrono>
#include <iostream>
#include <thread>

#include <QCoreApplication>
#include <QFileInfo>

#include "FileVideoDevice.h"
#include "Pipeline.h"
#include "RawVideoFrame.h"
#include "VideoFrameCaptureStage.h"

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);

    static constexpr int kWidth = 320;
    static constexpr int kHeight = 240;
    static constexpr int kFps = 30;
    static constexpr int kMaxRetries = 50;
    static constexpr auto kRetryDelay = std::chrono::milliseconds(50);

    const QString fixturePath = QStringLiteral(TEST_FIXTURE_DIR) + "/sample_video.mp4";
    assert(QFileInfo::exists(fixturePath));

    core::video::FileVideoConfig fileConfig{
        .filePath = fixturePath,
        .width = kWidth,
        .height = kHeight,
        .frameRate = kFps,
        .loop = true
    };

    core::video::FileVideoDevice fileDevice{fileConfig};
    assert(fileDevice.open(QIODevice::ReadOnly));

    core::video::VideoCaptureConfig captureConfig{
        .format = core::video::VideoFrameFormat{
            .width = static_cast<uint32_t>(kWidth),
            .height = static_cast<uint32_t>(kHeight),
            .frameRate = static_cast<uint32_t>(kFps),
            .pixelFormat = core::video::PixelFormat::Rgb24
        },
        .expectedFrameBytes = fileConfig.expectedFrameBytes(3)
    };

    core::video::VideoFrameCaptureStage captureStage{captureConfig};

    std::optional<core::video::RawVideoFrame> frameOpt;
    std::uint32_t                             frameCount = 0;
    for (int i = 0; i < kMaxRetries && !frameOpt.has_value(); ++i) {
        app.processEvents();
        frameOpt = captureStage.process(&fileDevice);

        if (!frameOpt.has_value()) {
            std::this_thread::sleep_for(kRetryDelay);
        }
        else
        {
            frameCount++;
        }
    }

    assert(frameOpt.has_value());
    assert(frameOpt->format().width == static_cast<uint32_t>(kWidth));
    assert(frameOpt->format().height == static_cast<uint32_t>(kHeight));
    assert(frameOpt->payload().size() == fileConfig.expectedFrameBytes(3));

    fileDevice.close();
    std::cout << "Unit test for FileVideoDevice passed successfully!"
              << "frame count:" << frameCount << std::endl;

    return 0;
}
