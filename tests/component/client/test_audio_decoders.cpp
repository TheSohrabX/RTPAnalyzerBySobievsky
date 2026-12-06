#include <cassert>
#include <cstdint>
#include <iostream>
#include <vector>

#include "AudioRtpPayloaderStage.h"
#include "DynamicAudioDecoderStage.h"
#include "DynamicAudioEncoderStage.h"

int main() {
    using namespace core::audio;
    using namespace core::network;

    AudioEncoderConfig encCfg{
        .codec = AudioCodecType::Opus,
        .sampleRate = 48'000,
        .channelCount = 2,
        .bitrateKbps = 64,
        .qualityProfile = AudioQualityProfile::Music
    };

    DynamicAudioEncoderStage encoder{encCfg};
    AudioRtpPayloaderStage payloader{AudioRtpConfig{98, 0, 0x50607080}};
    DynamicAudioDecoderStage decoder{AudioDecoderMapConfig{98, 0}};

    bool sawAudioSwitch = false;
    decoder.setCodecSwitchCallback([&sawAudioSwitch](const AudioCodecSwitchEvent& ev) {
        if (ev.previousCodec == AudioCodecType::Opus && ev.newCodec == AudioCodecType::Pcmu && ev.payloadType == 0) {
            sawAudioSwitch = true;
        }
    });

    const AudioFrameFormat fmt{48'000, 2, 20, AudioSampleFormat::S16Le};
    const size_t rawBytes = fmt.expectedFrameBytes();

    auto runFrames = [&](int count, uint64_t& ptsUs, AudioCodecType expectedCodec) {
        int decodedCount = 0;

        for (int i = 0; i < count; ++i) {
            std::vector<uint8_t> pcm(rawBytes, static_cast<uint8_t>((i * 11) & 0x7F));
            auto enc = encoder.process(RawAudioFrame{fmt, std::move(pcm), ptsUs});
            ptsUs += 20'000;

            if (!enc.has_value()) {
                continue;
            }

            auto pkts = payloader.process(std::move(*enc));

            if (!pkts.has_value()) {
                continue;
            }

            for (auto& pkt : *pkts) {
                auto dec = decoder.process(std::move(pkt));

                if (dec.has_value() && dec->codec == expectedCodec && dec->frame.isValid()) {
                    ++decodedCount;
                }
            }
        }

        return decodedCount;
    };

    uint64_t ptsUs = 20'000;
    assert(runFrames(6, ptsUs, AudioCodecType::Opus) > 0);

    // Live quality profile switch Voice + Bitrate change
    encoder.setQualityProfile(AudioQualityProfile::Voice);
    encoder.setBitrate(32);
    assert(runFrames(6, ptsUs, AudioCodecType::Opus) > 0);

    // Live codec switch Opus (PT 98) -> PCMU (PT 0)
    encoder.switchCodec(AudioCodecType::Pcmu);
    assert(runFrames(8, ptsUs, AudioCodecType::Pcmu) > 0);
    assert(sawAudioSwitch);

    std::cout << "Component test for DynamicAudioDecoder (Opus Voice/Music -> PCMU) passed!" << std::endl;
    return 0;
}
