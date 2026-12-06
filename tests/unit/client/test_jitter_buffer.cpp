#include <cassert>
#include <iostream>

#include "JitterBufferStage.h"

int main() {
    using namespace core::network;

    // 1. Out-of-order restoration + target latency playout
    JitterBufferStage jb{JitterBufferConfig{.targetLatencyMs = 100, .clockRateHz = 90000, .frameIntervalMs = 33}};
    auto makePkt = [](uint16_t seq, uint32_t ts, uint8_t pt = 96) {
        return RtpPacket{RtpHeader{pt, seq, ts, 0x10203040, true}, {0x01, 0x02, 0x03}};
    };

    jb.push(makePkt(1, 0), 1'000'000);
    jb.push(makePkt(3, 6000), 1'066'000);
    jb.push(makePkt(2, 3000), 1'070'000); // Arrived out of order

    assert(jb.popReady(1'050'000).empty()); // Still inside 100 ms target depth
    const auto statsMid = jb.stats(1'070'000);
    assert(statsMid.queuedPackets == 3);
    assert(statsMid.reorderedPackets == 1);
    assert(statsMid.occupancyMs > 50.0);

    const auto out = jb.popReady(1'200'000);
    assert(out.size() == 3);
    assert(out[0].sequenceNumber() == 1);
    assert(out[1].sequenceNumber() == 2);
    assert(out[2].sequenceNumber() == 3);

    // 2. Late arrival dropped after playout moved past seq 3
    jb.push(makePkt(2, 3000), 1'210'000);
    assert(jb.stats(1'210'000).droppedLatePackets == 1);

    // 3. Underflow detection when queue remains empty past deadline
    assert(jb.popReady(1'300'000).empty());
    assert(jb.stats(1'300'000).underflowCount >= 1);

    // 4. Dynamic live resize 100ms -> 20ms releases buffered packet sooner
    jb.push(makePkt(4, 9000), 1'310'000);
    jb.setTargetLatencyMs(20);
    assert(jb.stats(1'310'000).targetLatencyMs == 20);
    assert(!jb.popReady(1'340'000).empty());

    // 5. Payload type change flushes stale old-codec packets when enabled
    jb.setTargetLatencyMs(200);
    jb.setFlushOnPayloadTypeChange(true);
    jb.push(makePkt(5, 12000, 96), 2'000'000);
    jb.push(makePkt(6, 15000, 96), 2'033'000);
    jb.push(makePkt(7, 18000, 97), 2'066'000); // Switch H264 (96) -> VP8 (97)
    const auto switchStats = jb.stats(2'066'000);
    assert(switchStats.flushedOnSwitchPackets == 2);
    assert(switchStats.queuedPackets == 1);

    // 6. 16-bit sequence number wrap-around (65534 -> 65535 -> 0 -> 1)
    jb.reset();
    jb.setTargetLatencyMs(50);
    jb.push(makePkt(65534, 0), 3'000'000);
    jb.push(makePkt(0, 6000), 3'066'000);
    jb.push(makePkt(65535, 3000), 3'070'000);
    jb.push(makePkt(1, 9000), 3'100'000);
    const auto wrapped = jb.popReady(3'250'000);
    assert(wrapped.size() == 4);
    assert(wrapped[0].sequenceNumber() == 65534);
    assert(wrapped[1].sequenceNumber() == 65535);
    assert(wrapped[2].sequenceNumber() == 0);
    assert(wrapped[3].sequenceNumber() == 1);

    std::cout << "Unit test for JitterBufferStage passed!" << std::endl;
    return 0;
}
