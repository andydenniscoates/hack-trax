#include "gui/PanelRigidBodies.h"
#include "app/Application.h"
#include <imgui.h>

namespace PanelRigidBodies {

void render(Application& app) {
    MocapFrame frame = app.frameBuffer().load();

    if (frame.rigidBodies.empty() && frame.labeledMarkers.empty()) {
        ImGui::TextDisabled("No tracking data detected");
        ImGui::TextDisabled("Connect to Motive to see tracking data");
    } else {
        ImGui::Text("Frame #%u | Latency: %.1f ms", frame.frameNumber, frame.latencyMs);
        ImGui::Separator();

        // --- Labeled Markers ---
        if (!frame.labeledMarkers.empty()) {
            ImGui::Text("Labeled Markers (%zu)", frame.labeledMarkers.size());

            if (ImGui::BeginTable("MarkersTable", 5,
                    ImGuiTableFlags_Borders |
                    ImGuiTableFlags_RowBg |
                    ImGuiTableFlags_Resizable |
                    ImGuiTableFlags_ScrollY,
                    ImVec2(0, 200)))
            {
                ImGui::TableSetupColumn("ID", ImGuiTableColumnFlags_WidthFixed, 50.0f);
                ImGui::TableSetupColumn("X", ImGuiTableColumnFlags_WidthFixed, 90.0f);
                ImGui::TableSetupColumn("Y", ImGuiTableColumnFlags_WidthFixed, 90.0f);
                ImGui::TableSetupColumn("Z", ImGuiTableColumnFlags_WidthFixed, 90.0f);
                ImGui::TableSetupColumn("Status", ImGuiTableColumnFlags_WidthFixed, 70.0f);
                ImGui::TableHeadersRow();

                for (const auto& lm : frame.labeledMarkers) {
                    ImGui::TableNextRow();

                    if (lm.occluded) {
                        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.4f, 0.4f, 1.0f));
                    }

                    ImGui::TableSetColumnIndex(0);
                    ImGui::Text("%d", lm.id);

                    ImGui::TableSetColumnIndex(1);
                    ImGui::Text("%.3f", lm.position.x);

                    ImGui::TableSetColumnIndex(2);
                    ImGui::Text("%.3f", lm.position.y);

                    ImGui::TableSetColumnIndex(3);
                    ImGui::Text("%.3f", lm.position.z);

                    ImGui::TableSetColumnIndex(4);
                    if (lm.occluded) {
                        ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "OCCL");
                    } else if (lm.active) {
                        ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.2f, 1.0f), "ACTIVE");
                    } else {
                        ImGui::TextColored(ImVec4(0.8f, 0.8f, 0.2f, 1.0f), "PASSIVE");
                    }

                    if (lm.occluded) {
                        ImGui::PopStyleColor();
                    }
                }

                ImGui::EndTable();
            }

            ImGui::Spacing();
        }

        // --- Rigid Bodies ---
        if (!frame.rigidBodies.empty()) {
            ImGui::Text("Rigid Bodies (%zu)", frame.rigidBodies.size());

            if (ImGui::BeginTable("RigidBodiesTable", 6,
                    ImGuiTableFlags_Borders |
                    ImGuiTableFlags_RowBg |
                    ImGuiTableFlags_Resizable |
                    ImGuiTableFlags_ScrollY))
            {
                ImGui::TableSetupColumn("ID", ImGuiTableColumnFlags_WidthFixed, 40.0f);
                ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn("X", ImGuiTableColumnFlags_WidthFixed, 80.0f);
                ImGui::TableSetupColumn("Y", ImGuiTableColumnFlags_WidthFixed, 80.0f);
                ImGui::TableSetupColumn("Z", ImGuiTableColumnFlags_WidthFixed, 80.0f);
                ImGui::TableSetupColumn("Status", ImGuiTableColumnFlags_WidthFixed, 60.0f);
                ImGui::TableHeadersRow();

                for (const auto& rb : frame.rigidBodies) {
                    ImGui::TableNextRow();

                    if (!rb.trackingValid) {
                        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.4f, 0.4f, 1.0f));
                    }

                    ImGui::TableSetColumnIndex(0);
                    ImGui::Text("%d", rb.id);

                    ImGui::TableSetColumnIndex(1);
                    ImGui::Text("%s", rb.name.c_str());

                    ImGui::TableSetColumnIndex(2);
                    ImGui::Text("%.3f", rb.position.x);

                    ImGui::TableSetColumnIndex(3);
                    ImGui::Text("%.3f", rb.position.y);

                    ImGui::TableSetColumnIndex(4);
                    ImGui::Text("%.3f", rb.position.z);

                    ImGui::TableSetColumnIndex(5);
                    if (rb.trackingValid) {
                        ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.2f, 1.0f), "OK");
                    } else {
                        ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "LOST");
                    }

                    if (!rb.trackingValid) {
                        ImGui::PopStyleColor();
                    }

                    if (ImGui::IsItemHovered()) {
                        ImGui::BeginTooltip();
                        ImGui::Text("Orientation: (%.3f, %.3f, %.3f, %.3f)",
                                    rb.orientation.qx, rb.orientation.qy,
                                    rb.orientation.qz, rb.orientation.qw);
                        ImGui::Text("Markers: %zu", rb.markers.size());
                        ImGui::Text("Mean Error: %.4f", rb.meanError);
                        ImGui::EndTooltip();
                    }
                }

                ImGui::EndTable();
            }
        }
    }
}

} // namespace PanelRigidBodies
