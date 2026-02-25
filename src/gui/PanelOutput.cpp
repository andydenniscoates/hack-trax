#include "gui/PanelOutput.h"
#include "app/Application.h"
#include <imgui.h>

namespace PanelOutput {

void render(Application& app) {
    auto& rttrpmCfg = app.config().rttrpm;
    auto& transformCfg = app.config().transform;
    bool streaming = app.rttrpmSender().isRunning();

    // --- RTTrPM Network Settings ---
    ImGui::Text("RTTrPM Output");
    ImGui::Separator();

    static char destAddr[64] = {};
    static bool outputInit = false;
    if (!outputInit) {
        strncpy_s(destAddr, rttrpmCfg.destinationAddress.c_str(), sizeof(destAddr) - 1);
        outputInit = true;
    }

    ImGui::BeginDisabled(streaming);

    ImGui::Text("Destination IP");
    ImGui::SetNextItemWidth(-1);
    if (ImGui::InputText("##dest", destAddr, sizeof(destAddr))) {
        rttrpmCfg.destinationAddress = destAddr;
    }

    int port = rttrpmCfg.port;
    ImGui::Text("Port");
    ImGui::SetNextItemWidth(-1);
    if (ImGui::InputInt("##port", &port)) {
        if (port > 0 && port <= 65535)
            rttrpmCfg.port = static_cast<uint16_t>(port);
    }

    float rate = rttrpmCfg.sendRateHz;
    ImGui::Text("Send Rate (Hz)");
    ImGui::SetNextItemWidth(-1);
    if (ImGui::InputFloat("##rate", &rate, 1.0f, 10.0f, "%.0f")) {
        if (rate >= 1.0f && rate <= 1000.0f)
            rttrpmCfg.sendRateHz = rate;
    }

    int ctx = static_cast<int>(rttrpmCfg.context);
    ImGui::Text("Context");
    ImGui::SetNextItemWidth(-1);
    if (ImGui::InputInt("##ctx", &ctx)) {
        rttrpmCfg.context = static_cast<uint32_t>(ctx);
    }

    ImGui::EndDisabled();

    // --- Sub-module selection ---
    ImGui::Spacing();
    ImGui::Text("Data Modules");
    ImGui::Separator();

    ImGui::Checkbox("Centroid Position", &rttrpmCfg.buildConfig.sendCentroid);
    ImGui::Checkbox("Orientation (Quaternion)", &rttrpmCfg.buildConfig.sendOrientation);
    ImGui::Checkbox("Tracked Points (LEDs)", &rttrpmCfg.buildConfig.sendTrackedPoints);
    ImGui::Checkbox("Acceleration / Velocity", &rttrpmCfg.buildConfig.sendAccelVelocity);

    // --- Coordinate Transform ---
    ImGui::Spacing();
    ImGui::Text("Coordinate Transform");
    ImGui::Separator();

    const char* coordItems[] = { "Motive Default (Y-Up)", "Z-Up", "disguise d3 (Y/Z swap)" };
    int coordIdx = static_cast<int>(transformCfg.system);
    ImGui::SetNextItemWidth(-1);
    if (ImGui::Combo("##coord", &coordIdx, coordItems, IM_ARRAYSIZE(coordItems))) {
        transformCfg.system = static_cast<CoordSystem>(coordIdx);
        app.coordTransform().setConfig(transformCfg);
    }

    // Position units / scale
    const char* unitItems[] = { "Meters (x1)", "Millimeters (x1000)", "Centimeters (x100)", "Custom" };
    static int unitIdx = 0;
    ImGui::Text("Position Units");
    ImGui::SetNextItemWidth(-1);
    if (ImGui::Combo("##units", &unitIdx, unitItems, IM_ARRAYSIZE(unitItems))) {
        double scales[] = { 1.0, 1000.0, 100.0 };
        if (unitIdx < 3) {
            transformCfg.scaleMultiplier = scales[unitIdx];
            app.coordTransform().setConfig(transformCfg);
        }
    }

    if (unitIdx == 3) {
        float scale = static_cast<float>(transformCfg.scaleMultiplier);
        ImGui::Text("Scale Multiplier");
        ImGui::SetNextItemWidth(-1);
        if (ImGui::InputFloat("##scale", &scale, 0.001f, 0.1f, "%.4f")) {
            if (scale > 0.0f) {
                transformCfg.scaleMultiplier = scale;
                app.coordTransform().setConfig(transformCfg);
            }
        }
    }

    // --- Start/Stop ---
    ImGui::Spacing();
    ImGui::Separator();

    if (!streaming) {
        if (ImGui::Button("Start Streaming", ImVec2(-1, 30))) {
            app.startStreaming();
        }
    } else {
        if (ImGui::Button("Stop Streaming", ImVec2(-1, 30))) {
            app.stopStreaming();
        }
    }

    // Status
    if (streaming) {
        ImGui::Separator();
        ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.2f, 1.0f), "Streaming");
        ImGui::Text("Packets Sent: %llu", app.rttrpmSender().packetsSent());
        ImGui::Text("Actual Rate: %.1f Hz", app.rttrpmSender().currentSendRateHz());
    }

    // Save config button
    ImGui::Spacing();
    if (ImGui::Button("Save Config", ImVec2(-1, 0))) {
        app.saveConfig();
    }

}

} // namespace PanelOutput
