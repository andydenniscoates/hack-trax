#pragma once

#include "natnet/NatNetReceiver.h"
#include "natnet/MocapFrame.h"
#include "rttrpm/RTTrPMSender.h"
#include "transform/CoordinateTransform.h"
#include "simulator/Simulator.h"
#include "app/Config.h"

class Application {
public:
    Application();
    ~Application();

    bool initialize();
    void shutdown();
    void update();

    // Accessors for GUI
    NatNetReceiver& natnetReceiver() { return m_natnetReceiver; }
    RTTrPMSender& rttrpmSender() { return m_rttrpmSender; }
    CoordinateTransform& coordTransform() { return m_coordTransform; }
    FrameBuffer& frameBuffer() { return m_frameBuffer; }
    Simulator& simulator() { return m_simulator; }
    Config& config() { return m_config; }

    // Actions triggered by GUI
    bool connectToMotive();
    void disconnectFromMotive();
    bool startStreaming();
    void stopStreaming();
    bool startSimulator();
    void stopSimulator();
    void saveConfig();

private:
    FrameBuffer m_frameBuffer;
    NatNetReceiver m_natnetReceiver;
    RTTrPMSender m_rttrpmSender;
    Simulator m_simulator;
    CoordinateTransform m_coordTransform;
    Config m_config;
};
