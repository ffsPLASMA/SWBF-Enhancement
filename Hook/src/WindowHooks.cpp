// Hooks user32!CreateWindowExA to catch the game's main window
// (class "Star Wars Battlefront") and apply window tweaks from SWBFE.ini.
#include "Hooks.h"
#include "Config.h"
#include "Log.h"
#include "State.h"
#include "Game.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstring>

namespace
{
    constexpr char kGameWindowClass[] = "Star Wars Battlefront";

    using CreateWindowExA_t = HWND(WINAPI*)(DWORD, LPCSTR, LPCSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);
    CreateWindowExA_t oCreateWindowExA = nullptr;

    bool IsGameWindowClass(LPCSTR cls)
    {
        // Class may be an atom (MAKEINTATOM) instead of a string.
        return cls && HIWORD(reinterpret_cast<uintptr_t>(cls)) != 0 && std::strcmp(cls, kGameWindowClass) == 0;
    }

    HWND WINAPI Hooked_CreateWindowExA(DWORD exStyle, LPCSTR cls, LPCSTR title, DWORD style, int x, int y, int w, int h,
                                       HWND parent, HMENU menu, HINSTANCE inst, LPVOID param)
    {
        const bool isGame = !State::gameWindow && IsGameWindowClass(cls);
        const Config& cfg = Config::Get();

        if (isGame)
        {
            if (!cfg.windowTitle.empty()) title = cfg.windowTitle.c_str();
            if (cfg.borderless)
            {
                style &= ~(WS_CAPTION | WS_THICKFRAME | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX);
                style |= WS_POPUP;
                exStyle &= ~(WS_EX_WINDOWEDGE | WS_EX_CLIENTEDGE | WS_EX_DLGMODALFRAME);
            }
        }

        HWND hwnd = oCreateWindowExA(exStyle, cls, title, style, x, y, w, h, parent, menu, inst, param);

        if (isGame && hwnd)
        {
            State::gameWindow = hwnd;
            LOG("Game window created: %p (%dx%d, style 0x%08X)", hwnd, w, h, style);
        }
        return hwnd;
    }
}

namespace
{
    WNDPROC oGameWndProc = nullptr;

    LRESULT CALLBACK Hooked_GameWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
    {
        // Pretend the game never loses activation so its main loop keeps running.
        if (msg == WM_ACTIVATEAPP && wp == FALSE && Config::Get().runInBackground)
            return 0;
        return oGameWndProc(hwnd, msg, wp, lp);
    }
}

bool Hooks::InstallGameWindowHooks()
{
    if (!Config::Get().runInBackground) return true;
    return CreateAndEnableHook(Game::Addr(Game::Rva::GameWndProc), reinterpret_cast<void*>(&Hooked_GameWndProc),
                               reinterpret_cast<void**>(&oGameWndProc), "GameWndProc");
}

bool Hooks::InstallWindowHooks()
{
    void* target = reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "CreateWindowExA"));
    if (!target) { LOG("CreateWindowExA not found"); return false; }
    return CreateAndEnableHook(target, reinterpret_cast<void*>(&Hooked_CreateWindowExA),
                               reinterpret_cast<void**>(&oCreateWindowExA), "user32!CreateWindowExA");
}
