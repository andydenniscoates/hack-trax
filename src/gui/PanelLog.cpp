#include "gui/PanelLog.h"
#include <imgui.h>
#include <spdlog/spdlog.h>

static std::shared_ptr<ImGuiLogSink> s_sink;

std::vector<LogEntry> ImGuiLogSink::getEntries() {
    std::lock_guard<std::mutex> lock(mutex_);
    return m_entries;
}

void ImGuiLogSink::clearEntries() {
    std::lock_guard<std::mutex> lock(mutex_);
    m_entries.clear();
}

void ImGuiLogSink::sink_it_(const spdlog::details::log_msg& msg) {
    spdlog::memory_buf_t formatted;
    formatter_->format(msg, formatted);

    LogEntry entry;
    entry.level = msg.level;
    entry.message = fmt::to_string(formatted);

    // Trim trailing newline
    while (!entry.message.empty() && entry.message.back() == '\n') {
        entry.message.pop_back();
    }

    m_entries.push_back(std::move(entry));

    if (m_entries.size() > MAX_ENTRIES) {
        m_entries.erase(m_entries.begin());
    }
}

namespace PanelLog {

void initialize() {
    s_sink = std::make_shared<ImGuiLogSink>();

    auto logger = std::make_shared<spdlog::logger>("hack-trax", s_sink);
    logger->set_level(spdlog::level::trace);
    logger->set_pattern("[%H:%M:%S] [%l] %v");

    spdlog::set_default_logger(logger);
    spdlog::info("hack-trax log initialized");
}

void render() {
    if (s_sink) {
        auto entries = s_sink->getEntries();

        if (ImGui::Button("Clear")) {
            s_sink->clearEntries();
        }

        ImGui::SameLine();
        ImGui::Text("(%zu entries)", entries.size());

        ImGui::Separator();

        ImGui::BeginChild("LogScroll", ImVec2(0, 0), false,
                          ImGuiWindowFlags_HorizontalScrollbar);

        for (const auto& entry : entries) {
            ImVec4 color;
            switch (entry.level) {
            case spdlog::level::err:
            case spdlog::level::critical:
                color = ImVec4(1.0f, 0.3f, 0.3f, 1.0f);
                break;
            case spdlog::level::warn:
                color = ImVec4(1.0f, 0.8f, 0.2f, 1.0f);
                break;
            case spdlog::level::info:
                color = ImVec4(0.8f, 0.8f, 0.8f, 1.0f);
                break;
            default:
                color = ImVec4(0.5f, 0.5f, 0.5f, 1.0f);
                break;
            }
            ImGui::TextColored(color, "%s", entry.message.c_str());
        }

        // Auto-scroll to bottom
        if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) {
            ImGui::SetScrollHereY(1.0f);
        }

        ImGui::EndChild();
    }
}

} // namespace PanelLog
