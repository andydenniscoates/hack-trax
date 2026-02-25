#include "gui/PanelStats.h"
#include "app/Application.h"
#include <imgui.h>
#include <algorithm>
#include <cstring>

namespace {

struct RollingBuffer {
    float data[300] = {};
    int offset = 0;
    int count = 0;

    void push(float val) {
        data[offset] = val;
        offset = (offset + 1) % 300;
        if (count < 300) count++;
    }

    // ImGui::PlotLines needs a contiguous getter
    static float getter(void* buf, int idx) {
        auto* rb = static_cast<RollingBuffer*>(buf);
        int i = (rb->offset - rb->count + idx + 300) % 300;
        return rb->data[i];
    }
};

static RollingBuffer s_sendRateHistory;
static RollingBuffer s_inputFpsHistory;
static RollingBuffer s_latencyHistory;

static const char* formatBytes(uint64_t bytes) {
    static char buf[64];
    if (bytes < 1024)
        snprintf(buf, sizeof(buf), "%llu B", bytes);
    else if (bytes < 1024 * 1024)
        snprintf(buf, sizeof(buf), "%.1f KB", bytes / 1024.0);
    else
        snprintf(buf, sizeof(buf), "%.2f MB", bytes / (1024.0 * 1024.0));
    return buf;
}

} // anonymous namespace

namespace PanelStats {

void render(Application& app) {
    bool streaming = app.rttrpmSender().isRunning();

    // --- Output Stats ---
    ImGui::Text("RTTrPM Output");
    ImGui::Separator();

    float sendRate = app.rttrpmSender().currentSendRateHz();
    uint64_t packetsSent = app.rttrpmSender().packetsSent();
    uint64_t bytesSent = app.rttrpmSender().bytesSent();

    if (streaming) {
        s_sendRateHistory.push(sendRate);
    }

    ImGui::Text("Packets Sent: %llu", packetsSent);
    ImGui::Text("Bytes Sent:   %s", formatBytes(bytesSent));
    ImGui::Text("Send Rate:    %.1f Hz", sendRate);

    if (streaming) {
        ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.2f, 1.0f), "STREAMING");
    } else {
        ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "STOPPED");
    }

    // Send rate graph
    float maxRate = (sendRate * 1.2f > 120.0f) ? sendRate * 1.2f : 120.0f;
    char overlay[32];
    snprintf(overlay, sizeof(overlay), "%.0f Hz", sendRate);
    ImGui::PlotLines("##sendRate", RollingBuffer::getter, &s_sendRateHistory,
                     s_sendRateHistory.count, 0, overlay,
                     0.0f, maxRate, ImVec2(-1, 60));

    // --- Input Stats ---
    ImGui::Spacing();
    ImGui::Text("Input Source");
    ImGui::Separator();

    bool natnetConnected = app.natnetReceiver().isConnected();
    bool simRunning = app.simulator().isRunning();

    if (natnetConnected) {
        float inputFps = app.natnetReceiver().currentFps();
        s_inputFpsHistory.push(inputFps);
        ImGui::Text("Source:     NatNet");
        ImGui::Text("Input FPS:  %.1f Hz", inputFps);
    } else if (simRunning) {
        float inputFps = app.simulator().currentFps();
        s_inputFpsHistory.push(inputFps);
        ImGui::Text("Source:     Simulator");
        ImGui::Text("Input FPS:  %.1f Hz", inputFps);
    } else {
        ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "No input source active");
    }

    if (natnetConnected || simRunning) {
        float maxFps = 150.0f;
        char fpsOverlay[32];
        float lastFps = s_inputFpsHistory.count > 0
            ? s_inputFpsHistory.data[(s_inputFpsHistory.offset - 1 + 300) % 300]
            : 0.0f;
        snprintf(fpsOverlay, sizeof(fpsOverlay), "%.0f Hz", lastFps);
        ImGui::PlotLines("##inputFps", RollingBuffer::getter, &s_inputFpsHistory,
                         s_inputFpsHistory.count, 0, fpsOverlay,
                         0.0f, maxFps, ImVec2(-1, 60));
    }

    // --- Frame Data ---
    ImGui::Spacing();
    ImGui::Text("Current Frame");
    ImGui::Separator();

    MocapFrame frame = app.frameBuffer().load();
    ImGui::Text("Frame #:      %u", frame.frameNumber);
    ImGui::Text("Rigid Bodies: %zu", frame.rigidBodies.size());
    ImGui::Text("Markers:      %zu", frame.labeledMarkers.size());
    ImGui::Text("Latency:      %.1f ms", frame.latencyMs);

    // Latency graph
    s_latencyHistory.push(frame.latencyMs);
    char latOverlay[32];
    snprintf(latOverlay, sizeof(latOverlay), "%.1f ms", frame.latencyMs);
    ImGui::PlotLines("##latency", RollingBuffer::getter, &s_latencyHistory,
                     s_latencyHistory.count, 0, latOverlay,
                     0.0f, 20.0f, ImVec2(-1, 40));

    // Tracking quality
    int validCount = 0;
    for (const auto& rb : frame.rigidBodies) {
        if (rb.trackingValid) validCount++;
    }
    int occludedCount = 0;
    for (const auto& lm : frame.labeledMarkers) {
        if (lm.occluded) occludedCount++;
    }
    if (!frame.rigidBodies.empty()) {
        ImGui::Text("Tracking:     %d/%zu valid", validCount, frame.rigidBodies.size());
    }
    if (!frame.labeledMarkers.empty()) {
        ImGui::Text("Occluded:     %d/%zu markers", occludedCount, frame.labeledMarkers.size());
    }

}

void renderCompact(Application& app) {
    bool streaming = app.rttrpmSender().isRunning();
    bool natnetConnected = app.natnetReceiver().isConnected();
    bool simRunning = app.simulator().isRunning();

    // Output status
    if (streaming) {
        ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.2f, 1.0f), "Streaming %.0f Hz",
                           app.rttrpmSender().currentSendRateHz());
        ImGui::Text("Packets: %llu  (%s)",
                     app.rttrpmSender().packetsSent(),
                     formatBytes(app.rttrpmSender().bytesSent()));
    } else {
        ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "Output stopped");
    }

    // Input status
    if (natnetConnected) {
        ImGui::Text("Input: NatNet %.0f Hz", app.natnetReceiver().currentFps());
    } else if (simRunning) {
        ImGui::Text("Input: Simulator %.0f Hz", app.simulator().currentFps());
    } else {
        ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "No input source");
    }

    // Frame info
    MocapFrame frame = app.frameBuffer().load();
    if (frame.frameNumber > 0) {
        int validCount = 0;
        for (const auto& rb : frame.rigidBodies) {
            if (rb.trackingValid) validCount++;
        }
        ImGui::Text("Tracking: %d/%zu bodies", validCount, frame.rigidBodies.size());
        if (frame.latencyMs > 0.01f) {
            ImGui::Text("Latency: %.1f ms", frame.latencyMs);
        }
    }
}

} // namespace PanelStats
