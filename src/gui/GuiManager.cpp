#include "gui/GuiManager.h"
#include "gui/PanelConnection.h"
#include "gui/PanelRigidBodies.h"
#include "gui/PanelOutput.h"
#include "gui/PanelLog.h"
#include "gui/PanelSimulator.h"
#include "gui/PanelStats.h"
#include "gui/Panel3DView.h"
#include "app/Application.h"

#include <imgui.h>
#include <imgui_impl_win32.h>
#include <imgui_impl_dx11.h>

GuiManager::GuiManager(Application& app)
    : m_app(app)
{
}

GuiManager::~GuiManager() {
    shutdown();
}

bool GuiManager::initialize(HWND hwnd, ID3D11Device* device, ID3D11DeviceContext* context) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    (void)io;

    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();

    style.WindowRounding = 0.0f;
    style.FrameRounding = 3.0f;
    style.GrabRounding = 3.0f;
    style.TabRounding = 4.0f;
    style.ChildRounding = 0.0f;
    style.ScrollbarRounding = 6.0f;
    style.WindowBorderSize = 0.0f;
    style.FrameBorderSize = 0.0f;
    style.ChildBorderSize = 1.0f;
    style.FramePadding = ImVec2(6.0f, 4.0f);
    style.ItemSpacing = ImVec2(8.0f, 5.0f);
    style.ScrollbarSize = 12.0f;
    style.TabBarBorderSize = 1.0f;

    ImVec4* c = style.Colors;
    c[ImGuiCol_WindowBg]            = ImVec4(0.10f, 0.10f, 0.12f, 1.00f);
    c[ImGuiCol_ChildBg]             = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    c[ImGuiCol_PopupBg]             = ImVec4(0.12f, 0.12f, 0.15f, 0.95f);
    c[ImGuiCol_Border]              = ImVec4(0.20f, 0.20f, 0.25f, 1.00f);
    c[ImGuiCol_FrameBg]             = ImVec4(0.15f, 0.15f, 0.18f, 1.00f);
    c[ImGuiCol_FrameBgHovered]      = ImVec4(0.20f, 0.20f, 0.25f, 1.00f);
    c[ImGuiCol_FrameBgActive]       = ImVec4(0.25f, 0.25f, 0.30f, 1.00f);
    c[ImGuiCol_TitleBg]             = ImVec4(0.08f, 0.08f, 0.10f, 1.00f);
    c[ImGuiCol_TitleBgActive]       = ImVec4(0.12f, 0.12f, 0.15f, 1.00f);
    c[ImGuiCol_MenuBarBg]           = ImVec4(0.12f, 0.12f, 0.15f, 1.00f);
    c[ImGuiCol_ScrollbarBg]         = ImVec4(0.10f, 0.10f, 0.12f, 1.00f);
    c[ImGuiCol_ScrollbarGrab]       = ImVec4(0.25f, 0.25f, 0.30f, 1.00f);
    c[ImGuiCol_ScrollbarGrabHovered]= ImVec4(0.30f, 0.30f, 0.38f, 1.00f);
    c[ImGuiCol_ScrollbarGrabActive] = ImVec4(0.35f, 0.35f, 0.45f, 1.00f);
    c[ImGuiCol_CheckMark]           = ImVec4(0.40f, 0.70f, 1.00f, 1.00f);
    c[ImGuiCol_SliderGrab]          = ImVec4(0.35f, 0.60f, 0.95f, 1.00f);
    c[ImGuiCol_SliderGrabActive]    = ImVec4(0.45f, 0.70f, 1.00f, 1.00f);
    c[ImGuiCol_Button]              = ImVec4(0.20f, 0.35f, 0.60f, 1.00f);
    c[ImGuiCol_ButtonHovered]       = ImVec4(0.25f, 0.45f, 0.75f, 1.00f);
    c[ImGuiCol_ButtonActive]        = ImVec4(0.30f, 0.55f, 0.85f, 1.00f);
    c[ImGuiCol_Header]              = ImVec4(0.20f, 0.35f, 0.60f, 0.50f);
    c[ImGuiCol_HeaderHovered]       = ImVec4(0.25f, 0.45f, 0.75f, 0.60f);
    c[ImGuiCol_HeaderActive]        = ImVec4(0.30f, 0.55f, 0.85f, 0.70f);
    c[ImGuiCol_Separator]           = ImVec4(0.20f, 0.20f, 0.25f, 1.00f);
    c[ImGuiCol_SeparatorHovered]    = ImVec4(0.30f, 0.50f, 0.80f, 1.00f);
    c[ImGuiCol_Tab]                 = ImVec4(0.14f, 0.14f, 0.18f, 1.00f);
    c[ImGuiCol_TabHovered]          = ImVec4(0.25f, 0.45f, 0.75f, 0.80f);
    c[ImGuiCol_TabSelected]         = ImVec4(0.20f, 0.38f, 0.68f, 1.00f);
    c[ImGuiCol_TabDimmed]           = ImVec4(0.10f, 0.10f, 0.13f, 1.00f);
    c[ImGuiCol_TabDimmedSelected]   = ImVec4(0.18f, 0.30f, 0.55f, 1.00f);
    c[ImGuiCol_TableHeaderBg]       = ImVec4(0.14f, 0.14f, 0.18f, 1.00f);
    c[ImGuiCol_TableBorderStrong]   = ImVec4(0.20f, 0.20f, 0.25f, 1.00f);
    c[ImGuiCol_TableBorderLight]    = ImVec4(0.16f, 0.16f, 0.20f, 1.00f);
    c[ImGuiCol_TableRowBg]          = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    c[ImGuiCol_TableRowBgAlt]       = ImVec4(0.12f, 0.12f, 0.15f, 0.40f);
    c[ImGuiCol_TextSelectedBg]      = ImVec4(0.25f, 0.45f, 0.75f, 0.40f);

    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(device, context);

    m_initialized = true;
    return true;
}

void GuiManager::shutdown() {
    if (!m_initialized) return;

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    m_initialized = false;
}

static void sectionHeader(const char* label) {
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.45f, 0.72f, 1.0f, 1.0f));
    ImGui::Text("%s", label);
    ImGui::PopStyleColor();
    ImGui::Separator();
    ImGui::Spacing();
}

static void renderLogSplitter(float& logHeight, float availH) {
    float splitterH = 6.0f;

    // --- Horizontal splitter ---
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.16f, 0.16f, 0.20f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.30f, 0.50f, 0.80f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.35f, 0.60f, 0.95f, 1.0f));
    ImGui::Button("##logsplitter", ImVec2(-1, splitterH));
    ImGui::PopStyleColor(3);

    if (ImGui::IsItemHovered() || ImGui::IsItemActive()) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
    }
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
        float delta = ImGui::GetIO().MouseDelta.y;
        logHeight -= delta;
        if (logHeight < 60.0f) logHeight = 60.0f;
        if (logHeight > availH - 150.0f) logHeight = availH - 150.0f;
    }

    // --- Log panel ---
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f, 4.0f));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.08f, 0.08f, 0.10f, 1.00f));
    ImGui::BeginChild("LogPanel", ImVec2(0, 0), ImGuiChildFlags_Borders);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();

    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.45f, 0.72f, 1.0f, 1.0f));
    ImGui::Text("LOG");
    ImGui::PopStyleColor();
    ImGui::SameLine();
    PanelLog::render();

    ImGui::EndChild();
}

void GuiManager::render() {
    if (!m_initialized) return;

    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::SetNextWindowViewport(viewport->ID);

    ImGuiWindowFlags mainFlags =
        ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoBringToFrontOnFocus |
        ImGuiWindowFlags_NoNavFocus |
        ImGuiWindowFlags_NoScrollbar |
        ImGuiWindowFlags_NoScrollWithMouse;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 4.0f));
    ImGui::Begin("HackTraxMain", nullptr, mainFlags);
    ImGui::PopStyleVar();

    // --- Tab bar with enlarged FramePadding for bigger tab buttons ---
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(12.0f, 8.0f));
    bool tabBarOpen = ImGui::BeginTabBar("MainTabs", ImGuiTabBarFlags_NoTooltip);

    if (tabBarOpen) {

        static float logHeight = 150.0f;

        // ===================== LIVE TAB =====================
        if (ImGui::BeginTabItem("  Live  ")) {
            float availH = ImGui::GetContentRegionAvail().y;
            float splitterH = 6.0f;
            float mainH = availH - logHeight - splitterH;
            if (mainH < 100.0f) mainH = 100.0f;

            static float sidebarWidth = 340.0f;
            float totalW = ImGui::GetContentRegionAvail().x;
            float splitterW = 6.0f;
            float viewW = totalW - sidebarWidth - splitterW;
            if (viewW < 200.0f) viewW = 200.0f;

            // --- 3D Viewport (left) ---
            ImGui::BeginChild("3DViewArea", ImVec2(viewW, mainH),
                              ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);
            Panel3DView::render(m_app);
            ImGui::EndChild();

            ImGui::SameLine(0.0f, 0.0f);

            // --- Splitter (draggable divider) ---
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.16f, 0.16f, 0.20f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.30f, 0.50f, 0.80f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.35f, 0.60f, 0.95f, 1.0f));
            ImGui::Button("##splitter", ImVec2(splitterW, mainH));
            ImGui::PopStyleColor(3);

            if (ImGui::IsItemHovered() || ImGui::IsItemActive()) {
                ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
            }
            if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
                float delta = ImGui::GetIO().MouseDelta.x;
                sidebarWidth -= delta;
                if (sidebarWidth < 200.0f) sidebarWidth = 200.0f;
                if (sidebarWidth > totalW - 300.0f) sidebarWidth = totalW - 300.0f;
            }

            ImGui::SameLine(0.0f, 0.0f);

            // --- Sidebar (right) ---
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f, 6.0f));
            ImGui::BeginChild("Sidebar", ImVec2(0, mainH), ImGuiChildFlags_Borders);
            ImGui::PopStyleVar();

            sectionHeader("TRACKING DATA");

            float statsH = 220.0f;
            float hdrSpace = 50.0f;
            float rbH = ImGui::GetContentRegionAvail().y - statsH - hdrSpace;
            if (rbH < 60.0f) rbH = 60.0f;

            ImGui::BeginChild("RBScroll", ImVec2(0, rbH), ImGuiChildFlags_None);
            PanelRigidBodies::render(m_app);
            ImGui::EndChild();

            ImGui::Spacing();
            sectionHeader("STATISTICS");

            ImGui::BeginChild("StatsScroll", ImVec2(0, 0), ImGuiChildFlags_None);
            PanelStats::render(m_app);
            ImGui::EndChild();

            ImGui::EndChild(); // Sidebar

            // --- Log (bottom of Live tab) ---
            renderLogSplitter(logHeight, availH);

            ImGui::EndTabItem();
        }

        // ===================== SETTINGS TAB =====================
        if (ImGui::BeginTabItem("  Settings  ")) {
            float availH = ImGui::GetContentRegionAvail().y;
            float splitterH = 6.0f;
            float mainH = availH - logHeight - splitterH;
            if (mainH < 100.0f) mainH = 100.0f;

            float totalW = ImGui::GetContentRegionAvail().x;
            float colW = (totalW - 2.0f) / 3.0f;

            // Column 1: Connection
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 8.0f));
            ImGui::BeginChild("ColConnection", ImVec2(colW, mainH), ImGuiChildFlags_Borders);
            ImGui::PopStyleVar();
            sectionHeader("CONNECTION");
            PanelConnection::render(m_app);
            ImGui::EndChild();

            ImGui::SameLine(0.0f, 1.0f);

            // Column 2: Output
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 8.0f));
            ImGui::BeginChild("ColOutput", ImVec2(colW, mainH), ImGuiChildFlags_Borders);
            ImGui::PopStyleVar();
            sectionHeader("RTTRPM OUTPUT");
            PanelOutput::render(m_app);
            ImGui::EndChild();

            ImGui::SameLine(0.0f, 1.0f);

            // Column 3: Simulator
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 8.0f));
            ImGui::BeginChild("ColSimulator", ImVec2(0, mainH), ImGuiChildFlags_Borders);
            ImGui::PopStyleVar();
            sectionHeader("SIMULATOR");
            PanelSimulator::render(m_app);
            ImGui::EndChild();

            // --- Log (bottom of Settings tab) ---
            renderLogSplitter(logHeight, availH);

            ImGui::EndTabItem();
        }

        // --- Status indicators (right-aligned in tab bar) ---
        {
            bool connected = m_app.natnetReceiver().isConnected();
            bool streaming = m_app.rttrpmSender().isRunning();
            bool simulating = m_app.simulator().isRunning();

            char statusBuf[128];
            int off = 0;
            if (connected)
                off += snprintf(statusBuf + off, sizeof(statusBuf) - off, "NatNet  ");
            if (simulating)
                off += snprintf(statusBuf + off, sizeof(statusBuf) - off, "Sim  ");
            if (streaming)
                off += snprintf(statusBuf + off, sizeof(statusBuf) - off,
                                "TX %.0fHz", m_app.rttrpmSender().currentSendRateHz());
            if (off == 0)
                snprintf(statusBuf, sizeof(statusBuf), "Idle");

            float textW = ImGui::CalcTextSize(statusBuf).x;
            float dotW = 0.0f;
            if (connected || simulating) dotW += 14.0f;
            if (streaming) dotW += 14.0f;

            float parentW = ImGui::GetWindowWidth();
            float posX = parentW - textW - dotW - 20.0f;
            if (posX > 200.0f) {
                ImGui::SameLine(posX);
                ImDrawList* dl = ImGui::GetWindowDrawList();
                ImVec2 cur = ImGui::GetCursorScreenPos();
                float dotY = cur.y + ImGui::GetTextLineHeight() * 0.5f;

                if (connected || simulating) {
                    dl->AddCircleFilled(ImVec2(cur.x + 4.0f, dotY), 4.0f,
                                        IM_COL32(50, 205, 50, 255));
                    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 14.0f);
                }
                if (streaming) {
                    ImVec2 cur2 = ImGui::GetCursorScreenPos();
                    dl->AddCircleFilled(ImVec2(cur2.x + 4.0f, dotY), 4.0f,
                                        IM_COL32(65, 135, 245, 255));
                    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 14.0f);
                }

                ImGui::TextColored(ImVec4(0.6f, 0.6f, 0.65f, 1.0f), "%s", statusBuf);
            }
        }

        ImGui::EndTabBar();
    }

    ImGui::PopStyleVar(); // Pop FramePadding pushed before BeginTabBar

    ImGui::End();

    ImGui::Render();
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
}
