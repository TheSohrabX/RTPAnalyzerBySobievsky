#include <cassert>
#include <chrono>
#include <iostream>
#include <thread>

#include <QCoreApplication>

#include "RtcpReceiverSession.h"
#include "RtcpSenderSession.h"

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);

    static constexpr uint32_t kServerSsrc = 0x12345678;
    static constexpr uint32_t kClientSsrc = 0x87654321;
    static constexpr quint16 kRtcpPort = 15005;
    static constexpr int kMaxRetries = 20;
    static constexpr auto kRetryDelay = std::chrono::milliseconds(50);

    core::network::RtcpReceiverConfig rxConfig{
        .receiverSsrc = kClientSsrc,
        .listenPort = kRtcpPort
    };

    core::network::RtcpReceiverSession receiver{rxConfig};
    assert(receiver.start());

    core::network::RtcpSenderConfig txConfig{
        .ssrc = kServerSsrc,
        .destinationHost = "127.0.0.1",
        .destinationPort = kRtcpPort,
        .intervalMs = 100
    };

    core::network::RtcpSenderSession sender{txConfig};
    assert(sender.start());

    sender.updateStreamStats(90000, 150, 200000);

    bool receivedSr = false;
    QObject::connect(&receiver, &core::network::RtcpReceiverSession::senderReportReceived,
                     [&receivedSr](const core::network::RtcpSenderReport& sr) {
                         if (sr.senderSsrc == kServerSsrc && sr.senderPacketCount == 150) {
                             receivedSr = true;
                         }
                     });

    sender.sendSenderReport();

    for (int i = 0; i < kMaxRetries && !receivedSr; ++i) {
        app.processEvents();
        std::this_thread::sleep_for(kRetryDelay);
    }

    assert(receivedSr);

    sender.stop();
    receiver.stop();

    std::cout << "Integration test for RTCP SR transmission passed successfully!" << std::endl;

    return 0;
}
