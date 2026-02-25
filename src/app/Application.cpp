#include "app/Application.h"
#include <spdlog/spdlog.h>

Application::Application()
    : m_natnetReceiver(m_frameBuffer)
    , m_rttrpmSender(m_frameBuffer, m_coordTransform)
    , m_simulator(m_frameBuffer)
{
}

Application::~Application() {
    shutdown();
}

bool Application::initialize() {
    m_config.load();

    // Apply saved transform config
    m_coordTransform.setConfig(m_config.transform);

    // Coordinate transform is applied only in RTTrPMSender output,
    // not on the shared FrameBuffer, so the 3D view shows untransformed data.

    spdlog::info("hack-trax initialized");
    return true;
}

void Application::shutdown() {
    stopStreaming();
    stopSimulator();
    disconnectFromMotive();
    saveConfig();
    spdlog::info("hack-trax shutdown complete");
}

void Application::update() {
    // Periodic tasks could go here (e.g., re-query data descriptions)
}

bool Application::connectToMotive() {
    return m_natnetReceiver.connect(m_config.natnet);
}

void Application::disconnectFromMotive() {
    m_natnetReceiver.disconnect();
}

bool Application::startStreaming() {
    return m_rttrpmSender.start(m_config.rttrpm);
}

void Application::stopStreaming() {
    m_rttrpmSender.stop();
}

bool Application::startSimulator() {
    return m_simulator.start(m_config.simulator);
}

void Application::stopSimulator() {
    m_simulator.stop();
}

void Application::saveConfig() {
    m_config.transform = m_coordTransform.config();
    m_config.save();
}
