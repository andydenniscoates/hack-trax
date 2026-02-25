#include "rttrpm/RTTrPMPacket.h"
#include <algorithm>
#include <cmath>

std::vector<uint8_t> RTTrPMPacketBuilder::buildPacket(
    const MocapFrame& frame,
    uint32_t packetId,
    uint32_t context,
    const RTTrPMBuildConfig& config)
{
    ByteBuffer buf;

    // Count non-occluded labeled markers
    size_t markerCount = 0;
    for (const auto& marker : frame.labeledMarkers) {
        if (!marker.occluded) markerCount++;
    }

    uint8_t moduleCount = static_cast<uint8_t>(
        std::min(frame.rigidBodies.size() + markerCount, size_t(255)));

    // --- RTTrP Header (18 bytes) ---
    buf.writeUInt16(RTTRP_INT_SIG_BE);   // Integer signature (big-endian)
    buf.writeUInt16(RTTRP_FLT_SIG_BE);   // Float signature (RTTrPM, big-endian)
    buf.writeUInt16(RTTRP_VERSION);       // Version 2
    buf.writeUInt32(packetId);            // Packet sequence ID
    buf.writeUInt8(RTTRP_FORMAT_RAW);     // Raw format
    size_t sizeOffset = buf.size();
    buf.writeUInt16(0);                   // Total size placeholder
    buf.writeUInt32(context);             // Context field
    buf.writeUInt8(moduleCount);          // Module count

    uint16_t latencyMs = static_cast<uint16_t>(
        std::min(static_cast<float>(0xFFFF), std::max(0.0f, frame.latencyMs)));

    // --- Rigid Body Trackable Modules ---
    for (const auto& rb : frame.rigidBodies) {
        auto moduleBytes = buildTrackableModule(rb, frame.frameNumber, latencyMs, config);
        buf.writeBytes(moduleBytes);
    }

    // --- Labeled Marker Trackable Modules ---
    for (const auto& marker : frame.labeledMarkers) {
        if (marker.occluded) continue;
        auto moduleBytes = buildMarkerTrackableModule(marker, frame.frameNumber, latencyMs);
        buf.writeBytes(moduleBytes);
    }

    // Patch packet size (total including header per RTTrPM spec)
    buf.patchUInt16(sizeOffset, static_cast<uint16_t>(buf.size()));

    return std::vector<uint8_t>(buf.data().begin(), buf.data().end());
}

std::vector<uint8_t> RTTrPMPacketBuilder::buildTrackableModule(
    const RigidBodyData& rb,
    uint32_t timestamp,
    uint16_t latencyMs,
    const RTTrPMBuildConfig& config)
{
    ByteBuffer buf;

    // Type: Trackable with Timestamp (0x51) — matches BlackTrax format
    buf.writeUInt8(MOD_TRACKABLE_TS);

    // Size placeholder (will be patched)
    size_t sizeOffset = buf.size();
    buf.writeUInt16(0);

    // Name
    uint8_t nameLen = static_cast<uint8_t>(std::min(rb.name.size(), size_t(255)));
    buf.writeUInt8(nameLen);
    buf.writeString(rb.name.substr(0, nameLen));

    // Timestamp (frame ID)
    buf.writeUInt32(timestamp);

    // Count sub-modules
    uint8_t subModCount = 0;
    if (config.sendCentroid) subModCount++;
    if (config.sendOrientation) subModCount++;
    if (config.sendTrackedPoints) subModCount += static_cast<uint8_t>(rb.markers.size());
    if (config.sendAccelVelocity && rb.hasVelocity) subModCount++;
    buf.writeUInt8(subModCount);

    // --- Sub-modules ---

    if (config.sendCentroid) {
        writeCentroidPosition(buf, rb.position, latencyMs);
    }

    if (config.sendOrientation) {
        writeEulerOrientation(buf, rb.orientation, latencyMs);
    }

    if (config.sendTrackedPoints) {
        for (const auto& marker : rb.markers) {
            writeTrackedPointPosition(buf, marker, latencyMs);
        }
    }

    if (config.sendAccelVelocity && rb.hasVelocity) {
        writeCentroidAccelVelocity(buf, rb.position, rb.acceleration, rb.velocity);
    }

    // Patch module size — INCLUSIVE (total module bytes including type+size)
    buf.patchUInt16(sizeOffset, static_cast<uint16_t>(buf.size()));

    return std::vector<uint8_t>(buf.data().begin(), buf.data().end());
}

void RTTrPMPacketBuilder::writeCentroidPosition(
    ByteBuffer& buf, const Vec3d& pos, uint16_t latencyMs)
{
    buf.writeUInt8(MOD_CENTROID_POS);     // Type
    buf.writeUInt16(SIZE_CENTROID_POS);   // Size = 26
    buf.writeUInt16(latencyMs);           // Latency (ms)
    buf.writeDouble(pos.x);
    buf.writeDouble(pos.y);
    buf.writeDouble(pos.z);
}

void RTTrPMPacketBuilder::writeEulerOrientation(
    ByteBuffer& buf, const Quat& q, uint16_t latencyMs)
{
    // Convert quaternion to Euler XYZ (order 0x0123 per BlackTrax)
    // Returns angles in radians
    double sinr_cosp = 2.0 * (q.qw * q.qx + q.qy * q.qz);
    double cosr_cosp = 1.0 - 2.0 * (q.qx * q.qx + q.qy * q.qy);
    double roll  = std::atan2(sinr_cosp, cosr_cosp);  // R1 = X rotation

    double sinp = 2.0 * (q.qw * q.qy - q.qz * q.qx);
    double pitch;
    if (std::abs(sinp) >= 1.0)
        pitch = std::copysign(3.14159265358979323846 / 2.0, sinp); // clamp at ±90°
    else
        pitch = std::asin(sinp);                       // R2 = Y rotation

    double siny_cosp = 2.0 * (q.qw * q.qz + q.qx * q.qy);
    double cosy_cosp = 1.0 - 2.0 * (q.qy * q.qy + q.qz * q.qz);
    double yaw   = std::atan2(siny_cosp, cosy_cosp);  // R3 = Z rotation

    buf.writeUInt8(MOD_EULER_ORI);        // Type = 0x04
    buf.writeUInt16(SIZE_EULER_ORI);      // Size = 31 (inclusive)
    buf.writeUInt16(latencyMs);           // Latency (ms)
    buf.writeUInt16(0x0123);              // Order: X1, Y1, Z1
    buf.writeDouble(roll);                // R1
    buf.writeDouble(pitch);               // R2
    buf.writeDouble(yaw);                 // R3
}

void RTTrPMPacketBuilder::writeTrackedPointPosition(
    ByteBuffer& buf, const TrackedMarkerData& marker, uint16_t latencyMs)
{
    buf.writeUInt8(MOD_TRACKED_POINT);    // Type
    buf.writeUInt16(SIZE_TRACKED_POINT);  // Size = 30 (inclusive)
    buf.writeUInt16(latencyMs);           // Latency (ms)
    buf.writeDouble(marker.position.x);
    buf.writeDouble(marker.position.y);
    buf.writeDouble(marker.position.z);
    buf.writeUInt8(marker.index);          // Point index (0-based per BlackTrax capture)
}

void RTTrPMPacketBuilder::writeCentroidAccelVelocity(
    ByteBuffer& buf, const Vec3d& pos, const Vec3f& accel, const Vec3f& vel)
{
    buf.writeUInt8(MOD_CENTROID_AV);      // Type
    buf.writeUInt16(SIZE_CENTROID_AV);    // Size = 48
    buf.writeDouble(pos.x);
    buf.writeDouble(pos.y);
    buf.writeDouble(pos.z);
    buf.writeFloat(accel.x);
    buf.writeFloat(accel.y);
    buf.writeFloat(accel.z);
    buf.writeFloat(vel.x);
    buf.writeFloat(vel.y);
    buf.writeFloat(vel.z);
}

void RTTrPMPacketBuilder::writeTrackedPointAccelVelocity(
    ByteBuffer& buf, const TrackedMarkerData& marker, const Vec3f& accel, const Vec3f& vel)
{
    buf.writeUInt8(MOD_TRACKED_PT_AV);    // Type
    buf.writeUInt16(SIZE_TRACKED_PT_AV);  // Size = 49
    buf.writeDouble(marker.position.x);
    buf.writeDouble(marker.position.y);
    buf.writeDouble(marker.position.z);
    buf.writeFloat(accel.x);
    buf.writeFloat(accel.y);
    buf.writeFloat(accel.z);
    buf.writeFloat(vel.x);
    buf.writeFloat(vel.y);
    buf.writeFloat(vel.z);
    buf.writeUInt8(marker.index);
}

std::vector<uint8_t> RTTrPMPacketBuilder::buildMarkerTrackableModule(
    const LabeledMarkerData& marker,
    uint32_t timestamp,
    uint16_t latencyMs)
{
    ByteBuffer buf;

    // Type: Trackable with Timestamp (0x51) — matches BlackTrax format
    buf.writeUInt8(MOD_TRACKABLE_TS);

    // Size placeholder (will be patched)
    size_t sizeOffset = buf.size();
    buf.writeUInt16(0);

    // Name: use marker ID as the trackable name
    std::string name = std::to_string(marker.id);
    uint8_t nameLen = static_cast<uint8_t>(std::min(name.size(), size_t(255)));
    buf.writeUInt8(nameLen);
    buf.writeString(name.substr(0, nameLen));

    // Timestamp (frame ID)
    buf.writeUInt32(timestamp);

    // Sub-module count: just centroid position
    buf.writeUInt8(1);

    // Centroid Position sub-module
    writeCentroidPosition(buf, marker.position, latencyMs);

    // Patch module size — INCLUSIVE (total module bytes including type+size)
    buf.patchUInt16(sizeOffset, static_cast<uint16_t>(buf.size()));

    return std::vector<uint8_t>(buf.data().begin(), buf.data().end());
}
