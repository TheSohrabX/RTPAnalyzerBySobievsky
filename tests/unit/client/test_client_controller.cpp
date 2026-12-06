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
    assert(controller.videoPort() == 5004);
    assert(controller.audioPort() == 5006);
    assert(controller.jitterBufferMs() == 100);
    assert(controller.flushOnCodecSwitch());

    bool bufferChanged = false;
    QObject::connect(&controller, &app::gui::StreamingClientController::jitterBufferMsChanged,
                     [&bufferChanged]() { bufferChanged = true; });
    controller.setJitterBufferMs(200);
    assert(controller.jitterBufferMs() == 200);
    assert(bufferChanged);

    controller.setVideoPort(19004);
    controller.setAudioPort(19006);
    controller.startListening();

    for (int i = 0; i < 40 && !controller.isListening(); ++i) {
        app.processEvents();
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
    }

    assert(controller.isListening());
    controller.setJitterBufferMs(50);
    assert(controller.jitterBufferMs() == 50);

    controller.stopListening();

    for (int i = 0; i < 40 && controller.isListening(); ++i) {
        app.processEvents();
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
    }

    assert(!controller.isListening());
    std::cout << "Unit test for StreamingClientController passed!" << std::endl;
    return 0;
}
