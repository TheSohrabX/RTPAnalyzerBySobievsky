# Client Network Library
add_library(core_client_network STATIC
    UdpReceiverStage.h
    UdpReceiverStage.cpp
    IJitterBuffer.h
    JitterBufferStage.h
    JitterBufferStage.cpp
    RtcpReceiverSession.h
    RtcpReceiverSession.cpp
)

target_compile_features(core_client_network PUBLIC cxx_std_20)

target_include_directories(core_client_network PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(core_client_network PUBLIC
    core_shared_utils
    core_shared_network
    Qt6::Core
    Qt6::Network
    ws2_32
)
