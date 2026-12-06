# Shared Network Library
add_library(core_shared_network STATIC
    RtpPacket.h
    RtpPacket.cpp
    RtcpPacket.h
    RtcpPacket.cpp
    RtpStatsTracker.h
    RtpStatsTracker.cpp
)

target_compile_features(core_shared_network PUBLIC cxx_std_20)

target_include_directories(core_shared_network PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(core_shared_network PUBLIC
    Qt6::Core
    Qt6::Network
    ws2_32
)
