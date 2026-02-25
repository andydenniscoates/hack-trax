#pragma once

#include <string>
#include <vector>
#include <cstdint>
#include <mutex>

struct Vec3d {
    double x = 0.0, y = 0.0, z = 0.0;
};

struct Vec3f {
    float x = 0.0f, y = 0.0f, z = 0.0f;
};

struct Quat {
    double qx = 0.0, qy = 0.0, qz = 0.0, qw = 1.0;
};

struct TrackedMarkerData {
    Vec3d position;
    uint8_t index = 0;
};

struct LabeledMarkerData {
    int32_t id = 0;         // Active marker ID or PointCloud-assigned ID
    Vec3d position;
    float size = 0.0f;
    float residual = 0.0f;
    bool occluded = false;
    bool active = false;     // true if this is an active (LED) marker
    bool trackingValid = true;
};

struct RigidBodyData {
    int32_t id = 0;
    std::string name;
    Vec3d position;
    Quat orientation;
    std::vector<TrackedMarkerData> markers;
    float meanError = 0.0f;
    bool trackingValid = false;
    Vec3f velocity;
    Vec3f acceleration;
    bool hasVelocity = false;
};

struct MocapFrame {
    uint32_t frameNumber = 0;
    double timestamp = 0.0;
    float latencyMs = 0.0f;
    std::vector<RigidBodyData> rigidBodies;
    std::vector<LabeledMarkerData> labeledMarkers;
};

// Thread-safe frame buffer — stores only the latest frame
class FrameBuffer {
public:
    void store(const MocapFrame& frame);
    MocapFrame load() const;
    bool hasNewData() const;
    void markConsumed();

private:
    mutable std::mutex m_mutex;
    MocapFrame m_frame;
    bool m_newData = false;
};
