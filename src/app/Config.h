#pragma once

#include "natnet/NatNetReceiver.h"
#include "rttrpm/RTTrPMSender.h"
#include "transform/CoordinateTransform.h"
#include "simulator/Simulator.h"
#include <string>

class Config {
public:
    bool load(const std::string& filepath = "hack-trax-config.json");
    bool save(const std::string& filepath = "hack-trax-config.json");

    NatNetConfig natnet;
    RTTrPMConfig rttrpm;
    TransformConfig transform;
    SimulatorConfig simulator;
};
