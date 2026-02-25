#include "gui/PanelConnection.h"
#include "app/Application.h"
#include <imgui.h>
#include <spdlog/spdlog.h>
#include <exception>

namespace PanelConnection {

void render(Application& app) {
    auto& config = app.config().natnet;
    bool connected = app.natnetReceiver().isConnected();

    // Server address
    static char serverAddr[64] = {};
    static char localAddr[64] = {};
    static bool initialized = false;

    if (!initialized) {
        strncpy_s(serverAddr, config.serverAddress.c_str(), sizeof(serverAddr) - 1);
        strncpy_s(localAddr, config.localAddress.c_str(), sizeof(localAddr) - 1);
        initialized = true;
    }

    ImGui::BeginDisabled(connected);

    ImGui::Text("Motive Server");
    ImGui::SetNextItemWidth(-1);
    if (ImGui::InputText("##server", serverAddr, sizeof(serverAddr))) {
        config.serverAddress = serverAddr;
    }

    ImGui::Text("Local Address");
    ImGui::SetNextItemWidth(-1);
    if (ImGui::InputText("##local", localAddr, sizeof(localAddr))) {
        config.localAddress = localAddr;
    }

    ImGui::Text("Connection Type");
    if (ImGui::RadioButton("Multicast", config.connectionType == 0)) {
        config.connectionType = 0;
    }
    ImGui::SameLine();
    if (ImGui::RadioButton("Unicast", config.connectionType == 1)) {
        config.connectionType = 1;
    }

    ImGui::EndDisabled();

    ImGui::Separator();

    // Connect / Disconnect buttons
    static bool connectFailed = false;
    if (!connected) {
        if (ImGui::Button("Connect", ImVec2(-1, 0))) {
            connectFailed = false;
            try {
                if (!app.connectToMotive()) {
                    connectFailed = true;
                }
            } catch (const std::exception& e) {
                spdlog::error("Exception during connect: {}", e.what());
                connectFailed = true;
            } catch (...) {
                spdlog::error("Unknown exception during connect");
                connectFailed = true;
            }
        }
        if (connectFailed) {
            ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.0f, 1.0f),
                "Connection failed - check log");
        }
    } else {
        if (ImGui::Button("Disconnect", ImVec2(-1, 0))) {
            app.disconnectFromMotive();
        }
    }

    // Status
    ImGui::Separator();
    if (connected) {
        ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.2f, 1.0f), "Connected");
        ImGui::Text("Frames: %llu", app.natnetReceiver().framesReceived());
        ImGui::Text("Input Rate: %.1f Hz", app.natnetReceiver().currentFps());
        ImGui::Text("Rigid Bodies: %zu", app.natnetReceiver().rigidBodyNames().size());

        if (ImGui::Button("Refresh Descriptions")) {
            app.natnetReceiver().refreshDataDescriptions();
        }
    } else {
        ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "Disconnected");
    }

}

} // namespace PanelConnection
