#include <cassert>
#include <iostream>
#include <vector>

#include "RtcpPacket.h"
#include "RtpPacket.h"
#include "RtpStatsTracker.h"

int main() {
    using namespace core::network;

    // 1. Valid RTP round-trip and sequence update
    RtpHeader hdr{.payloadType = 96, .sequenceNumber = 42, .timestamp = 90000, .ssrc = 0x10203040, .marker = true};
    RtpPacket pkt{hdr, {0x01, 0x02, 0x03, 0x04}};
    pkt.setSequenceNumber(43);
    const auto wire = pkt.serialize();
    const auto parsed = RtpPacket::fromRawBytes(wire);
    assert(parsed.isValid());
    assert(parsed.payloadType() == 96);
    assert(parsed.sequenceNumber() == 43);
    assert(parsed.timestamp() == 90000);
    assert(parsed.ssrc() == 0x10203040);
    assert(parsed.marker());
    assert(parsed.payload().size() == 4);

    // 2. Reject invalid RTP version (!= 2)
    auto badVer = wire;
    badVer[0] = 0x40;
    assert(!RtpPacket::fromRawBytes(badVer).isValid());

    // 3. Handle RFC 3550 padding stripping
    auto padded = wire;
    padded[0] |= 0x20;
    padded.push_back(0x00);
    padded.push_back(0x02);
    const auto unpadded = RtpPacket::fromRawBytes(padded);
    assert(unpadded.isValid());
    assert(unpadded.payload().size() == 4);

    // 4. Verify 24-bit signed negative cumulativeLost in RtcpPacket
    RtcpReceiverReport rr{
        .receiverSsrc = 0x11111111,
        .reportBlocks = {RtcpReportBlock{.ssrc = 0x10203040, .fractionLost = 0, .cumulativeLost = -5}}
    };
    const auto rrBytes = RtcpPacket::serializeReceiverReport(rr);
    const auto rrParsed = RtcpPacket::deserializeReceiverReport(rrBytes.data(), rrBytes.size());
    assert(rrParsed.has_value());
    assert(rrParsed->reportBlocks[0].cumulativeLost == -5);

    // 5. Verify RtpStatsTracker wrap-around, loss, out-of-order, and jitter
    RtpStatsTracker tracker{90000};
    auto feed = [&](uint16_t seq, uint32_t ts, uint64_t arrivalUs) {
        RtpPacket p{RtpHeader{96, seq, ts, 0x10203040, false}, {0xAA, 0xBB}};
        tracker.recordPacket(p, 1200, arrivalUs);
    };

    feed(65534, 0, 1'000'000);
    feed(65535, 3000, 1'033'333);
    feed(1, 9000, 1'110'000); // seq 0 missing + 10ms jitter
    feed(2, 12000, 1'133'333);

    const auto snap = tracker.snapshot(1'140'000);
    assert(snap.packetsReceived == 4);
    assert(snap.cumulativeLost == 1);
    assert(snap.packetLossPercent > 19.0 && snap.packetLossPercent < 21.0);
    assert(snap.interarrivalJitterMs > 0.0);
    assert(snap.extendedHighestSeq == 0x10001U);

    const auto rb = tracker.buildRtcpReportBlock(0x12345678, 1000);
    assert(rb.cumulativeLost == 1);
    assert(rb.fractionLost > 0);
    assert(rb.lastSrTimestamp == 0x12345678);

    std::cout << "Unit test for RtpPacket & RtpStatsTracker passed!" << std::endl;
    return 0;
}
