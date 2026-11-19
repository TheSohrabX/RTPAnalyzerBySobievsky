#include <cassert>
#include <cstdint>
#include <iostream>
#include <vector>

#include "Pipeline.h"
#include "RawVideoFrame.h"
#include "EncodedVideoPacket.h"
#include "IVideoEncoderStage.h"
#include "H264EncoderStage.h"

using namespace core::pipeline;
using namespace core::video;

static constexpr std::uint32_t imageWidth  = 1'920;
static constexpr std::uint32_t imageHeight = 1'080;
static constexpr std::uint32_t frameRate   = 30;
static constexpr std::uint32_t bitrateKbps = 2'000;

/// Verifies standalone H264EncoderStage converting raw video frame to H.264 NALUs.
int main() {
    VideoEncoderConfig config{
        .codec       = VideoCodecType::H264,
        .width       = imageWidth,
        .height      = imageHeight,
        .frameRate   = frameRate,
        .bitrateKbps = bitrateKbps
    };

    H264EncoderStage encoder(config);
    assert(encoder.isOperational());

    const size_t rawBytes = imageWidth * imageHeight * 3;
    std::vector<uint8_t> rgbBuffer(rawBytes, 0x7F);

    VideoFrameFormat format{
        .width       = imageWidth,
        .height      = imageHeight,
        .frameRate   = frameRate,
        .pixelFormat = PixelFormat::Rgb24
    };

    RawVideoFrame rawFrame(format, std::move(rgbBuffer), 1000);
    auto encoded = encoder.process(std::move(rawFrame));

    assert(encoded.has_value());
    assert(encoded->isValid());
    assert(encoded->codec() == VideoCodecType::H264);
    assert(!encoded->payload().empty());

    std::cout << "Encoded H.264 packet size: " << encoded->payload().size() << " bytes" << std::endl;
    std::cout << "Component test: H264EncoderStage passed!" << std::endl;

    return 0;
}
