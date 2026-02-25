#include "gui/PanelSimulator.h"
#include "app/Application.h"
#include <imgui.h>

namespace PanelSimulator {

void render(Application& app) {
    auto& simCfg = app.config().simulator;
    bool running = app.simulator().isRunning();
    bool natnetConnected = app.natnetReceiver().isConnected();

    // Warning if NatNet is also connected
    if (natnetConnected) {
        ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f),
            "NatNet is connected -- simulator will");
        ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f),
            "overwrite live data in the frame buffer.");
        ImGui::Separator();
    }

    // --- Configuration (disabled while running) ---
    ImGui::BeginDisabled(running);

    // Motion pattern
    const char* patternItems[] = { "Circle", "Linear", "Figure-8", "Random Walk", "Stationary" };
    int patIdx = static_cast<int>(simCfg.motionPattern);
    ImGui::Text("Motion Pattern");
    ImGui::SetNextItemWidth(-1);
    if (ImGui::Combo("##motionPattern", &patIdx, patternItems, IM_ARRAYSIZE(patternItems))) {
        simCfg.motionPattern = static_cast<MotionPattern>(patIdx);
    }

    int numBodies = simCfg.numRigidBodies;
    ImGui::Text("Rigid Bodies");
    ImGui::SetNextItemWidth(-1);
    if (ImGui::SliderInt("##simBodies", &numBodies, 0, 20)) {
        simCfg.numRigidBodies = numBodies;
    }

    int numPoints = simCfg.numSinglePoints;
    ImGui::Text("Single Points");
    ImGui::SetNextItemWidth(-1);
    if (ImGui::SliderInt("##simPoints", &numPoints, 0, 20)) {
        simCfg.numSinglePoints = numPoints;
    }

    float frameRate = simCfg.frameRateHz;
    ImGui::Text("Frame Rate (Hz)");
    ImGui::SetNextItemWidth(-1);
    if (ImGui::InputFloat("##simRate", &frameRate, 1.0f, 10.0f, "%.0f")) {
        if (frameRate >= 1.0f && frameRate <= 1000.0f)
            simCfg.frameRateHz = frameRate;
    }

    float radius = simCfg.circleRadiusM;
    ImGui::Text("Radius / Range (m)");
    ImGui::SetNextItemWidth(-1);
    if (ImGui::SliderFloat("##simRadius", &radius, 0.1f, 10.0f, "%.2f")) {
        simCfg.circleRadiusM = radius;
    }

    float speed = simCfg.circleSpeedRPM;
    ImGui::Text("Speed (RPM)");
    ImGui::SetNextItemWidth(-1);
    if (ImGui::SliderFloat("##simSpeed", &speed, 0.1f, 60.0f, "%.1f")) {
        simCfg.circleSpeedRPM = speed;
    }

    float height = simCfg.circleHeightM;
    ImGui::Text("Height (m)");
    ImGui::SetNextItemWidth(-1);
    if (ImGui::SliderFloat("##simHeight", &height, 0.0f, 5.0f, "%.2f")) {
        simCfg.circleHeightM = height;
    }

    ImGui::Checkbox("Generate Markers", &simCfg.generateMarkers);

    if (simCfg.generateMarkers) {
        int mPerBody = simCfg.markersPerBody;
        ImGui::Text("Markers per Body");
        ImGui::SetNextItemWidth(-1);
        if (ImGui::SliderInt("##simMarkers", &mPerBody, 1, 10)) {
            simCfg.markersPerBody = mPerBody;
        }
    }

    // --- Noise & Realism ---
    ImGui::Spacing();
    ImGui::Text("Noise & Realism");
    ImGui::Separator();

    float posNoise = simCfg.positionNoiseM * 1000.0f; // display as mm
    ImGui::Text("Position Jitter (mm)");
    ImGui::SetNextItemWidth(-1);
    if (ImGui::SliderFloat("##posNoise", &posNoise, 0.0f, 50.0f, "%.1f")) {
        simCfg.positionNoiseM = posNoise / 1000.0f;
    }

    float oriNoise = simCfg.orientationNoiseDeg;
    ImGui::Text("Orientation Wobble (deg)");
    ImGui::SetNextItemWidth(-1);
    if (ImGui::SliderFloat("##oriNoise", &oriNoise, 0.0f, 10.0f, "%.1f")) {
        simCfg.orientationNoiseDeg = oriNoise;
    }

    if (simCfg.generateMarkers) {
        float occlProb = simCfg.occlusionProbability * 100.0f; // display as %
        ImGui::Text("Marker Occlusion (%%)");
        ImGui::SetNextItemWidth(-1);
        if (ImGui::SliderFloat("##occlusion", &occlProb, 0.0f, 50.0f, "%.0f%%")) {
            simCfg.occlusionProbability = occlProb / 100.0f;
        }
    }

    ImGui::EndDisabled();

    // --- Start / Stop ---
    ImGui::Spacing();
    ImGui::Separator();

    if (!running) {
        if (ImGui::Button("Start Simulator", ImVec2(-1, 30))) {
            app.startSimulator();
        }
    } else {
        if (ImGui::Button("Stop Simulator", ImVec2(-1, 30))) {
            app.stopSimulator();
        }
    }

    // --- Status ---
    if (running) {
        ImGui::Separator();
        ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.2f, 1.0f), "Simulating");
        ImGui::Text("Frames Generated: %llu", app.simulator().framesGenerated());
        ImGui::Text("Generation Rate: %.1f Hz", app.simulator().currentFps());
    }

}

} // namespace PanelSimulator
