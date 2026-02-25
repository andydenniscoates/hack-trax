#pragma once

#include <spdlog/spdlog.h>
#include <spdlog/sinks/base_sink.h>
#include <vector>
#include <string>
#include <mutex>

struct LogEntry {
    spdlog::level::level_enum level;
    std::string message;
};

// Custom spdlog sink that stores entries for ImGui display
class ImGuiLogSink : public spdlog::sinks::base_sink<std::mutex> {
public:
    std::vector<LogEntry> getEntries();
    void clearEntries();

protected:
    void sink_it_(const spdlog::details::log_msg& msg) override;
    void flush_() override {}

private:
    std::vector<LogEntry> m_entries;
    static constexpr size_t MAX_ENTRIES = 500;
};

namespace PanelLog {
    // Must be called once at startup to install the ImGui log sink
    void initialize();
    void render();
}
