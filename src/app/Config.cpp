#include "app/Config.h"
#include <nlohmann/json.hpp>
#include <fstream>
#include <spdlog/spdlog.h>

using json = nlohmann::json;

bool Config::load(const std::string& filepath) {
    try {
        std::ifstream file(filepath);
        if (!file.is_open()) {
            spdlog::info("No config file found at {}, using defaults", filepath);
            return false;
        }

        json j = json::parse(file);

        // NatNet config
        if (j.contains("natnet")) {
            auto& n = j["natnet"];
            if (n.contains("serverAddress")) natnet.serverAddress = n["serverAddress"];
            if (n.contains("localAddress"))  natnet.localAddress = n["localAddress"];
            if (n.contains("connectionType")) natnet.connectionType = n["connectionType"];
        }

        // RTTrPM config
        if (j.contains("rttrpm")) {
            auto& r = j["rttrpm"];
            if (r.contains("destinationAddress")) rttrpm.destinationAddress = r["destinationAddress"];
            else if (r.contains("multicastAddress")) rttrpm.destinationAddress = r["multicastAddress"];
            if (r.contains("port"))            rttrpm.port = r["port"];
            if (r.contains("sendRateHz"))      rttrpm.sendRateHz = r["sendRateHz"];
            if (r.contains("context"))         rttrpm.context = r["context"];
            if (r.contains("sendCentroid"))    rttrpm.buildConfig.sendCentroid = r["sendCentroid"];
            if (r.contains("sendOrientation")) rttrpm.buildConfig.sendOrientation = r["sendOrientation"];
            if (r.contains("sendTrackedPoints")) rttrpm.buildConfig.sendTrackedPoints = r["sendTrackedPoints"];
            if (r.contains("sendAccelVelocity")) rttrpm.buildConfig.sendAccelVelocity = r["sendAccelVelocity"];
        }

        // Transform config
        if (j.contains("transform")) {
            auto& t = j["transform"];
            if (t.contains("coordSystem"))     transform.system = static_cast<CoordSystem>(t["coordSystem"].get<int>());
            if (t.contains("scaleMultiplier")) transform.scaleMultiplier = t["scaleMultiplier"];
            if (t.contains("offsetX"))         transform.offset.x = t["offsetX"];
            if (t.contains("offsetY"))         transform.offset.y = t["offsetY"];
            if (t.contains("offsetZ"))         transform.offset.z = t["offsetZ"];
        }

        // Simulator config
        if (j.contains("simulator")) {
            auto& s = j["simulator"];
            if (s.contains("numRigidBodies"))  simulator.numRigidBodies = s["numRigidBodies"];
            if (s.contains("numSinglePoints")) simulator.numSinglePoints = s["numSinglePoints"];
            if (s.contains("frameRateHz"))     simulator.frameRateHz = s["frameRateHz"];
            if (s.contains("circleRadiusM"))   simulator.circleRadiusM = s["circleRadiusM"];
            if (s.contains("circleSpeedRPM"))  simulator.circleSpeedRPM = s["circleSpeedRPM"];
            if (s.contains("circleHeightM"))   simulator.circleHeightM = s["circleHeightM"];
            if (s.contains("generateMarkers")) simulator.generateMarkers = s["generateMarkers"];
            if (s.contains("markersPerBody"))  simulator.markersPerBody = s["markersPerBody"];
            if (s.contains("motionPattern"))   simulator.motionPattern = static_cast<MotionPattern>(s["motionPattern"].get<int>());
            if (s.contains("positionNoiseM"))  simulator.positionNoiseM = s["positionNoiseM"];
            if (s.contains("orientationNoiseDeg")) simulator.orientationNoiseDeg = s["orientationNoiseDeg"];
            if (s.contains("occlusionProbability")) simulator.occlusionProbability = s["occlusionProbability"];
        }

        spdlog::info("Configuration loaded from {}", filepath);
        return true;
    }
    catch (const std::exception& e) {
        spdlog::error("Failed to load config: {}", e.what());
        return false;
    }
}

bool Config::save(const std::string& filepath) {
    try {
        json j;

        j["natnet"] = {
            {"serverAddress", natnet.serverAddress},
            {"localAddress", natnet.localAddress},
            {"connectionType", natnet.connectionType}
        };

        j["rttrpm"] = {
            {"destinationAddress", rttrpm.destinationAddress},
            {"port", rttrpm.port},
            {"sendRateHz", rttrpm.sendRateHz},
            {"context", rttrpm.context},
            {"sendCentroid", rttrpm.buildConfig.sendCentroid},
            {"sendOrientation", rttrpm.buildConfig.sendOrientation},
            {"sendTrackedPoints", rttrpm.buildConfig.sendTrackedPoints},
            {"sendAccelVelocity", rttrpm.buildConfig.sendAccelVelocity}
        };

        j["transform"] = {
            {"coordSystem", static_cast<int>(transform.system)},
            {"scaleMultiplier", transform.scaleMultiplier},
            {"offsetX", transform.offset.x},
            {"offsetY", transform.offset.y},
            {"offsetZ", transform.offset.z}
        };

        j["simulator"] = {
            {"numRigidBodies", simulator.numRigidBodies},
            {"numSinglePoints", simulator.numSinglePoints},
            {"frameRateHz", simulator.frameRateHz},
            {"circleRadiusM", simulator.circleRadiusM},
            {"circleSpeedRPM", simulator.circleSpeedRPM},
            {"circleHeightM", simulator.circleHeightM},
            {"generateMarkers", simulator.generateMarkers},
            {"markersPerBody", simulator.markersPerBody},
            {"motionPattern", static_cast<int>(simulator.motionPattern)},
            {"positionNoiseM", simulator.positionNoiseM},
            {"orientationNoiseDeg", simulator.orientationNoiseDeg},
            {"occlusionProbability", simulator.occlusionProbability}
        };

        std::ofstream file(filepath);
        file << j.dump(2);

        spdlog::info("Configuration saved to {}", filepath);
        return true;
    }
    catch (const std::exception& e) {
        spdlog::error("Failed to save config: {}", e.what());
        return false;
    }
}
