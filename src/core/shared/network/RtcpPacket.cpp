#include "RtcpPacket.h"

#include <optional>
#include <winsock2.h>

namespace core::network {

/// Serializes an RTCP Sender Report (SR) into network byte order buffer.
auto RtcpPacket::serializeSenderReport(const RtcpSenderReport& sr) -> std::vector<uint8_t> {
    const uint8_t rc = static_cast<uint8_t>(sr.reportBlocks.size() & 0x1F);
    const uint16_t lengthWords = static_cast<uint16_t>(6 + (sr.reportBlocks.size() * 6));

    std::vector<uint8_t> buffer;
    buffer.reserve((lengthWords + 1) * 4);

    buffer.push_back(static_cast<uint8_t>((2 << 6) | rc));
    buffer.push_back(static_cast<uint8_t>(RtcpPacketType::SenderReport));
    buffer.push_back(static_cast<uint8_t>((lengthWords >> 8) & 0xFF));
    buffer.push_back(static_cast<uint8_t>(lengthWords & 0xFF));

    auto append32 = [&buffer](uint32_t val) {
        const uint32_t netVal = htonl(val);
        const auto* p = reinterpret_cast<const uint8_t*>(&netVal);
        buffer.insert(buffer.end(), p, p + 4);
    };

    append32(sr.senderSsrc);
    append32(sr.ntpTimestampMsw);
    append32(sr.ntpTimestampLsw);
    append32(sr.rtpTimestamp);
    append32(sr.senderPacketCount);
    append32(sr.senderOctetCount);

    for (const auto& rb : sr.reportBlocks) {
        append32(rb.ssrc);
        const uint32_t lossWord = (static_cast<uint32_t>(rb.fractionLost) << 24) |
                                  (static_cast<uint32_t>(rb.cumulativeLost) & 0x00FFFFFF);
        append32(lossWord);
        append32(rb.highestSeqNum);
        append32(rb.interarrivalJitter);
        append32(rb.lastSrTimestamp);
        append32(rb.delaySinceLastSr);
    }

    return buffer;
}

/// Serializes an RTCP Receiver Report (RR) into network byte order buffer.
auto RtcpPacket::serializeReceiverReport(const RtcpReceiverReport& rr) -> std::vector<uint8_t> {
    const uint8_t rc = static_cast<uint8_t>(rr.reportBlocks.size() & 0x1F);
    const uint16_t lengthWords = static_cast<uint16_t>(1 + (rr.reportBlocks.size() * 6));

    std::vector<uint8_t> buffer;
    buffer.reserve((lengthWords + 1) * 4);

    buffer.push_back(static_cast<uint8_t>((2 << 6) | rc));
    buffer.push_back(static_cast<uint8_t>(RtcpPacketType::ReceiverReport));
    buffer.push_back(static_cast<uint8_t>((lengthWords >> 8) & 0xFF));
    buffer.push_back(static_cast<uint8_t>(lengthWords & 0xFF));

    auto append32 = [&buffer](uint32_t val) {
        const uint32_t netVal = htonl(val);
        const auto* p = reinterpret_cast<const uint8_t*>(&netVal);
        buffer.insert(buffer.end(), p, p + 4);
    };

    append32(rr.receiverSsrc);

    for (const auto& rb : rr.reportBlocks) {
        append32(rb.ssrc);
        const uint32_t lossWord = (static_cast<uint32_t>(rb.fractionLost) << 24) |
                                  (static_cast<uint32_t>(rb.cumulativeLost) & 0x00FFFFFF);
        append32(lossWord);
        append32(rb.highestSeqNum);
        append32(rb.interarrivalJitter);
        append32(rb.lastSrTimestamp);
        append32(rb.delaySinceLastSr);
    }

    return buffer;
}

/// Deserializes a raw buffer into an RTCP Sender Report.
auto RtcpPacket::deserializeSenderReport(const uint8_t* data, std::size_t size) -> std::optional<RtcpSenderReport> {
    if (!data || size < 28) {
        return std::nullopt;
    }

    const uint8_t version = (data[0] >> 6) & 0x03;
    const uint8_t pt = data[1];

    if (version != 2 || pt != static_cast<uint8_t>(RtcpPacketType::SenderReport)) {
        return std::nullopt;
    }

    const uint8_t rc = data[0] & 0x1F;
    const uint16_t lengthWords = (static_cast<uint16_t>(data[2]) << 8) | data[3];
    const std::size_t expectedSize = (lengthWords + 1) * 4;

    if (size < expectedSize || size < 28 + (rc * 24)) {
        return std::nullopt;
    }

    auto read32 = [data](std::size_t offset) -> uint32_t {
        uint32_t val{0};
        std::memcpy(&val, data + offset, 4);
        return ntohl(val);
    };

    RtcpSenderReport sr{};
    sr.senderSsrc = read32(4);
    sr.ntpTimestampMsw = read32(8);
    sr.ntpTimestampLsw = read32(12);
    sr.rtpTimestamp = read32(16);
    sr.senderPacketCount = read32(20);
    sr.senderOctetCount = read32(24);

    std::size_t offset = 28;
    for (uint8_t i = 0; i < rc; ++i) {
        RtcpReportBlock rb{};
        rb.ssrc = read32(offset);
        const uint32_t lossWord = read32(offset + 4);
        rb.fractionLost = static_cast<uint8_t>((lossWord >> 24) & 0xFF);
        rb.cumulativeLost = static_cast<int32_t>(lossWord & 0x00FFFFFF);
        rb.highestSeqNum = read32(offset + 8);
        rb.interarrivalJitter = read32(offset + 12);
        rb.lastSrTimestamp = read32(offset + 16);
        rb.delaySinceLastSr = read32(offset + 20);

        sr.reportBlocks.push_back(rb);
        offset += 24;
    }

    return sr;
}

/// Deserializes a raw buffer into an RTCP Receiver Report.
auto RtcpPacket::deserializeReceiverReport(const uint8_t* data, std::size_t size) -> std::optional<RtcpReceiverReport> {
    if (!data || size < 8) {
        return std::nullopt;
    }

    const uint8_t version = (data[0] >> 6) & 0x03;
    const uint8_t pt = data[1];

    if (version != 2 || pt != static_cast<uint8_t>(RtcpPacketType::ReceiverReport)) {
        return std::nullopt;
    }

    const uint8_t rc = data[0] & 0x1F;
    const uint16_t lengthWords = (static_cast<uint16_t>(data[2]) << 8) | data[3];
    const std::size_t expectedSize = (lengthWords + 1) * 4;

    if (size < expectedSize || size < 8 + (rc * 24)) {
        return std::nullopt;
    }

    auto read32 = [data](std::size_t offset) -> uint32_t {
        uint32_t val{0};
        std::memcpy(&val, data + offset, 4);
        return ntohl(val);
    };

    RtcpReceiverReport rr{};
    rr.receiverSsrc = read32(4);

    std::size_t offset = 8;
    for (uint8_t i = 0; i < rc; ++i) {
        RtcpReportBlock rb{};
        rb.ssrc = read32(offset);
        const uint32_t lossWord = read32(offset + 4);
        rb.fractionLost = static_cast<uint8_t>((lossWord >> 24) & 0xFF);
        rb.cumulativeLost = static_cast<int32_t>(lossWord & 0x00FFFFFF);
        rb.highestSeqNum = read32(offset + 8);
        rb.interarrivalJitter = read32(offset + 12);
        rb.lastSrTimestamp = read32(offset + 16);
        rb.delaySinceLastSr = read32(offset + 20);

        rr.reportBlocks.push_back(rb);
        offset += 24;
    }

    return rr;
}

} // namespace core::network
