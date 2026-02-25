#pragma once

#include "rttrpm/ByteBuffer.h"
#include "natnet/MocapFrame.h"
#include <vector>
#include <cstdint>

// RTTrP header constants
constexpr uint16_t RTTRP_INT_SIG_BE   = 0x4154;
constexpr uint16_t RTTRP_FLT_SIG_BE   = 0x3443; // RTTrPM float signature — bytes "4C" on wire
constexpr uint16_t RTTRP_VERSION       = 0x0002;
constexpr uint8_t  RTTRP_FORMAT_RAW    = 0x00;

// Module type IDs
constexpr uint8_t MOD_TRACKABLE       = 0x01;
constexpr uint8_t MOD_TRACKABLE_TS    = 0x51;
constexpr uint8_t MOD_CENTROID_POS    = 0x02;
constexpr uint8_t MOD_QUAT_ORI        = 0x03;
constexpr uint8_t MOD_EULER_ORI       = 0x04;
constexpr uint8_t MOD_TRACKED_POINT   = 0x06;
constexpr uint8_t MOD_CENTROID_AV     = 0x20;
constexpr uint8_t MOD_TRACKED_PT_AV   = 0x21;
constexpr uint8_t MOD_ZONE_COLLISION  = 0x22;

// Sub-module sizes — INCLUSIVE: type(1) + size(2) + content (matches BlackTrax wire format)
constexpr uint16_t SIZE_CENTROID_POS  = 29;  // 1 + 2 + latency(2) + xyz(24)
constexpr uint16_t SIZE_QUAT_ORI      = 37;  // 1 + 2 + latency(2) + qxyzw(32)
constexpr uint16_t SIZE_EULER_ORI     = 31;  // 1 + 2 + latency(2) + order(2) + xyz(24)
constexpr uint16_t SIZE_TRACKED_POINT = 30;  // 1 + 2 + latency(2) + xyz(24) + index(1)
constexpr uint16_t SIZE_CENTROID_AV   = 51;  // 1 + 2 + xyz(24) + accel(12) + vel(12)
constexpr uint16_t SIZE_TRACKED_PT_AV = 52;  // 1 + 2 + xyz(24) + accel(12) + vel(12) + index(1)

struct RTTrPMBuildConfig {
    bool sendCentroid = true;
    bool sendOrientation = true;
    bool sendTrackedPoints = true;
    bool sendAccelVelocity = false;
};

class RTTrPMPacketBuilder {
public:
    // Build a complete RTTrPM packet from a MocapFrame
    std::vector<uint8_t> buildPacket(
        const MocapFrame& frame,
        uint32_t packetId,
        uint32_t context,
        const RTTrPMBuildConfig& config
    );

private:
    void writeCentroidPosition(ByteBuffer& buf, const Vec3d& pos, uint16_t latencyMs);
    void writeEulerOrientation(ByteBuffer& buf, const Quat& q, uint16_t latencyMs);
    void writeTrackedPointPosition(ByteBuffer& buf, const TrackedMarkerData& marker, uint16_t latencyMs);
    void writeCentroidAccelVelocity(ByteBuffer& buf, const Vec3d& pos, const Vec3f& accel, const Vec3f& vel);
    void writeTrackedPointAccelVelocity(ByteBuffer& buf, const TrackedMarkerData& marker, const Vec3f& accel, const Vec3f& vel);

    std::vector<uint8_t> buildTrackableModule(
        const RigidBodyData& rb,
        uint32_t timestamp,
        uint16_t latencyMs,
        const RTTrPMBuildConfig& config
    );

    std::vector<uint8_t> buildMarkerTrackableModule(
        const LabeledMarkerData& marker,
        uint32_t timestamp,
        uint16_t latencyMs
    );
};
