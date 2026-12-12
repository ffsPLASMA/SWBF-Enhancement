#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

struct IDirect3DDevice9;

// Shared runtime state between the hook modules.
namespace State
{
    inline HWND gameWindow = nullptr;          // main game window (set by the CreateWindowExA hook)
    inline IDirect3DDevice9* device = nullptr; // game's D3D9 device (set by the CreateDevice hook)
    inline volatile DWORD luaThreadId = 0;     // thread that runs the game's Lua scripts
    inline volatile bool  luaReady = false;    // Lua API resolved and hooks installed
}
