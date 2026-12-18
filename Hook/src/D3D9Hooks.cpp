// Direct3D 9 hooks: Direct3DCreate9 -> IDirect3D9::CreateDevice -> IDirect3DDevice9::{EndScene, Present, Reset}.
// This is the place to add an in-game overlay (e.g. Dear ImGui with its DX9 + Win32 backends):
//   * initialise it in OnDeviceCreated()
//   * draw it in OnEndScene()
//   * call ImGui_ImplDX9_InvalidateDeviceObjects / CreateDeviceObjects around Reset.
#include "Hooks.h"
#include "Config.h"
#include "Log.h"
#include "State.h"
#include <d3d9.h>
#include <cstdio>
#include <string>

namespace
{
    // vtable indices
    constexpr int kIdx_D3D9_CreateDevice = 16;
    constexpr int kIdx_Device_Reset      = 16;
    constexpr int kIdx_Device_Present    = 17;
    constexpr int kIdx_Device_EndScene   = 42;

    using Direct3DCreate9_t = IDirect3D9*(WINAPI*)(UINT);
    using CreateDevice_t    = HRESULT(STDMETHODCALLTYPE*)(IDirect3D9*, UINT, D3DDEVTYPE, HWND, DWORD, D3DPRESENT_PARAMETERS*, IDirect3DDevice9**);
    using Reset_t           = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*);
    using Present_t         = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*);
    using EndScene_t        = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*);

    Direct3DCreate9_t oDirect3DCreate9 = nullptr;
    CreateDevice_t    oCreateDevice    = nullptr;
    Reset_t           oReset           = nullptr;
    Present_t         oPresent         = nullptr;
    EndScene_t        oEndScene        = nullptr;

    void* VFunc(void* obj, int index) { return (*reinterpret_cast<void***>(obj))[index]; }

    // ---- extension points ---------------------------------------------------------------------

    void OnDeviceCreated(IDirect3DDevice9* dev, const D3DPRESENT_PARAMETERS& pp)
    {
        LOG("D3D9 device created: %p  %ux%u  windowed=%d  refresh=%u", dev,
            pp.BackBufferWidth, pp.BackBufferHeight, pp.Windowed, pp.FullScreen_RefreshRateInHz);
    }

    void OnEndScene(IDirect3DDevice9* /*dev*/)
    {
        // Draw overlays here. Called for every EndScene the game issues (may be >1 per frame).
    }

    void OnPresent()
    {
        static ULONGLONG lastTick = GetTickCount64();
        static unsigned frames = 0;
        ++frames;
        const ULONGLONG now = GetTickCount64();
        if (now - lastTick < 1000) return;

        const float fps = frames * 1000.0f / static_cast<float>(now - lastTick);
        frames = 0;
        lastTick = now;

        if (Config::Get().showFpsInTitle && State::gameWindow)
        {
            const std::string& custom = Config::Get().windowTitle;
            char title[256];
            snprintf(title, sizeof(title), "%s | %.0f FPS", custom.empty() ? "Star Wars Battlefront" : custom.c_str(), fps);
            SetWindowTextA(State::gameWindow, title);
        }
    }

    // ---- detours --------------------------------------------------------------------------------

    HRESULT STDMETHODCALLTYPE Hooked_EndScene(IDirect3DDevice9* dev)
    {
        OnEndScene(dev);
        return oEndScene(dev);
    }

    HRESULT STDMETHODCALLTYPE Hooked_Present(IDirect3DDevice9* dev, const RECT* src, const RECT* dst, HWND wnd, const RGNDATA* dirty)
    {
        OnPresent();
        LuaConsole::Pump();
        FreeCam::OnPresent();
        Events::OnPresent();
        LuaUpdate::Tick();
        DebugMenu::OnPresent(dev);
        return oPresent(dev, src, dst, wnd, dirty);
    }

    HRESULT STDMETHODCALLTYPE Hooked_Reset(IDirect3DDevice9* dev, D3DPRESENT_PARAMETERS* pp)
    {
        // Release overlay resources here (D3DPOOL_DEFAULT) before the reset.
        DebugMenu::OnLostDevice();
        HRESULT hr = oReset(dev, pp);
        if (SUCCEEDED(hr)) DebugMenu::OnResetDevice();
        LOG("D3D9 Reset -> 0x%08X (%ux%u windowed=%d)", static_cast<unsigned>(hr), pp->BackBufferWidth, pp->BackBufferHeight, pp->Windowed);
        // Recreate overlay resources here.
        return hr;
    }

    HRESULT STDMETHODCALLTYPE Hooked_CreateDevice(IDirect3D9* d3d, UINT adapter, D3DDEVTYPE type, HWND focus, DWORD flags,
                                                  D3DPRESENT_PARAMETERS* pp, IDirect3DDevice9** out)
    {
        HRESULT hr = oCreateDevice(d3d, adapter, type, focus, flags, pp, out);
        if (FAILED(hr) || !out || !*out)
        {
            LOG("CreateDevice failed: 0x%08X", static_cast<unsigned>(hr));
            return hr;
        }

        IDirect3DDevice9* dev = *out;
        State::device = dev;
        if (!State::gameWindow) State::gameWindow = focus;

        static bool hooked = false;
        if (!hooked)
        {
            hooked = true;
            CreateAndEnableHook(VFunc(dev, kIdx_Device_EndScene), reinterpret_cast<void*>(&Hooked_EndScene), reinterpret_cast<void**>(&oEndScene), "IDirect3DDevice9::EndScene");
            CreateAndEnableHook(VFunc(dev, kIdx_Device_Present),  reinterpret_cast<void*>(&Hooked_Present),  reinterpret_cast<void**>(&oPresent),  "IDirect3DDevice9::Present");
            CreateAndEnableHook(VFunc(dev, kIdx_Device_Reset),    reinterpret_cast<void*>(&Hooked_Reset),    reinterpret_cast<void**>(&oReset),    "IDirect3DDevice9::Reset");
        }
        OnDeviceCreated(dev, *pp);
        return hr;
    }

    IDirect3D9* WINAPI Hooked_Direct3DCreate9(UINT sdk)
    {
        IDirect3D9* d3d = oDirect3DCreate9(sdk);
        static bool hooked = false;
        if (d3d && !hooked)
        {
            hooked = true;
            CreateAndEnableHook(VFunc(d3d, kIdx_D3D9_CreateDevice), reinterpret_cast<void*>(&Hooked_CreateDevice),
                                reinterpret_cast<void**>(&oCreateDevice), "IDirect3D9::CreateDevice");
        }
        return d3d;
    }
}

bool Hooks::InstallD3D9Hooks()
{
    // d3d9.dll is a static import of Battlefront.exe, so it is already mapped; LoadLibrary just takes a reference.
    HMODULE d3d9 = LoadLibraryW(L"d3d9.dll");
    void* target = d3d9 ? reinterpret_cast<void*>(GetProcAddress(d3d9, "Direct3DCreate9")) : nullptr;
    if (!target) { LOG("Direct3DCreate9 not found"); return false; }
    return CreateAndEnableHook(target, reinterpret_cast<void*>(&Hooked_Direct3DCreate9),
                               reinterpret_cast<void**>(&oDirect3DCreate9), "d3d9!Direct3DCreate9");
}
