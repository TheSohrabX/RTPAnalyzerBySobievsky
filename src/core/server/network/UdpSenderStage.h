#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <QHostAddress>
#include <QUdpSocket>

#include "Pipeline.h"
#include "RtpPacket.h"

namespace core::network {

/// Configuration for UDP destination endpoint.
struct UdpTransportConfig {
    std::string destinationIp{"127.0.0.1"};
    uint16_t destinationPort{5004};
};

/// Summary of a transmitted batch of RTP datagrams.
struct UdpSendSummary {
    size_t packetCount{0};
    size_t totalWireBytes{0};
    size_t totalPayloadOctets{0};
    uint32_t lastRtpTimestamp{0};
    uint8_t lastPayloadType{0};
};

/// Pipeline stage that transmits a batch of RTP datagrams over UDP socket.
class UdpSenderStage : public core::pipeline::IPipelineStage<std::vector<RtpPacket>, UdpSendSummary> {
public:
    /// Constructs UDP sender stage.
    explicit UdpSenderStage(UdpTransportConfig config);

    /// Destructor.
    ~UdpSenderStage() override;

    /// Move constructor.
    UdpSenderStage(UdpSenderStage&&) noexcept;

    /// Move assignment operator.
    auto operator=(UdpSenderStage&&) noexcept -> UdpSenderStage&;

    /// Transmits RTP packets over UDP and returns detailed batch summary.
    auto process(std::vector<RtpPacket> packets) -> std::optional<UdpSendSummary> override;

    /// Dynamically updates destination IP and port.
    void updateDestination(const std::string& ip, uint16_t port);

private:
    UdpTransportConfig m_config{};
    std::unique_ptr<QUdpSocket> m_socket{};
    QHostAddress m_targetAddress{};
};

} // namespace core::network
