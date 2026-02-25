#pragma once

#include "natnet/MocapFrame.h"
#include <NatNetTypes.h>
#include <NatNetCAPI.h>
#include <NatNetClient.h>
#include <string>
#include <map>
#include <atomic>
#include <chrono>
#include <functional>

struct NatNetConfig {
    std::string serverAddress = "127.0.0.1";
    std::string localAddress = "127.0.0.1";
    int connectionType = 0; // 0 = Multicast, 1 = Unicast
};

class NatNetReceiver {
public:
    explicit NatNetReceiver(FrameBuffer& frameBuffer);
    ~NatNetReceiver();

    bool connect(const NatNetConfig& config);
    void disconnect();
    bool isConnected() const { return m_connected.load(); }

    void refreshDataDescriptions();

    uint64_t framesReceived() const { return m_framesReceived.load(); }
    float currentFps() const { return m_currentFps.load(); }
    const std::map<int32_t, std::string>& rigidBodyNames() const { return m_rigidBodyNames; }
    const NatNetConfig& config() const { return m_config; }

    // Callback for coordinate transforms (set by Application)
    using TransformFunc = std::function<void(MocapFrame&)>;
    void setTransformCallback(TransformFunc func) { m_transformFunc = func; }

private:
    static void NATNET_CALLCONV dataCallback(sFrameOfMocapData* pFrameData, void* pUserData);
    void processFrame(sFrameOfMocapData* pFrameData);

    NatNetClient* m_client = nullptr;
    FrameBuffer& m_frameBuffer;
    NatNetConfig m_config;
    std::atomic<bool> m_connected{false};

    std::map<int32_t, std::string> m_rigidBodyNames;
    TransformFunc m_transformFunc;

    std::atomic<uint64_t> m_framesReceived{0};
    std::atomic<float> m_currentFps{0.0f};
    std::chrono::steady_clock::time_point m_lastFpsCalc;
    uint64_t m_fpsCounter = 0;
};
