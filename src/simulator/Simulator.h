#pragma once

#include "natnet/MocapFrame.h"
#include <thread>
#include <atomic>
#include <functional>
#include <random>

enum class MotionPattern {
    Circle = 0,
    Linear,
    Figure8,
    RandomWalk,
    Stationary,
    COUNT
};

struct SimulatorConfig {
    int numRigidBodies = 3;
    int numSinglePoints = 0;
    float frameRateHz = 120.0f;
    float circleRadiusM = 1.0f;
    float circleSpeedRPM = 10.0f;
    float circleHeightM = 1.0f;
    bool generateMarkers = true;
    int markersPerBody = 3;
    MotionPattern motionPattern = MotionPattern::Circle;
    float positionNoiseM = 0.0f;
    float orientationNoiseDeg = 0.0f;
    float occlusionProbability = 0.0f;
};

class Simulator {
public:
    explicit Simulator(FrameBuffer& frameBuffer);
    ~Simulator();

    bool start(const SimulatorConfig& config);
    void stop();
    bool isRunning() const { return m_running.load(); }

    uint64_t framesGenerated() const { return m_framesGenerated.load(); }
    float currentFps() const { return m_currentFps.load(); }
    const SimulatorConfig& config() const { return m_config; }

    using TransformFunc = std::function<void(MocapFrame&)>;
    void setTransformCallback(TransformFunc func) { m_transformFunc = std::move(func); }

private:
    void generateLoop();
    MocapFrame generateFrame(uint32_t frameNumber, double elapsedSec);

    Vec3d computePosition(int bodyIndex, double elapsedSec, double phaseOffset);
    Vec3d computeVelocityDir(int bodyIndex, double elapsedSec, double phaseOffset);

    FrameBuffer& m_frameBuffer;
    SimulatorConfig m_config;
    TransformFunc m_transformFunc;

    std::thread m_thread;
    std::atomic<bool> m_running{false};
    std::atomic<uint64_t> m_framesGenerated{0};
    std::atomic<float> m_currentFps{0.0f};

    // Random walk state (persists across frames)
    std::vector<Vec3d> m_walkPositions;

    // RNG
    std::mt19937 m_rng;
    std::normal_distribution<double> m_gaussDist{0.0, 1.0};
    std::uniform_real_distribution<double> m_uniformDist{0.0, 1.0};
};
