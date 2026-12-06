#include <cassert>
#include <cstdint>
#include <iostream>
#include <vector>

#include "DynamicVideoDecoderStage.h"
#include "DynamicVideoEncoderStage.h"
#include "VideoRtpPayloaderStage.h"

int main() {
    using namespace core::video;
    using namespace core::network;

    // Start at 640x480 H.264, switch resolution to 1280x720, then switch codec to VP8
    VideoEncoderConfig encCfg{
        .codec = VideoCodecType::H264,
        .inputWidth = 640,
        .inputHeight = 480,
        .width = 640,
        .height = 480,
        .frameRate = 30,
        .bitrateKbps = 1500
    };

    DynamicVideoEncoderStage encoder{encCfg};
    VideoRtpPayloaderStage payloader{VideoRtpConfig{96, 97, 0x10203040}};
    DynamicVideoDecoderStage decoder{VideoDecoderMapConfig{96, 97}};

    bool sawCodecSwitch = false;
    decoder.setCodecSwitchCallback([&sawCodecSwitch](const VideoCodecSwitchEvent& ev) {
        if (ev.previousCodec == VideoCodecType::H264 && ev.newCodec == VideoCodecType::VP8 && ev.payloadType == 97) {
            sawCodecSwitch = true;
        }
    });

    auto pushFrames = [&](int count, uint64_t& ptsUs, uint32_t expectedW, uint32_t expectedH, VideoCodecType expCodec) {
        int decodedCount = 0;

        for (int i = 0; i < count; ++i) {
            std::vector<uint8_t> rgb(640 * 480 * 3, static_cast<uint8_t>((i * 17) & 0xFF));
            RawVideoFrame raw{VideoFrameFormat{640, 480, 30, PixelFormat::Rgb24}, std::move(rgb), ptsUs};
            ptsUs += 33'333;
            auto enc = encoder.process(std::move(raw));

            if (!enc.has_value()) {
                continue;
            }

            auto rtpBatch = payloader.process(std::move(*enc));

            if (!rtpBatch.has_value()) {
                continue;
            }

            for (auto& pkt : *rtpBatch) {
                auto dec = decoder.process(std::move(pkt));

                if (dec.has_value() && dec->codec == expCodec && dec->frame.format().width == expectedW &&
                    dec->frame.format().height == expectedH) {
                    ++decodedCount;
                }
            }
        }

        return decodedCount;
    };

    uint64_t ptsUs = 100'000;
    assert(pushFrames(8, ptsUs, 640, 480, VideoCodecType::H264) > 0);

    // Dynamic live resolution change: 640x480 -> 1280x720
    encoder.setResolution(1280, 720);
    assert(pushFrames(8, ptsUs, 1280, 720, VideoCodecType::H264) > 0);

    // Dynamic live codec change: H.264 (PT 96) -> VP8 (PT 97)
    encoder.switchCodec(VideoCodecType::VP8);
    assert(pushFrames(8, ptsUs, 1280, 720, VideoCodecType::VP8) > 0);
    assert(sawCodecSwitch);

    std::cout << "Component test for DynamicVideoDecoder (H264, 480p->720p, H264->VP8) passed!" << std::endl;
    return 0;
}
