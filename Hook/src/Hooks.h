#pragma once
#include <string>

namespace Hooks
{
    // System-DLL hooks: safe to install right away (not affected by SteamStub).
    bool InstallWindowHooks();
    bool InstallD3D9Hooks();

    // Game-code hooks: install only after Game::WaitForUnpack() succeeded.
    bool InstallLuaHooks(const std::wstring& swbfeDir);
    bool InstallGameWindowHooks();
    bool InstallEngineConsoleHooks();
    bool InstallFreeCamHooks();
}

struct IDirect3DDevice9;

// Overlay menu whose entries are defined in Lua (SWBFE_Menu). See DebugMenu.cpp.
namespace DebugMenu
{
    void OnPresent(IDirect3DDevice9* dev); // game thread, once per frame
    void OnLostDevice();
    void OnResetDevice();
    void AddItem(const char* label);       // used by the SWBFE__MenuItem Lua function
    void ShowBanner(const char* text, float seconds); // SWBFE_ShowText: centered on-screen message
}

// Free camera keyboard keys and toggle hotkey (see FreeCam.cpp).
namespace FreeCam
{
    void OnPresent();   // game thread, once per frame
    // Toggles the free camera properly (controls and view together). Game thread only.
    // Returns false if there is no match running.
    bool Toggle();
}

// The engine's own developer command console (see Game.h, RedConsole).
namespace EngineConsole
{
    // Runs a command line such as "debugmenu.invincible" or "debugmenu" (lists a directory).
    // Must be called on the game thread. Output arrives through the Print hook as "[engine] ...".
    // If output is given, the command's console output is also collected there (quiet = don't log it).
    bool Execute(const char* commandLine, std::string* output = nullptr, bool quiet = false);
}

// Calls the Lua global SWBFE_OnUpdate() about 10 times a second (game thread, from Present).
namespace LuaUpdate
{
    void Tick();
}

// Interactive Lua console: lines typed into the console window are executed in the game's Lua state.
namespace LuaConsole
{
    void StartInputThread();   // call after the log console exists
    void Pump();               // call on the game thread once per frame (from the Present hook)
}

// Small helper around MinHook. Creates and enables a hook, logs failures.
bool CreateAndEnableHook(void* target, void* detour, void** original, const char* name);

struct lua_State;
namespace Units
{
    // Registers SWBFE_CharList, SWBFE_GetPos, SWBFE_SetPos, ... (Units.cpp) in a Lua state.
    void Register(lua_State* L);
}
