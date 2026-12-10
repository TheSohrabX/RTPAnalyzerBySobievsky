#include <cassert>
#include <chrono>
#include <iostream>
#include <thread>

#include <QCoreApplication>

#include "StreamingClientController.h"

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);
    app::gui::StreamingClientController controller;

    assert(!controller.isListening());
    assert(!controller.isBusy());
    assert(controller.serverHost() == "127.0.0.1");
    assert(controller.videoPort() == 5004);
    assert(controller.audioPort() == 5006);
    assert(controller.jitterBufferMs() == 100);
    assert(controller.flushOnCodecSwitch());
    assert(controller.videoBitrateKbps() == 0.0);
    assert(controller.audioBitrateKbps() == 0.0);

    bool hostChanged = false;
    QObject::connect(&controller, &app::gui::StreamingClientController::serverHostChanged,
                     [&hostChanged]() { hostChanged = true; });
    controller.setServerHost("not-a-valid-ip");
    assert(controller.serverHost() == "not-a-valid-ip");
    assert(hostChanged);

    controller.startListening();
    assert(controller.isBusy());

    for (int i = 0; i < 40 && controller.isBusy(); ++i) {
        app.processEvents();
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
    }

    assert(!controller.isBusy());
    assert(!controller.isListening());
    assert(!controller.lastError().isEmpty());
    controller.clearError();
    assert(controller.lastError().isEmpty());

    controller.setServerHost("127.0.0.1");

    bool bufferChanged = false;
    QObject::connect(&controller, &app::gui::StreamingClientController::jitterBufferMsChanged,
                     [&bufferChanged]() { bufferChanged = true; });
    controller.setJitterBufferMs(200);
    assert(controller.jitterBufferMs() == 200);
    assert(bufferChanged);

    controller.setVideoPort(19004);
    controller.setAudioPort(19006);
    controller.startListening();
    assert(controller.isBusy());

    for (int i = 0; i < 40 && (controller.isBusy() || !controller.isListening()); ++i) {
        app.processEvents();
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
    }

    assert(!controller.isBusy());
    assert(controller.isListening());
    controller.setJitterBufferMs(50);
    assert(controller.jitterBufferMs() == 50);

    controller.stopListening();
    assert(controller.isBusy());

    for (int i = 0; i < 40 && (controller.isBusy() || controller.isListening()); ++i) {
        app.processEvents();
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
    }

    assert(!controller.isBusy());
    assert(!controller.isListening());
    std::cout << "Unit test for StreamingClientController passed!" << std::endl;
    return 0;
}
