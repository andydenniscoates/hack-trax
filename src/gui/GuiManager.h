#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <d3d11.h>

class Application;

class GuiManager {
public:
    explicit GuiManager(Application& app);
    ~GuiManager();

    bool initialize(HWND hwnd, ID3D11Device* device, ID3D11DeviceContext* context);
    void shutdown();
    void render();

private:
    Application& m_app;
    bool m_initialized = false;
};
