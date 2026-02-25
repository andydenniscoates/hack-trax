#include "transform/CoordinateTransform.h"

Vec3d CoordinateTransform::transformPosition(const Vec3d& pos) const {
    Vec3d result = pos;

    // Apply coordinate system conversion
    switch (m_config.system) {
    case CoordSystem::ZUp:
        // Y-up to Z-up: X stays, old Y becomes Z, old Z becomes -Y
        result = {pos.x, -pos.z, pos.y};
        break;
    case CoordSystem::Disguise:
        // d3 is Z-up: swap Y and Z so Motive height (Y) becomes d3 height (Z)
        result = {pos.x, pos.z, pos.y};
        break;
    case CoordSystem::MotiveDefault:
    default:
        break;
    }

    // Apply scale
    result.x *= m_config.scaleMultiplier;
    result.y *= m_config.scaleMultiplier;
    result.z *= m_config.scaleMultiplier;

    // Apply offset
    result.x += m_config.offset.x;
    result.y += m_config.offset.y;
    result.z += m_config.offset.z;

    return result;
}

Quat CoordinateTransform::transformOrientation(const Quat& q) const {
    switch (m_config.system) {
    case CoordSystem::ZUp: {
        // Y-up to Z-up quaternion rotation: apply same axis swap
        return {q.qx, -q.qz, q.qy, q.qw};
    }
    case CoordSystem::Disguise: {
        // Swap Y and Z components to match position Y/Z swap
        return {q.qx, q.qz, q.qy, q.qw};
    }
    case CoordSystem::MotiveDefault:
    default:
        return q;
    }
}

void CoordinateTransform::transformFrame(MocapFrame& frame) const {
    for (auto& rb : frame.rigidBodies) {
        rb.position = transformPosition(rb.position);
        rb.orientation = transformOrientation(rb.orientation);

        for (auto& marker : rb.markers) {
            marker.position = transformPosition(marker.position);
        }
    }

    for (auto& lm : frame.labeledMarkers) {
        lm.position = transformPosition(lm.position);
    }
}
