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
    // Runs a chunk in the newest open Lua state (during a match, the one that keeps running).
    // Game thread only. Returns false if there is no state.
    bool RunInNewest(const char* code, size_t len, const char* chunk);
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

    struct CharSnap
    {
        int   team;
        int   alive;      // has a body with health > 0
        float hp, maxHp;
        float pos[3];
        int   attacker;   // index of the last character that damaged it, or -1
    };
    int  Count();                               // character slots (0 outside a match)
    int  IndexOf(const void* character);        // Character* -> index, or -1
    int  IndexOfEntity(const void* entity);     // game object (soldier/vehicle) -> index of its controller, or -1
    void* EntityOf(int index);                  // game object the character controls, or nullptr
    void* UnitOf(int index);                    // Controllable* of the character, or nullptr
    bool Snapshot(int index, CharSnap* out);    // false if the slot is unused
}

// Game events for Lua (Events.cpp): spawn, death (with killer), damage.
namespace Events
{
    bool Install();     // hooks Character::OnDeath
    void OnPresent();   // game thread, every frame: detects spawns/damage, delivers queued events
}

// Crash handler (Crash.cpp): on an unhandled exception writes a report to the log
// (exception, registers, call stack, recent SWBFE activity) and a minidump to SWBFE\crashes.
namespace Crash
{
    void Install(const std::wstring& swbfeDir);
    // Records what SWBFE is doing (kept in a small ring, shown in the crash report).
    void Breadcrumb(const char* kind, const char* name, const char* text = nullptr, size_t len = 0);
    void EnterLua();
    void LeaveLua();
}

// Character/world properties (Props.cpp): bonuses, scale, damage multipliers, gravity.
namespace Props
{
    bool Install();                 // hooks Health::ApplyDamage
    void Register(lua_State* L);
}
