#include <cassert>
#include <iostream>
#include <vector>

#include "RtcpPacket.h"

int main() {
    using namespace core::network;

    // 1. Test Sender Report (SR)
    RtcpSenderReport originalSr{
        .senderSsrc = 0x12345678,
        .ntpTimestampMsw = 0xE0000000,
        .ntpTimestampLsw = 0x80000000,
        .rtpTimestamp = 90000,
        .senderPacketCount = 1500,
        .senderOctetCount = 1800000,
        .reportBlocks = {
            RtcpReportBlock{
                .ssrc = 0xAABBCCDD,
                .fractionLost = 5,
                .cumulativeLost = 20,
                .highestSeqNum = 3000,
                .interarrivalJitter = 120,
                .lastSrTimestamp = 0x11223344,
                .delaySinceLastSr = 500
            }
        }
    };

    const auto srBytes = RtcpPacket::serializeSenderReport(originalSr);
    assert(!srBytes.empty());
    assert(srBytes.size() == 28 + 24); // 28 byte SR header + 24 byte report block

    const auto parsedSrOpt = RtcpPacket::deserializeSenderReport(srBytes.data(), srBytes.size());
    assert(parsedSrOpt.has_value());

    const auto& parsedSr = *parsedSrOpt;
    assert(parsedSr.senderSsrc == originalSr.senderSsrc);
    assert(parsedSr.ntpTimestampMsw == originalSr.ntpTimestampMsw);
    assert(parsedSr.ntpTimestampLsw == originalSr.ntpTimestampLsw);
    assert(parsedSr.rtpTimestamp == originalSr.rtpTimestamp);
    assert(parsedSr.senderPacketCount == originalSr.senderPacketCount);
    assert(parsedSr.senderOctetCount == originalSr.senderOctetCount);
    assert(parsedSr.reportBlocks.size() == 1);
    assert(parsedSr.reportBlocks[0].ssrc == 0xAABBCCDD);
    assert(parsedSr.reportBlocks[0].fractionLost == 5);
    assert(parsedSr.reportBlocks[0].cumulativeLost == 20);
    assert(parsedSr.reportBlocks[0].highestSeqNum == 3000);

    // 2. Test Receiver Report (RR)
    RtcpReceiverReport originalRr{
        .receiverSsrc = 0x87654321,
        .reportBlocks = {
            RtcpReportBlock{
                .ssrc = 0x12345678,
                .fractionLost = 2,
                .cumulativeLost = 10,
                .highestSeqNum = 1500,
                .interarrivalJitter = 85,
                .lastSrTimestamp = 0x88776655,
                .delaySinceLastSr = 250
            }
        }
    };

    const auto rrBytes = RtcpPacket::serializeReceiverReport(originalRr);
    assert(!rrBytes.empty());
    assert(rrBytes.size() == 8 + 24);

    const auto parsedRrOpt = RtcpPacket::deserializeReceiverReport(rrBytes.data(), rrBytes.size());
    assert(parsedRrOpt.has_value());

    const auto& parsedRr = *parsedRrOpt;
    assert(parsedRr.receiverSsrc == originalRr.receiverSsrc);
    assert(parsedRr.reportBlocks.size() == 1);
    assert(parsedRr.reportBlocks[0].ssrc == 0x12345678);
    assert(parsedRr.reportBlocks[0].fractionLost == 2);
    assert(parsedRr.reportBlocks[0].cumulativeLost == 10);
    assert(parsedRr.reportBlocks[0].interarrivalJitter == 85);

    std::cout << "Unit test for RtcpPacket passed successfully!" << std::endl;

    return 0;
}
