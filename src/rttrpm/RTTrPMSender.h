#pragma once

#include "rttrpm/RTTrPMPacket.h"
#include "natnet/MocapFrame.h"
#include "transform/CoordinateTransform.h"
#include <string>
#include <thread>
#include <atomic>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>

struct RTTrPMConfig {
    std::string destinationAddress = "127.0.0.1";
    uint16_t port = 24002;
    float sendRateHz = 100.0f;
    uint32_t context = 1;  // BlackTrax chapter ID (always ≥ 1)
    RTTrPMBuildConfig buildConfig;
};

class RTTrPMSender {
public:
    RTTrPMSender(FrameBuffer& frameBuffer, CoordinateTransform& transform);
    ~RTTrPMSender();

    bool start(const RTTrPMConfig& config);
    void stop();
    bool isRunning() const { return m_running.load(); }

    uint64_t packetsSent() const { return m_packetsSent.load(); }
    uint64_t bytesSent() const { return m_bytesSent.load(); }
    float currentSendRateHz() const { return m_measuredRate.load(); }
    const RTTrPMConfig& config() const { return m_config; }

private:
    void sendLoop();

    FrameBuffer& m_frameBuffer;
    CoordinateTransform& m_transform;
    RTTrPMConfig m_config;
    RTTrPMPacketBuilder m_builder;

    std::thread m_thread;
    std::atomic<bool> m_running{false};
    std::atomic<uint64_t> m_packetsSent{0};
    std::atomic<uint64_t> m_bytesSent{0};
    std::atomic<float> m_measuredRate{0.0f};
    uint32_t m_packetId = 0;

    SOCKET m_socket = INVALID_SOCKET;
    struct sockaddr_in m_destAddr;
    bool m_wsaInitialized = false;
};
