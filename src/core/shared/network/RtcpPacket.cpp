#include "RtcpPacket.h"

#include <cstring>
#include <winsock2.h>

namespace core::network {

namespace {

/// Appends a 32-bit unsigned integer in network byte order.
void appendBe32(std::vector<uint8_t>& buffer, uint32_t value) {
    const uint32_t netVal = htonl(value);
    const auto* bytes = reinterpret_cast<const uint8_t*>(&netVal);
    buffer.insert(buffer.end(), bytes, bytes + 4);
}

/// Reads a 32-bit unsigned integer in network byte order at offset.
auto readBe32(const uint8_t* data, std::size_t offset) noexcept -> uint32_t {
    uint32_t value{0};
    std::memcpy(&value, data + offset, sizeof(uint32_t));
    return ntohl(value);
}

/// Sign-extends an RFC 3550 24-bit signed cumulative packet loss integer.
auto signExtend24(uint32_t raw24) noexcept -> int32_t {
    const uint32_t masked = raw24 & 0x00FFFFFFU;

    if ((masked & 0x00800000U) != 0U) {
        return static_cast<int32_t>(masked | 0xFF000000U);
    }

    return static_cast<int32_t>(masked);
}

/// Writes common 4-byte RTCP header into buffer.
void appendCommonHeader(std::vector<uint8_t>& buffer, uint8_t reportCount, uint8_t packetType) {
    const uint8_t countBits = static_cast<uint8_t>(reportCount & 0x1F);
    const uint16_t baseWords = (packetType == static_cast<uint8_t>(RtcpPacketType::SenderReport)) ? 6 : 1;
    const uint16_t lengthWords = static_cast<uint16_t>(baseWords + (countBits * 6));
    buffer.reserve(static_cast<std::size_t>(lengthWords + 1) * 4);
    buffer.push_back(static_cast<uint8_t>((2U << 6) | countBits));
    buffer.push_back(packetType);
    buffer.push_back(static_cast<uint8_t>((lengthWords >> 8) & 0xFF));
    buffer.push_back(static_cast<uint8_t>(lengthWords & 0xFF));
}

/// Appends one 24-byte RFC 3550 report block to buffer.
void appendReportBlock(std::vector<uint8_t>& buffer, const RtcpReportBlock& rb) {
    const uint32_t lossWord = (static_cast<uint32_t>(rb.fractionLost) << 24) |
                              (static_cast<uint32_t>(rb.cumulativeLost) & 0x00FFFFFFU);

    appendBe32(buffer, rb.ssrc);
    appendBe32(buffer, lossWord);
    appendBe32(buffer, rb.highestSeqNum);
    appendBe32(buffer, rb.interarrivalJitter);
    appendBe32(buffer, rb.lastSrTimestamp);
    appendBe32(buffer, rb.delaySinceLastSr);
}

/// Parses one 24-byte RFC 3550 report block from buffer offset.
auto parseReportBlock(const uint8_t* data, std::size_t offset) noexcept -> RtcpReportBlock {
    const uint32_t lossWord = readBe32(data, offset + 4);

    return RtcpReportBlock{
        .ssrc = readBe32(data, offset),
        .fractionLost = static_cast<uint8_t>((lossWord >> 24) & 0xFF),
        .cumulativeLost = signExtend24(lossWord),
        .highestSeqNum = readBe32(data, offset + 8),
        .interarrivalJitter = readBe32(data, offset + 12),
        .lastSrTimestamp = readBe32(data, offset + 16),
        .delaySinceLastSr = readBe32(data, offset + 20)
    };
}

/// Validates RTCP packet version, type, and total length bounds.
auto validateRtcpHeader(const uint8_t* data, std::size_t size, RtcpPacketType expectedType) noexcept -> bool {
    const std::size_t minBase = (expectedType == RtcpPacketType::SenderReport) ? 28 : 8;

    if (!data || size < minBase) {
        return false;
    }

    const uint8_t version = (data[0] >> 6) & 0x03;
    const uint8_t rc = data[0] & 0x1F;
    const uint16_t lengthWords = static_cast<uint16_t>((static_cast<uint16_t>(data[2]) << 8) | data[3]);
    const std::size_t expectedBytes = (static_cast<std::size_t>(lengthWords) + 1) * 4;
    return version == 2 && data[1] == static_cast<uint8_t>(expectedType) && size >= expectedBytes &&
           size >= minBase + (static_cast<std::size_t>(rc) * 24);
}

} // namespace

/// Serializes an RTCP Sender Report (SR) into network byte order buffer.
auto RtcpPacket::serializeSenderReport(const RtcpSenderReport& sr) -> std::vector<uint8_t> {
    std::vector<uint8_t> buffer;
    appendCommonHeader(buffer, static_cast<uint8_t>(sr.reportBlocks.size()),
                       static_cast<uint8_t>(RtcpPacketType::SenderReport));

    appendBe32(buffer, sr.senderSsrc);
    appendBe32(buffer, sr.ntpTimestampMsw);
    appendBe32(buffer, sr.ntpTimestampLsw);
    appendBe32(buffer, sr.rtpTimestamp);
    appendBe32(buffer, sr.senderPacketCount);
    appendBe32(buffer, sr.senderOctetCount);

    for (const auto& rb : sr.reportBlocks) {
        appendReportBlock(buffer, rb);
    }

    return buffer;
}

/// Serializes an RTCP Receiver Report (RR) into network byte order buffer.
auto RtcpPacket::serializeReceiverReport(const RtcpReceiverReport& rr) -> std::vector<uint8_t> {
    std::vector<uint8_t> buffer;
    appendCommonHeader(buffer, static_cast<uint8_t>(rr.reportBlocks.size()),
                       static_cast<uint8_t>(RtcpPacketType::ReceiverReport));

    appendBe32(buffer, rr.receiverSsrc);

    for (const auto& rb : rr.reportBlocks) {
        appendReportBlock(buffer, rb);
    }

    return buffer;
}

/// Deserializes a raw buffer into an RTCP Sender Report.
auto RtcpPacket::deserializeSenderReport(const uint8_t* data, std::size_t size) -> std::optional<RtcpSenderReport> {
    if (!validateRtcpHeader(data, size, RtcpPacketType::SenderReport)) {
        return std::nullopt;
    }

    RtcpSenderReport sr{
        .senderSsrc = readBe32(data, 4),
        .ntpTimestampMsw = readBe32(data, 8),
        .ntpTimestampLsw = readBe32(data, 12),
        .rtpTimestamp = readBe32(data, 16),
        .senderPacketCount = readBe32(data, 20),
        .senderOctetCount = readBe32(data, 24),
        .reportBlocks = {}
    };

    const uint8_t rc = data[0] & 0x1F;

    for (uint8_t i = 0; i < rc; ++i) {
        sr.reportBlocks.push_back(parseReportBlock(data, 28 + (static_cast<std::size_t>(i) * 24)));
    }

    return sr;
}

/// Deserializes a raw buffer into an RTCP Receiver Report.
auto RtcpPacket::deserializeReceiverReport(const uint8_t* data, std::size_t size) -> std::optional<RtcpReceiverReport> {
    if (!validateRtcpHeader(data, size, RtcpPacketType::ReceiverReport)) {
        return std::nullopt;
    }

    RtcpReceiverReport rr{.receiverSsrc = readBe32(data, 4), .reportBlocks = {}};
    const uint8_t rc = data[0] & 0x1F;

    for (uint8_t i = 0; i < rc; ++i) {
        rr.reportBlocks.push_back(parseReportBlock(data, 8 + (static_cast<std::size_t>(i) * 24)));
    }

    return rr;
}

} // namespace core::network
