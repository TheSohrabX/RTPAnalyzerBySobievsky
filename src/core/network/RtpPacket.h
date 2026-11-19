#pragma once

#include <cstdint>
#include <vector>

namespace core::network {

/// Standard RTP Packet representation with RFC 3550 header fields.
class RtpPacket {
public:
    /// Default constructor.
    RtpPacket() = default;

    /// Constructs an RTP packet with explicit header parameters.
    RtpPacket(uint8_t payloadType, uint16_t seqNum, uint32_t timestamp, uint32_t ssrc, bool marker,
              std::vector<uint8_t> payload);

    /// Constructs an RTP packet directly parsed from raw network datagram wire bytes.
    static auto fromRawBytes(const std::vector<uint8_t>& bytes) -> RtpPacket;

    /// Serializes RTP packet into RFC 3550 wire format (12-byte header + payload).
    [[nodiscard]] auto serialize() const -> std::vector<uint8_t>;

    /// RTP payload type (PT).
    [[nodiscard]] auto payloadType() const noexcept -> uint8_t {
        return m_payloadType;
    }

    /// Sequence number.
    [[nodiscard]] auto sequenceNumber() const noexcept -> uint16_t {
        return m_sequenceNumber;
    }

    /// RTP timestamp.
    [[nodiscard]] auto timestamp() const noexcept -> uint32_t {
        return m_timestamp;
    }

    /// Synchronization source identifier.
    [[nodiscard]] auto ssrc() const noexcept -> uint32_t {
        return m_ssrc;
    }

    /// Marker bit (e.g. end of video frame).
    [[nodiscard]] auto marker() const noexcept -> bool {
        return m_marker;
    }

    /// Raw payload data.
    [[nodiscard]] auto payload() const noexcept -> const std::vector<uint8_t>& {
        return m_payload;
    }

    /// True if packet contains valid data.
    [[nodiscard]] auto isValid() const noexcept -> bool {
        return !m_payload.empty();
    }

private:
    uint8_t m_payloadType{96};
    uint16_t m_sequenceNumber{0};
    uint32_t m_timestamp{0};
    uint32_t m_ssrc{0x12345678};
    bool m_marker{false};
    std::vector<uint8_t> m_payload{};
};

} // namespace core::network
