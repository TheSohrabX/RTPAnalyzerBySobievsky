#pragma once

#include <cstdint>
#include <vector>

namespace core::network {

/// Header parameters for constructing an RFC 3550 RTP packet.
struct RtpHeader {
    uint8_t payloadType{96};
    uint16_t sequenceNumber{0};
    uint32_t timestamp{0};
    uint32_t ssrc{0x12345678};
    bool marker{false};
};

/// Standard RTP Packet representation with RFC 3550 header fields.
class RtpPacket {
public:
    /// Default constructor.
    RtpPacket() = default;

    /// Constructs an RTP packet from header descriptor and payload bytes.
    RtpPacket(RtpHeader header, std::vector<uint8_t> payload);

    /// Constructs an RTP packet parsed from raw network datagram wire bytes.
    [[nodiscard]] static auto fromRawBytes(const std::vector<uint8_t>& bytes) -> RtpPacket;

    /// Serializes RTP packet into RFC 3550 wire format (12-byte header + payload).
    [[nodiscard]] auto serialize() const -> std::vector<uint8_t>;

    /// Updates sequence number in place for continuous SSRC sequencing.
    void setSequenceNumber(uint16_t sequenceNumber) noexcept {
        m_header.sequenceNumber = sequenceNumber;
    }

    /// Updates RTP payload type in place.
    void setPayloadType(uint8_t payloadType) noexcept {
        m_header.payloadType = payloadType;
    }

    /// Returns RTP payload type (PT).
    [[nodiscard]] auto payloadType() const noexcept -> uint8_t {
        return m_header.payloadType;
    }

    /// Returns 16-bit sequence number.
    [[nodiscard]] auto sequenceNumber() const noexcept -> uint16_t {
        return m_header.sequenceNumber;
    }

    /// Returns 32-bit RTP timestamp.
    [[nodiscard]] auto timestamp() const noexcept -> uint32_t {
        return m_header.timestamp;
    }

    /// Returns synchronization source identifier.
    [[nodiscard]] auto ssrc() const noexcept -> uint32_t {
        return m_header.ssrc;
    }

    /// Returns marker bit (e.g. end of video frame).
    [[nodiscard]] auto marker() const noexcept -> bool {
        return m_header.marker;
    }

    /// Returns raw payload data (excluding RTP header and padding).
    [[nodiscard]] auto payload() const noexcept -> const std::vector<uint8_t>& {
        return m_payload;
    }

    /// Returns true if packet carries a valid RFC 3550 v2 packet with payload.
    [[nodiscard]] auto isValid() const noexcept -> bool {
        return m_valid && !m_payload.empty();
    }

private:
    /// Calculates header byte offset past fixed header, CSRCs, and extensions.
    [[nodiscard]] static auto computeHeaderSize(const std::vector<uint8_t>& bytes) -> size_t;

    /// Calculates payload end index after stripping RFC 3550 padding if present.
    [[nodiscard]] static auto computePayloadEnd(const std::vector<uint8_t>& bytes, size_t headerSize) -> size_t;

    RtpHeader m_header{};
    std::vector<uint8_t> m_payload{};
    bool m_valid{false};
};

} // namespace core::network
