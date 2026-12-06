#include "RtpPacket.h"

#include <cstring>
#include <winsock2.h>

namespace core::network {

namespace {

constexpr size_t kMinRtpHeaderSize = 12;
constexpr uint8_t kRtpVersionTwo = 2;

/// Reads big-endian 16-bit integer from buffer offset.
auto readBe16(const uint8_t* data) noexcept -> uint16_t {
    uint16_t val{0};
    std::memcpy(&val, data, sizeof(uint16_t));
    return ntohs(val);
}

/// Reads big-endian 32-bit integer from buffer offset.
auto readBe32(const uint8_t* data) noexcept -> uint32_t {
    uint32_t val{0};
    std::memcpy(&val, data, sizeof(uint32_t));
    return ntohl(val);
}

} // namespace

/// Constructs an RTP packet from header descriptor and payload bytes.
RtpPacket::RtpPacket(RtpHeader header, std::vector<uint8_t> payload)
    : m_header{header}, m_payload{std::move(payload)}, m_valid{true} {
}

/// Calculates header byte offset past fixed header, CSRCs, and extensions.
auto RtpPacket::computeHeaderSize(const std::vector<uint8_t>& bytes) -> size_t {
    const uint8_t csrcCount = bytes[0] & 0x0F;
    const bool hasExtension = (bytes[0] & 0x10) != 0;
    size_t offset = kMinRtpHeaderSize + (static_cast<size_t>(csrcCount) * 4);

    if (offset > bytes.size()) {
        return 0;
    }

    if (hasExtension) {
        if (offset + 4 > bytes.size()) {
            return 0;
        }

        const uint16_t extWords = readBe16(&bytes[offset + 2]);
        offset += 4 + (static_cast<size_t>(extWords) * 4);
    }

    return (offset <= bytes.size()) ? offset : 0;
}

/// Calculates payload end index after stripping RFC 3550 padding if present.
auto RtpPacket::computePayloadEnd(const std::vector<uint8_t>& bytes, size_t headerSize) -> size_t {
    const bool hasPadding = (bytes[0] & 0x20) != 0;

    if (!hasPadding) {
        return bytes.size();
    }

    const uint8_t padBytes = bytes.back();

    if (padBytes == 0 || headerSize + padBytes > bytes.size()) {
        return 0;
    }

    return bytes.size() - padBytes;
}

/// Constructs an RTP packet parsed from raw network datagram wire bytes.
auto RtpPacket::fromRawBytes(const std::vector<uint8_t>& bytes) -> RtpPacket {
    if (bytes.size() < kMinRtpHeaderSize || ((bytes[0] >> 6) & 0x03) != kRtpVersionTwo) {
        return RtpPacket{};
    }

    const size_t headerSize = computeHeaderSize(bytes);
    const size_t payloadEnd = (headerSize > 0) ? computePayloadEnd(bytes, headerSize) : 0;

    if (headerSize == 0 || payloadEnd <= headerSize) {
        return RtpPacket{};
    }

    const RtpHeader header{
        .payloadType = static_cast<uint8_t>(bytes[1] & 0x7F),
        .sequenceNumber = readBe16(&bytes[2]),
        .timestamp = readBe32(&bytes[4]),
        .ssrc = readBe32(&bytes[8]),
        .marker = (bytes[1] & 0x80) != 0
    };

    return RtpPacket{header, std::vector<uint8_t>(bytes.begin() + static_cast<ptrdiff_t>(headerSize),
                                                  bytes.begin() + static_cast<ptrdiff_t>(payloadEnd))};
}

/// Serializes RTP packet into RFC 3550 wire format (12-byte header + payload).
auto RtpPacket::serialize() const -> std::vector<uint8_t> {
    std::vector<uint8_t> wire(kMinRtpHeaderSize + m_payload.size());
    wire[0] = 0x80;
    wire[1] = static_cast<uint8_t>((m_header.payloadType & 0x7F) | (m_header.marker ? 0x80 : 0x00));
    const uint16_t netSeq = htons(m_header.sequenceNumber);
    const uint32_t netTs = htonl(m_header.timestamp);
    const uint32_t netSsrc = htonl(m_header.ssrc);
    std::memcpy(&wire[2], &netSeq, sizeof(uint16_t));
    std::memcpy(&wire[4], &netTs, sizeof(uint32_t));
    std::memcpy(&wire[8], &netSsrc, sizeof(uint32_t));

    if (!m_payload.empty()) {
        std::memcpy(&wire[kMinRtpHeaderSize], m_payload.data(), m_payload.size());
    }

    return wire;
}

} // namespace core::network
