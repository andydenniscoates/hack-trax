#include "simulator/Simulator.h"
#include <spdlog/spdlog.h>
#include <cmath>
#include <chrono>

static constexpr double kTwoPi = 6.283185307179586;
static constexpr double kDegToRad = 3.14159265358979323846 / 180.0;

Simulator::Simulator(FrameBuffer& frameBuffer)
    : m_frameBuffer(frameBuffer)
    , m_rng(std::random_device{}())
{
}

Simulator::~Simulator() {
    stop();
}

bool Simulator::start(const SimulatorConfig& config) {
    if (m_running.load()) {
        spdlog::warn("Simulator already running");
        return false;
    }

    m_config = config;
    m_framesGenerated.store(0);
    m_currentFps.store(0.0f);

    // Initialize random walk positions
    int totalBodies = m_config.numRigidBodies + m_config.numSinglePoints;
    m_walkPositions.resize(totalBodies);
    double phaseStep = kTwoPi / std::max(totalBodies, 1);
    for (int i = 0; i < totalBodies; i++) {
        m_walkPositions[i].x = m_config.circleRadiusM * std::cos(phaseStep * i);
        m_walkPositions[i].y = m_config.circleHeightM;
        m_walkPositions[i].z = m_config.circleRadiusM * std::sin(phaseStep * i);
    }

    m_running.store(true);
    m_thread = std::thread(&Simulator::generateLoop, this);

    const char* patternNames[] = { "Circle", "Linear", "Figure-8", "RandomWalk", "Stationary" };
    int patIdx = static_cast<int>(m_config.motionPattern);
    spdlog::info("Simulator started: {} rigid bodies @ {:.0f}Hz, pattern={}, radius={:.2f}m",
                 m_config.numRigidBodies, m_config.frameRateHz,
                 patternNames[patIdx], m_config.circleRadiusM);
    return true;
}

void Simulator::stop() {
    if (!m_running.load()) return;
    m_running.store(false);
    if (m_thread.joinable()) {
        m_thread.join();
    }
    spdlog::info("Simulator stopped. Total frames generated: {}", m_framesGenerated.load());
}

void Simulator::generateLoop() {
    using clock = std::chrono::steady_clock;

    auto interval = std::chrono::microseconds(
        static_cast<int64_t>(1'000'000.0 / m_config.frameRateHz));
    auto nextFrame = clock::now();
    auto startTime = clock::now();

    auto rateStart = clock::now();
    uint64_t rateCounter = 0;
    uint32_t frameNumber = 0;

    while (m_running.load()) {
        nextFrame += interval;

        double elapsedSec = std::chrono::duration<double>(clock::now() - startTime).count();

        MocapFrame frame = generateFrame(frameNumber++, elapsedSec);

        if (m_transformFunc) {
            m_transformFunc(frame);
        }

        m_frameBuffer.store(frame);
        m_framesGenerated.fetch_add(1);

        rateCounter++;
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(clock::now() - rateStart);
        if (elapsed.count() >= 1000) {
            m_currentFps.store(static_cast<float>(rateCounter) * 1000.0f / elapsed.count());
            rateCounter = 0;
            rateStart = clock::now();
        }

        std::this_thread::sleep_until(nextFrame);
    }
}

Vec3d Simulator::computePosition(int bodyIndex, double elapsedSec, double phaseOffset) {
    double radius = m_config.circleRadiusM;
    double height = m_config.circleHeightM;
    double angularSpeed = m_config.circleSpeedRPM * kTwoPi / 60.0;
    double t = angularSpeed * elapsedSec + phaseOffset;

    Vec3d pos;
    switch (m_config.motionPattern) {
    case MotionPattern::Circle:
        pos.x = radius * std::cos(t);
        pos.y = height;
        pos.z = radius * std::sin(t);
        break;

    case MotionPattern::Linear: {
        // Back-and-forth along X axis using triangle wave
        double period = (angularSpeed > 0.001) ? kTwoPi / angularSpeed : 10.0;
        double phase = std::fmod(elapsedSec + phaseOffset / (angularSpeed > 0.001 ? angularSpeed : 1.0), period) / period;
        double tri = 4.0 * std::abs(phase - 0.5) - 1.0; // -1 to 1
        pos.x = radius * tri;
        pos.y = height;
        pos.z = radius * 0.3 * (bodyIndex - m_config.numRigidBodies / 2.0);
        break;
    }

    case MotionPattern::Figure8:
        // Lissajous: x = sin(t), z = sin(2t) — figure-8
        pos.x = radius * std::sin(t);
        pos.y = height;
        pos.z = radius * std::sin(2.0 * t) * 0.5;
        break;

    case MotionPattern::RandomWalk: {
        // Brownian motion with soft boundary
        double step = 0.002 * radius;
        auto& wp = m_walkPositions[bodyIndex];
        wp.x += m_gaussDist(m_rng) * step;
        wp.y = height;
        wp.z += m_gaussDist(m_rng) * step;
        // Push back toward center if too far
        double dist = std::sqrt(wp.x * wp.x + wp.z * wp.z);
        if (dist > radius * 2.0) {
            double scale = radius * 2.0 / dist;
            wp.x *= scale;
            wp.z *= scale;
        }
        pos = wp;
        break;
    }

    case MotionPattern::Stationary:
    default:
        // Fixed positions spread in a line
        pos.x = radius * (bodyIndex - (m_config.numRigidBodies - 1) / 2.0)
                / (m_config.numRigidBodies > 1 ? (m_config.numRigidBodies - 1) : 1);
        pos.y = height;
        pos.z = 0.0;
        break;
    }

    return pos;
}

Vec3d Simulator::computeVelocityDir(int bodyIndex, double elapsedSec, double phaseOffset) {
    double angularSpeed = m_config.circleSpeedRPM * kTwoPi / 60.0;
    double t = angularSpeed * elapsedSec + phaseOffset;

    Vec3d dir;
    switch (m_config.motionPattern) {
    case MotionPattern::Circle:
        dir.x = -std::sin(t);
        dir.y = 0.0;
        dir.z = std::cos(t);
        break;
    case MotionPattern::Figure8:
        dir.x = std::cos(t);
        dir.y = 0.0;
        dir.z = std::cos(2.0 * t);
        break;
    default:
        dir.x = 1.0;
        dir.y = 0.0;
        dir.z = 0.0;
        break;
    }
    return dir;
}

MocapFrame Simulator::generateFrame(uint32_t frameNumber, double elapsedSec) {
    MocapFrame frame;
    frame.frameNumber = frameNumber;
    frame.timestamp = elapsedSec;
    frame.latencyMs = 0.0f;

    double angularSpeed = m_config.circleSpeedRPM * kTwoPi / 60.0;
    int totalBodies = m_config.numRigidBodies + m_config.numSinglePoints;
    double phaseStep = kTwoPi / std::max(totalBodies, 1);

    for (int i = 0; i < m_config.numRigidBodies; i++) {
        RigidBodyData rb;
        rb.id = i + 1;
        rb.name = "Sim_" + std::to_string(rb.id);
        rb.trackingValid = true;
        rb.meanError = 0.001f;

        double phaseOffset = phaseStep * i;
        rb.position = computePosition(i, elapsedSec, phaseOffset);

        // Add position noise
        if (m_config.positionNoiseM > 0.0f) {
            rb.position.x += m_gaussDist(m_rng) * m_config.positionNoiseM;
            rb.position.y += m_gaussDist(m_rng) * m_config.positionNoiseM;
            rb.position.z += m_gaussDist(m_rng) * m_config.positionNoiseM;
        }

        // Orientation: face direction of travel
        Vec3d velDir = computeVelocityDir(i, elapsedSec, phaseOffset);
        double yaw = std::atan2(velDir.x, velDir.z);

        // Add orientation noise
        if (m_config.orientationNoiseDeg > 0.0f) {
            yaw += m_gaussDist(m_rng) * m_config.orientationNoiseDeg * kDegToRad;
        }

        rb.orientation.qx = 0.0;
        rb.orientation.qy = std::sin(yaw / 2.0);
        rb.orientation.qz = 0.0;
        rb.orientation.qw = std::cos(yaw / 2.0);

        // Velocity and acceleration
        rb.hasVelocity = true;
        double radius = m_config.circleRadiusM;
        float tangentialSpeed = static_cast<float>(radius * angularSpeed);
        double angle = angularSpeed * elapsedSec + phaseOffset;
        rb.velocity.x = -tangentialSpeed * static_cast<float>(std::sin(angle));
        rb.velocity.y = 0.0f;
        rb.velocity.z = tangentialSpeed * static_cast<float>(std::cos(angle));

        float accelMag = static_cast<float>(radius * angularSpeed * angularSpeed);
        rb.acceleration.x = -accelMag * static_cast<float>(std::cos(angle));
        rb.acceleration.y = 0.0f;
        rb.acceleration.z = -accelMag * static_cast<float>(std::sin(angle));

        // Tracked markers
        if (m_config.generateMarkers) {
            for (int j = 0; j < m_config.markersPerBody; j++) {
                TrackedMarkerData marker;
                marker.index = static_cast<uint8_t>(j);
                double mAngle = kTwoPi * j / m_config.markersPerBody;
                double mRadius = 0.05;
                marker.position.x = rb.position.x + mRadius * std::cos(mAngle);
                marker.position.y = rb.position.y;
                marker.position.z = rb.position.z + mRadius * std::sin(mAngle);
                rb.markers.push_back(std::move(marker));
            }
        }

        frame.rigidBodies.push_back(std::move(rb));

        // Labeled markers
        if (m_config.generateMarkers) {
            const auto& lastRb = frame.rigidBodies.back();
            for (int j = 0; j < m_config.markersPerBody; j++) {
                LabeledMarkerData lm;
                lm.id = (lastRb.id * 100) + j + 1;
                double mAngle = kTwoPi * j / m_config.markersPerBody;
                double mRadius = 0.05;
                lm.position.x = lastRb.position.x + mRadius * std::cos(mAngle);
                lm.position.y = lastRb.position.y;
                lm.position.z = lastRb.position.z + mRadius * std::sin(mAngle);
                lm.size = 0.01f;
                lm.residual = 0.0f;
                lm.active = true;
                lm.trackingValid = true;

                // Random occlusion
                lm.occluded = (m_config.occlusionProbability > 0.0f)
                    && (m_uniformDist(m_rng) < m_config.occlusionProbability);

                frame.labeledMarkers.push_back(std::move(lm));
            }
        }
    }

    // --- Single tracked points (standalone beacons, same RTTrPM format) ---
    for (int i = 0; i < m_config.numSinglePoints; i++) {
        int bodyIdx = m_config.numRigidBodies + i;
        double phaseOffset = phaseStep * bodyIdx;

        Vec3d pos = computePosition(bodyIdx, elapsedSec, phaseOffset);

        if (m_config.positionNoiseM > 0.0f) {
            pos.x += m_gaussDist(m_rng) * m_config.positionNoiseM;
            pos.y += m_gaussDist(m_rng) * m_config.positionNoiseM;
            pos.z += m_gaussDist(m_rng) * m_config.positionNoiseM;
        }

        RigidBodyData rb;
        rb.id = i + 1;  // beacon IDs start at 1
        rb.name = std::to_string(rb.id);
        rb.position = pos;
        rb.orientation = {0.0, 0.0, 0.0, 1.0}; // identity
        rb.trackingValid = true;
        rb.meanError = 0.001f;

        // Single tracked point sub-module (index 0)
        TrackedMarkerData tm;
        tm.position = pos;
        tm.index = 0;
        rb.markers.push_back(std::move(tm));

        frame.rigidBodies.push_back(std::move(rb));
    }

    return frame;
}
