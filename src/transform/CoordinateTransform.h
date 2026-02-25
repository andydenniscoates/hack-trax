#pragma once

#include "natnet/MocapFrame.h"

enum class CoordSystem {
    MotiveDefault,  // Right-handed, Y-up (no transform)
    ZUp,            // Right-handed, Z-up (swap Y and Z)
    Disguise        // disguise d3: swap Y and Z (d3 interprets Y as Z, Z as Y)
};

struct TransformConfig {
    CoordSystem system = CoordSystem::MotiveDefault;
    double scaleMultiplier = 1.0;
    Vec3d offset = {0.0, 0.0, 0.0};
};

class CoordinateTransform {
public:
    void setConfig(const TransformConfig& config) { m_config = config; }
    const TransformConfig& config() const { return m_config; }

    Vec3d transformPosition(const Vec3d& pos) const;
    Quat transformOrientation(const Quat& q) const;
    void transformFrame(MocapFrame& frame) const;

private:
    TransformConfig m_config;
};
