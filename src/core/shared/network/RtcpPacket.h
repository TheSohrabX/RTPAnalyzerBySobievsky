#pragma once

#include <cstdint>
#include <cstring>
#include <vector>

namespace core::network {

/// RFC 3550 RTCP Packet Types
enum class RtcpPacketType : uint8_t {
    SenderReport = 200,
    ReceiverReport = 201,
    SourceDescription = 202,
    Goodbye = 203,
    ApplicationDefined = 204
};

/// 32-bit RTCP Common Header as defined in RFC 3550 Section 6.1
struct RtcpHeader {
    uint8_t count : 5 {0};
    uint8_t padding : 1 {0};
    uint8_t version : 2 {2};
    uint8_t packetType{static_cast<uint8_t>(RtcpPacketType::SenderReport)};
    uint16_t lengthInWords{0};
};

/// RFC 3550 Section 6.4.2: Report Block inside SR or RR
struct RtcpReportBlock {
    uint32_t ssrc{0};
    uint8_t fractionLost{0};
    int32_t cumulativeLost{0};
    uint32_t highestSeqNum{0};
    uint32_t interarrivalJitter{0};
    uint32_t lastSrTimestamp{0};
    uint32_t delaySinceLastSr{0};
};

/// RFC 3550 Section 6.4.1: Sender Report (SR) Data
struct RtcpSenderReport {
    uint32_t senderSsrc{0};
    uint32_t ntpTimestampMsw{0};
    uint32_t ntpTimestampLsw{0};
    uint32_t rtpTimestamp{0};
    uint32_t senderPacketCount{0};
    uint32_t senderOctetCount{0};
    std::vector<RtcpReportBlock> reportBlocks{};
};

/// RFC 3550 Section 6.4.2: Receiver Report (RR) Data
struct RtcpReceiverReport {
    uint32_t receiverSsrc{0};
    std::vector<RtcpReportBlock> reportBlocks{};
};

/// Shared utility class for serializing and deserializing RFC 3550 RTCP packets.
class RtcpPacket {
public:
    /// Serializes an RTCP Sender Report (SR) into network byte order buffer.
    [[nodiscard]] static auto serializeSenderReport(const RtcpSenderReport& sr) -> std::vector<uint8_t>;

    /// Serializes an RTCP Receiver Report (RR) into network byte order buffer.
    [[nodiscard]] static auto serializeReceiverReport(const RtcpReceiverReport& rr) -> std::vector<uint8_t>;

    /// Deserializes a raw buffer into an RTCP Sender Report.
    [[nodiscard]] static auto deserializeSenderReport(const uint8_t* data, std::size_t size) -> std::optional<RtcpSenderReport>;

    /// Deserializes a raw buffer into an RTCP Receiver Report.
    [[nodiscard]] static auto deserializeReceiverReport(const uint8_t* data, std::size_t size) -> std::optional<RtcpReceiverReport>;
};

} // namespace core::network
