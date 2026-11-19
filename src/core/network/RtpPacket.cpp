#include "RtpPacket.h"

#include <cstring>
#include <winsock2.h>

namespace core::network {

/// Constructs an RTP packet with explicit header parameters.
RtpPacket::RtpPacket(uint8_t pt, uint16_t seq, uint32_t ts, uint32_t ssrc, bool m, std::vector<uint8_t> p)
    : m_payloadType{pt}, m_sequenceNumber{seq}, m_timestamp{ts}, m_ssrc{ssrc}, m_marker{m}, m_payload{std::move(p)} {
}

/// Constructs an RTP packet directly parsed from raw network datagram wire bytes.
auto RtpPacket::fromRawBytes(const std::vector<uint8_t>& bytes) -> RtpPacket {
    if (bytes.size() < 12) {
        return RtpPacket{};
    }

    const uint8_t pt = bytes[1] & 0x7F;
    const bool marker = (bytes[1] & 0x80) != 0;

    uint16_t seq = 0;
    std::memcpy(&seq, &bytes[2], sizeof(uint16_t));
    seq = ntohs(seq);

    uint32_t ts = 0;
    std::memcpy(&ts, &bytes[4], sizeof(uint32_t));
    ts = ntohl(ts);

    uint32_t ssrc = 0;
    std::memcpy(&ssrc, &bytes[8], sizeof(uint32_t));
    ssrc = ntohl(ssrc);

    std::vector<uint8_t> payload(bytes.begin() + 12, bytes.end());
    return RtpPacket{pt, seq, ts, ssrc, marker, std::move(payload)};
}

/// Serializes RTP packet into RFC 3550 wire format (12-byte header + payload).
auto RtpPacket::serialize() const -> std::vector<uint8_t> {
    std::vector<uint8_t> wire(12 + m_payload.size());

    wire[0] = 0x80; // V=2, P=0, X=0, CC=0
    wire[1] = (m_payloadType & 0x7F) | (m_marker ? 0x80 : 0x00);

    const uint16_t netSeq = htons(m_sequenceNumber);
    std::memcpy(&wire[2], &netSeq, sizeof(uint16_t));

    const uint32_t netTs = htonl(m_timestamp);
    std::memcpy(&wire[4], &netTs, sizeof(uint32_t));

    const uint32_t netSsrc = htonl(m_ssrc);
    std::memcpy(&wire[8], &netSsrc, sizeof(uint32_t));

    std::memcpy(&wire[12], m_payload.data(), m_payload.size());
    return wire;
}

} // namespace core::network
