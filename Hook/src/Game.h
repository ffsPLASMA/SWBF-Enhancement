#pragma once
#include <cstdint>
#include <cstddef>

// Addresses inside Battlefront.exe (Steam "Classic 2004" build,
// SHA-256 deca98fb348310e5e3b6dd74cbffb026a612b0410442c7787d4589b9d845b772).
//
// The executable is built with ASLR, so everything is stored as an RVA (offset from the
// module base) and turned into a real address at runtime with Game::Addr().
//
// The .text section is encrypted on disk by SteamStub (v3.1) and only decrypted by the DRM stub
// right before the original entry point runs. Every address below therefore comes with the
// first bytes of the decrypted function, which serve two purposes:
//   1) Game::WaitForUnpack() polls them to know when the code is decrypted and safe to hook.
//   2) Game::VerifyAll() refuses to hook a different game build instead of crashing it.
namespace Game
{
    struct Func
    {
        const char*   name;
        uint32_t      rva;
        uint8_t       sig[8];
    };

    namespace Rva
    {
        // --- Script system -------------------------------------------------------------
        // void __cdecl RegisterScriptCallbacks(lua_State* L)
        // Registers the ~200 ScriptCB_* functions. Called once for every Lua state the game
        // creates (shell + mission), which makes it the ideal spot to add our own functions.
        constexpr Func RegisterScriptCallbacks { "RegisterScriptCallbacks", 0x1756C0, {0x55,0x8B,0xEC,0x56,0x57,0x8B,0x7D,0x08} };

        // int __cdecl luaB_print(lua_State* L) -- the retail build stripped its output.
        constexpr Func LuaPrint                { "luaB_print",              0x265AF0, {0x55,0x8B,0xEC,0x53,0x56,0x8B,0x75,0x08} };

        // int __cdecl luaB__ALERT(lua_State* L) -- receives Lua error messages; the retail build
        // forwards them to an empty function, so script errors vanish.
        constexpr Func LuaAlert                { "luaB__ALERT",             0x265990, {0x55,0x8B,0xEC,0x6A,0x00,0x6A,0x01,0xFF} };

        // LRESULT CALLBACK GameWndProc(HWND, UINT, WPARAM, LPARAM) -- main window procedure.
        // On WM_ACTIVATEAPP it stores wParam in an "app active" flag; while that flag is 0 the
        // main loop blocks in GetMessage, i.e. the game pauses when it loses focus.
        constexpr Func GameWndProc             { "GameWndProc",             0x1ED470, {0x55,0x8B,0xEC,0x8B,0x45,0x0C,0x56,0x83} };

        // --- Engine command console ("RedConsole") -------------------------------------------
        // The retail engine still contains its developer command console: a tree of command
        // directories such as "debugmenu" (invincible, unlimitedammo, framerate, rendercollision,
        // ToggleHolos, skipplayer, ...). Only the on-screen part was removed.
        // void __thiscall RedConsole::Print(const char* line)   -- every line of console output
        constexpr Func RedConsolePrint         { "RedConsole::Print",       0x27FF50, {0x55,0x8B,0xEC,0x83,0xEC,0x08,0x53,0x57} };
        // void __cdecl RedConsole_Execute(RedConsole* con, const char* commandLine)
        constexpr Func RedConsoleExecute       { "RedConsole_Execute",      0x281FD0, {0x55,0x8B,0xEC,0x81,0xEC,0x2C,0x01,0x00} };
        // void __cdecl RedConsole_Create() -- allocates the console object into the global below.
        // Dead code in the retail build (never called), so SWBFE calls it on first use.
        constexpr Func RedConsoleCreate        { "RedConsole_Create",       0x27FE20, {0x55,0x8B,0xEC,0x6A,0xFF,0x68,0x87,0xFD} };
        // RedConsole* __cdecl GetRedConsole()  ->  mov eax, [g_redConsole] ; ret
        constexpr uint32_t GetRedConsole = 0x0A5A70;

        // lua_State* __cdecl GetLuaState()  ->  mov eax, [g_luaState] ; ret
        // The game keeps a single global Lua state (created at start-up, closed with lua_close on
        // shutdown and set to NULL). We read the global's address out of this tiny getter, which
        // keeps working under ASLR. Checked separately because the operand is relocated.
        constexpr uint32_t GetLuaState = 0x18A000;

        // --- Lua 4.0.1 C API (lua_Number is float in this build) ---------------------------
        constexpr Func lua_gettop       { "lua_gettop",       0x262A20, {0x55,0x8B,0xEC,0x8B,0x4D,0x08,0x8B,0x01} };
        constexpr Func lua_settop       { "lua_settop",       0x263400, {0x55,0x8B,0xEC,0x8B,0x4D,0x0C,0x8B,0x45} };
        constexpr Func lua_tostring     { "lua_tostring",     0x2635B0, {0x55,0x8B,0xEC,0x56,0xFF,0x75,0x0C,0xFF} };
        constexpr Func lua_tonumber     { "lua_tonumber",     0x263510, {0x55,0x8B,0xEC,0x51,0x56,0xFF,0x75,0x0C} };
        constexpr Func lua_isnumber     { "lua_isnumber",     0x262AE0, {0x55,0x8B,0xEC,0xFF,0x75,0x0C,0xFF,0x75} };
        constexpr Func lua_pushnumber   { "lua_pushnumber",   0x262DE0, {0x55,0x8B,0xEC,0xF3,0x0F,0x10,0x45,0x0C} };
        constexpr Func lua_pushstring   { "lua_pushstring",   0x262E80, {0x55,0x8B,0xEC,0x8B,0x55,0x0C,0x85,0xD2} };
        constexpr Func lua_pushcclosure { "lua_pushcclosure", 0x262D30, {0xE9,0xA7,0x88,0xDA,0xFF,0xCC,0xCC,0xCC} };
        constexpr Func lua_setglobal    { "lua_setglobal",    0x2632E0, {0x55,0x8B,0xEC,0x56,0x57,0x8B,0x7D,0x08} };
        constexpr Func lua_getglobal    { "lua_getglobal",    0x2627D0, {0x55,0x8B,0xEC,0x56,0x8B,0x75,0x08,0x57} };
        constexpr Func lua_dobuffer     { "lua_dobuffer",     0x264120, {0x55,0x8B,0xEC,0xFF,0x75,0x14,0xFF,0x75} };
        constexpr Func lua_error        { "lua_error",        0x2641D0, {0x55,0x8B,0xEC,0x8B,0x45,0x0C,0x85,0xC0} };
    }

    constexpr Func kAllFuncs[] = {
        Rva::RegisterScriptCallbacks, Rva::LuaPrint, Rva::LuaAlert, Rva::GameWndProc,
        Rva::RedConsolePrint, Rva::RedConsoleExecute, Rva::RedConsoleCreate,
        Rva::lua_gettop, Rva::lua_settop, Rva::lua_tostring, Rva::lua_tonumber, Rva::lua_isnumber,
        Rva::lua_pushnumber, Rva::lua_pushstring, Rva::lua_pushcclosure, Rva::lua_setglobal,
        Rva::lua_getglobal, Rva::lua_dobuffer, Rva::lua_error,
    };

    uintptr_t Base();
    template <typename T = void*> inline T Addr(const Func& f) { return reinterpret_cast<T>(Base() + f.rva); }

    bool Matches(const Func& f);

    // The game's current global lua_State, or nullptr if there is none (or the getter was not found).
    void* GetLuaState();
    // The engine's command console object, or nullptr if it was not created (yet).
    void* GetRedConsole();
    // Blocks until SteamStub has decrypted .text (or timeoutMs elapses). Returns true on success.
    bool WaitForUnpack(unsigned timeoutMs);
    // Checks every known function signature; logs the ones that do not match.
    bool VerifyAll();
}
