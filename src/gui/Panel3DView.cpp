#include "gui/Panel3DView.h"
#include "app/Application.h"
#include <imgui.h>
#include <cmath>

namespace {

static constexpr float kPi = 3.14159265358979f;
static constexpr float kDegToRad = kPi / 180.0f;

// Orbit camera state
static float s_yaw = 45.0f;      // degrees
static float s_pitch = 30.0f;    // degrees
static float s_dist = 8.0f;      // distance from target
static float s_targetX = 0.0f;
static float s_targetY = 0.0f;
static float s_targetZ = 0.0f;
static float s_targetHeight = 1.0f; // height above ground (Y or Z depending on up axis)

// 8 distinct colors for bodies
static const ImU32 s_colors[] = {
    IM_COL32(66, 133, 244, 255),   // blue
    IM_COL32(234, 67,  53,  255),  // red
    IM_COL32(52,  168, 83,  255),  // green
    IM_COL32(251, 188, 4,   255),  // yellow
    IM_COL32(171, 71,  188, 255),  // purple
    IM_COL32(0,   172, 193, 255),  // cyan
    IM_COL32(255, 112, 67,  255),  // orange
    IM_COL32(158, 157, 36,  255),  // olive
};
static constexpr int kNumColors = 8;

struct Vec3 {
    float x, y, z;
};

struct Mat4 {
    float m[4][4] = {};

    static Mat4 identity() {
        Mat4 r;
        r.m[0][0] = r.m[1][1] = r.m[2][2] = r.m[3][3] = 1.0f;
        return r;
    }
};

static Mat4 multiply(const Mat4& a, const Mat4& b) {
    Mat4 r;
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++) {
            r.m[i][j] = 0;
            for (int k = 0; k < 4; k++)
                r.m[i][j] += a.m[i][k] * b.m[k][j];
        }
    return r;
}

static Mat4 lookAt(Vec3 eye, Vec3 target, Vec3 up) {
    Vec3 f = { target.x - eye.x, target.y - eye.y, target.z - eye.z };
    float fLen = std::sqrt(f.x*f.x + f.y*f.y + f.z*f.z);
    f.x /= fLen; f.y /= fLen; f.z /= fLen;

    Vec3 s = { f.y*up.z - f.z*up.y, f.z*up.x - f.x*up.z, f.x*up.y - f.y*up.x };
    float sLen = std::sqrt(s.x*s.x + s.y*s.y + s.z*s.z);
    if (sLen > 0.0001f) { s.x /= sLen; s.y /= sLen; s.z /= sLen; }

    Vec3 u = { s.y*f.z - s.z*f.y, s.z*f.x - s.x*f.z, s.x*f.y - s.y*f.x };

    Mat4 m = Mat4::identity();
    m.m[0][0] = s.x;  m.m[0][1] = s.y;  m.m[0][2] = s.z;
    m.m[1][0] = u.x;  m.m[1][1] = u.y;  m.m[1][2] = u.z;
    m.m[2][0] = -f.x; m.m[2][1] = -f.y; m.m[2][2] = -f.z;
    m.m[0][3] = -(s.x*eye.x + s.y*eye.y + s.z*eye.z);
    m.m[1][3] = -(u.x*eye.x + u.y*eye.y + u.z*eye.z);
    m.m[2][3] = (f.x*eye.x + f.y*eye.y + f.z*eye.z);
    return m;
}

static Mat4 perspective(float fovDeg, float aspect, float nearPlane, float farPlane) {
    float tanHalf = std::tan(fovDeg * 0.5f * kDegToRad);
    Mat4 m = {};
    m.m[0][0] = 1.0f / (aspect * tanHalf);
    m.m[1][1] = 1.0f / tanHalf;
    m.m[2][2] = -(farPlane + nearPlane) / (farPlane - nearPlane);
    m.m[2][3] = -(2.0f * farPlane * nearPlane) / (farPlane - nearPlane);
    m.m[3][2] = -1.0f;
    return m;
}

struct ScreenPt {
    ImVec2 pos;
    bool visible;
};

// Project a world point to screen coordinates within viewport
static ScreenPt worldToScreen(const Mat4& vp, float x, float y, float z,
                              ImVec2 vpMin, ImVec2 vpSize) {
    // Multiply by viewproj
    float cx = vp.m[0][0]*x + vp.m[0][1]*y + vp.m[0][2]*z + vp.m[0][3];
    float cy = vp.m[1][0]*x + vp.m[1][1]*y + vp.m[1][2]*z + vp.m[1][3];
    float cz = vp.m[2][0]*x + vp.m[2][1]*y + vp.m[2][2]*z + vp.m[2][3];
    float cw = vp.m[3][0]*x + vp.m[3][1]*y + vp.m[3][2]*z + vp.m[3][3];

    if (cw <= 0.001f) return {{0, 0}, false};

    float ndcX = cx / cw;
    float ndcY = cy / cw;

    // NDC to screen (flip Y for screen coords)
    float sx = vpMin.x + (ndcX * 0.5f + 0.5f) * vpSize.x;
    float sy = vpMin.y + (-ndcY * 0.5f + 0.5f) * vpSize.y;

    return {{sx, sy}, true};
}

} // anonymous namespace

namespace Panel3DView {

void render(Application& app) {
    ImVec2 vpMin = ImGui::GetCursorScreenPos();
    ImVec2 vpSize = ImGui::GetContentRegionAvail();
    if (vpSize.x < 50 || vpSize.y < 50) {
        return;
    }

    // Determine if the coordinate transform produces Z-up data
    CoordSystem cs = app.coordTransform().config().system;
    bool zUp = (cs == CoordSystem::ZUp || cs == CoordSystem::Disguise);

    // Invisible button to capture mouse input
    ImGui::InvisibleButton("##3dcanvas", vpSize,
        ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    bool hovered = ImGui::IsItemHovered();
    bool active = ImGui::IsItemActive();

    // Mouse orbit controls
    if (hovered) {
        ImGuiIO& io = ImGui::GetIO();
        // Scroll to zoom
        if (io.MouseWheel != 0.0f) {
            s_dist -= io.MouseWheel * s_dist * 0.1f;
            if (s_dist < 0.5f) s_dist = 0.5f;
            if (s_dist > 100.0f) s_dist = 100.0f;
        }
    }
    if (active && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
        ImVec2 delta = ImGui::GetMouseDragDelta(ImGuiMouseButton_Left);
        ImGui::ResetMouseDragDelta(ImGuiMouseButton_Left);
        s_yaw -= delta.x * 0.3f;
        s_pitch += delta.y * 0.3f;
        if (s_pitch > 89.0f) s_pitch = 89.0f;
        if (s_pitch < -89.0f) s_pitch = -89.0f;
    }
    if (active && ImGui::IsMouseDragging(ImGuiMouseButton_Right)) {
        ImVec2 delta = ImGui::GetMouseDragDelta(ImGuiMouseButton_Right);
        ImGui::ResetMouseDragDelta(ImGuiMouseButton_Right);
        float panSpeed = s_dist * 0.002f;
        float yawRad = s_yaw * kDegToRad;
        if (zUp) {
            // Pan in XY plane (Z is up)
            s_targetX += (std::cos(yawRad) * delta.x - std::sin(yawRad) * delta.y) * panSpeed;
            s_targetY += (std::sin(yawRad) * delta.x + std::cos(yawRad) * delta.y) * panSpeed;
        } else {
            // Pan in XZ plane (Y is up)
            s_targetX += (std::cos(yawRad) * delta.x + std::sin(yawRad) * delta.y) * panSpeed;
            s_targetZ += (-std::sin(yawRad) * delta.x + std::cos(yawRad) * delta.y) * panSpeed;
        }
    }

    // Build camera matrices
    float yawRad = s_yaw * kDegToRad;
    float pitchRad = s_pitch * kDegToRad;
    Vec3 eye, target, up;

    if (zUp) {
        // Z-up camera: orbit in XY plane, Z is vertical
        target = { s_targetX, s_targetY, s_targetHeight };
        eye = {
            s_targetX + s_dist * std::cos(pitchRad) * std::sin(yawRad),
            s_targetY + s_dist * std::cos(pitchRad) * std::cos(yawRad),
            s_targetHeight + s_dist * std::sin(pitchRad)
        };
        up = { 0, 0, 1 };
    } else {
        // Y-up camera: orbit in XZ plane, Y is vertical
        target = { s_targetX, s_targetHeight, s_targetZ };
        eye = {
            s_targetX + s_dist * std::cos(pitchRad) * std::sin(yawRad),
            s_targetHeight + s_dist * std::sin(pitchRad),
            s_targetZ + s_dist * std::cos(pitchRad) * std::cos(yawRad)
        };
        up = { 0, 1, 0 };
    }

    float aspect = vpSize.x / vpSize.y;
    Mat4 view = lookAt(eye, target, up);
    Mat4 proj = perspective(60.0f, aspect, 0.1f, 200.0f);
    Mat4 vp = multiply(proj, view);

    ImDrawList* dl = ImGui::GetWindowDrawList();

    // Background
    dl->AddRectFilled(vpMin, ImVec2(vpMin.x + vpSize.x, vpMin.y + vpSize.y),
                      IM_COL32(25, 25, 30, 255));

    // Grid floor
    ImU32 gridCol = IM_COL32(60, 60, 70, 255);
    float gridSize = 5.0f;
    int gridLines = 10;
    for (int i = -gridLines; i <= gridLines; i++) {
        float v = gridSize * i / gridLines;
        if (zUp) {
            // Grid on XY plane (Z=0)
            auto a = worldToScreen(vp, v, -gridSize, 0, vpMin, vpSize);
            auto b = worldToScreen(vp, v, gridSize, 0, vpMin, vpSize);
            if (a.visible && b.visible) dl->AddLine(a.pos, b.pos, gridCol, 1.0f);
            a = worldToScreen(vp, -gridSize, v, 0, vpMin, vpSize);
            b = worldToScreen(vp, gridSize, v, 0, vpMin, vpSize);
            if (a.visible && b.visible) dl->AddLine(a.pos, b.pos, gridCol, 1.0f);
        } else {
            // Grid on XZ plane (Y=0)
            auto a = worldToScreen(vp, v, 0, -gridSize, vpMin, vpSize);
            auto b = worldToScreen(vp, v, 0, gridSize, vpMin, vpSize);
            if (a.visible && b.visible) dl->AddLine(a.pos, b.pos, gridCol, 1.0f);
            a = worldToScreen(vp, -gridSize, 0, v, vpMin, vpSize);
            b = worldToScreen(vp, gridSize, 0, v, vpMin, vpSize);
            if (a.visible && b.visible) dl->AddLine(a.pos, b.pos, gridCol, 1.0f);
        }
    }

    // Origin axes (short colored lines)
    float axisLen = 0.5f;
    auto o = worldToScreen(vp, 0, 0, 0, vpMin, vpSize);
    auto ax = worldToScreen(vp, axisLen, 0, 0, vpMin, vpSize);
    auto ay = worldToScreen(vp, 0, axisLen, 0, vpMin, vpSize);
    auto az = worldToScreen(vp, 0, 0, axisLen, vpMin, vpSize);
    if (o.visible && ax.visible) dl->AddLine(o.pos, ax.pos, IM_COL32(255, 80, 80, 255), 2.0f);
    if (o.visible && ay.visible) dl->AddLine(o.pos, ay.pos, IM_COL32(80, 255, 80, 255), 2.0f);
    if (o.visible && az.visible) dl->AddLine(o.pos, az.pos, IM_COL32(80, 80, 255, 255), 2.0f);

    // Grid edge axis labels
    ImU32 labelCol = IM_COL32(160, 160, 170, 220);
    if (zUp) {
        // Z-up: grid on XY plane, label X+/X- and Y+/Y-
        auto xp = worldToScreen(vp, gridSize, 0, 0, vpMin, vpSize);
        auto xn = worldToScreen(vp, -gridSize, 0, 0, vpMin, vpSize);
        auto yp = worldToScreen(vp, 0, gridSize, 0, vpMin, vpSize);
        auto yn = worldToScreen(vp, 0, -gridSize, 0, vpMin, vpSize);
        if (xp.visible) dl->AddText(ImVec2(xp.pos.x + 4, xp.pos.y - 6), labelCol, "X+");
        if (xn.visible) dl->AddText(ImVec2(xn.pos.x + 4, xn.pos.y - 6), labelCol, "X-");
        if (yp.visible) dl->AddText(ImVec2(yp.pos.x + 4, yp.pos.y - 6), labelCol, "Y+");
        if (yn.visible) dl->AddText(ImVec2(yn.pos.x + 4, yn.pos.y - 6), labelCol, "Y-");
    } else {
        // Y-up: grid on XZ plane, label X+/X- and Z+/Z-
        auto xp = worldToScreen(vp, gridSize, 0, 0, vpMin, vpSize);
        auto xn = worldToScreen(vp, -gridSize, 0, 0, vpMin, vpSize);
        auto zp = worldToScreen(vp, 0, 0, gridSize, vpMin, vpSize);
        auto zn = worldToScreen(vp, 0, 0, -gridSize, vpMin, vpSize);
        if (xp.visible) dl->AddText(ImVec2(xp.pos.x + 4, xp.pos.y - 6), labelCol, "X+");
        if (xn.visible) dl->AddText(ImVec2(xn.pos.x + 4, xn.pos.y - 6), labelCol, "X-");
        if (zp.visible) dl->AddText(ImVec2(zp.pos.x + 4, zp.pos.y - 6), labelCol, "Z+");
        if (zn.visible) dl->AddText(ImVec2(zn.pos.x + 4, zn.pos.y - 6), labelCol, "Z-");
    }

    // Draw frame data (apply coordinate transform so view matches RTTrPM output)
    MocapFrame frame = app.frameBuffer().load();
    app.coordTransform().transformFrame(frame);

    for (size_t i = 0; i < frame.rigidBodies.size(); i++) {
        const auto& rb = frame.rigidBodies[i];
        ImU32 col = s_colors[i % kNumColors];
        ImU32 colDim = IM_COL32(
            (col & 0xFF) >> 1,
            ((col >> 8) & 0xFF) >> 1,
            ((col >> 16) & 0xFF) >> 1,
            200);

        auto pt = worldToScreen(vp,
            static_cast<float>(rb.position.x),
            static_cast<float>(rb.position.y),
            static_cast<float>(rb.position.z),
            vpMin, vpSize);

        if (pt.visible) {
            // Body circle
            dl->AddCircleFilled(pt.pos, 8.0f, col);
            dl->AddCircle(pt.pos, 8.0f, IM_COL32(255, 255, 255, 180), 0, 1.5f);

            // Name label
            dl->AddText(ImVec2(pt.pos.x + 12, pt.pos.y - 6), IM_COL32(255, 255, 255, 220),
                        rb.name.c_str());

            // Draw tracked points connected to body
            for (const auto& marker : rb.markers) {
                auto mpt = worldToScreen(vp,
                    static_cast<float>(marker.position.x),
                    static_cast<float>(marker.position.y),
                    static_cast<float>(marker.position.z),
                    vpMin, vpSize);
                if (mpt.visible) {
                    dl->AddLine(pt.pos, mpt.pos, colDim, 1.0f);
                    dl->AddCircleFilled(mpt.pos, 3.0f, col);
                }
            }
        }
    }

    // Draw standalone labeled markers (not part of rigid bodies)
    for (const auto& lm : frame.labeledMarkers) {
        ImU32 col = lm.occluded ? IM_COL32(150, 50, 50, 200) : IM_COL32(200, 200, 200, 200);
        auto pt = worldToScreen(vp,
            static_cast<float>(lm.position.x),
            static_cast<float>(lm.position.y),
            static_cast<float>(lm.position.z),
            vpMin, vpSize);
        if (pt.visible) {
            dl->AddCircleFilled(pt.pos, 2.0f, col);
        }
    }

    // HUD info
    dl->AddText(ImVec2(vpMin.x + 8, vpMin.y + 4), IM_COL32(180, 180, 180, 200),
                "LMB: Orbit  RMB: Pan  Scroll: Zoom");
}

} // namespace Panel3DView
