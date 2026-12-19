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
        // int __cdecl ScriptCB_DoConsoleCmd(lua_State*) -- used by the shipped "Fake Console" screen
        // (ifs_fakeconsole in common.lvl). Hooked so the engine console exists before it runs.
        constexpr Func DoConsoleCmd            { "ScriptCB_DoConsoleCmd",   0x17B2E0, {0x55,0x8B,0xEC,0x81,0xEC,0x20,0x01,0x00} };

        // Free camera (class FreeCamera). Tiny thiscall getters "is button N held" on the per-controller
        // input block; only the free camera calls them. On PC nothing feeds these buttons, so up/down and
        // the speed changes never fire. SWBFE hooks them to add keyboard keys (see FreeCam.cpp).
        constexpr Func FreeCamUp         { "FreeCam::Up",         0x13E550, {0xF3,0x0F,0x10,0x81,0xB0,0x00,0x00,0x00} };
        constexpr Func FreeCamDown       { "FreeCam::Down",       0x13E4B0, {0xF3,0x0F,0x10,0x81,0xB4,0x00,0x00,0x00} };
        constexpr Func FreeCamMoveFaster { "FreeCam::MoveFaster", 0x13E4D0, {0xF3,0x0F,0x10,0x81,0xC0,0x00,0x00,0x00} };
        constexpr Func FreeCamMoveSlower { "FreeCam::MoveSlower", 0x13E4F0, {0xF3,0x0F,0x10,0x81,0xC8,0x00,0x00,0x00} };
        constexpr Func FreeCamTurnFaster { "FreeCam::TurnFaster", 0x13E510, {0xF3,0x0F,0x10,0x81,0xC4,0x00,0x00,0x00} };
        constexpr Func FreeCamTurnSlower { "FreeCam::TurnSlower", 0x13E530, {0xF3,0x0F,0x10,0x81,0xCC,0x00,0x00,0x00} };
        // void __cdecl SetFreeCameraView(bool on): switches viewport 0 of the camera manager between the
        // follow camera and the FreeCamera. The player controller's toggle (behind ScriptCB_Freecamera)
        // only calls it while the pause menu is open, so toggling during play changes the controls but
        // not the view, and turning it off after leaving the pause menu never switches the view back.
        constexpr Func SetFreeCameraView { "SetFreeCameraView",   0x142D90, {0x55,0x8B,0xEC,0x53,0x8A,0x5D,0x08,0x38} };
        // void __thiscall Character::OnDeath() -- called by the soldier's death code (0x4C2310) for the
        // character that owned it. Reads the killer from the health object's last-damage record and
        // posts the "killed / teamkill / suicide / died" HUD message. Hooked for the Lua death event.
        constexpr Func CharacterOnDeath  { "Character::OnDeath",  0x09B360, {0x55,0x8B,0xEC,0x83,0xEC,0x0C,0x57,0x8B} };
        // void __thiscall Health::ApplyDamage(const DamageDesc* d, int flags, float scale, void*, void*)
        // `this` is the health object at game object +8. d+0 = attacker Character*, d+4 = attacker team,
        // d+0x10 = base damage, d+0x14 + armorType*4 = per-armour multipliers. Damage = base * scale,
        // times the team-damage factor below for friendly fire. Hooked for damage multipliers (Props.cpp).
        constexpr Func HealthApplyDamage { "Health::ApplyDamage", 0x0C71A0, {0x55,0x8B,0xEC,0x83,0xEC,0x10,0x53,0x56} };
        constexpr Func ModelSetBoneScale { "Model::SetBoneScale", 0x308640, {0x55,0x8B,0xEC,0xFF,0x75,0x08,0xE8,0x3D} };
        constexpr Func FindEntityClass   { "FindEntityClass", 0x0CCE30, {0x55,0x8B,0xEC,0x51,0x56,0xB9,0x5C,0xE5} };
        constexpr Func LoadDataFile      { "LoadDataFile", 0x16B430, {0x55,0x8B,0xEC,0x83,0xEC,0x4C,0x53,0x56} };
        constexpr uint32_t EntityPool        = 0x5AC0B8; // [+0x38] used, [+0x34] capacity (0x4B8190 = IsFull)
        constexpr uint32_t SoldierClassVtbl  = 0x416788; // EntitySoldierClass vtable (RTTI-checked)
        constexpr uint32_t TeamDamageFactor  = 0x477C64; // float, friendly-fire damage multiplier
        constexpr uint32_t GravityNeg        = 0x414520; // float -9.8 (.rdata), read by soldier/ordnance physics
        constexpr uint32_t GravityPos        = 0x414514; // float +9.8 (.rdata)
        constexpr uint32_t BonusMasks        = 0x58A2FC; // uint32 per team, GC bonus bits
        constexpr uint32_t FreeCameraViewOn  = 0x4E6D5B; // bool, last value passed to SetFreeCameraView
        constexpr uint32_t CameraManager     = 0x4A1F80; // CameraManager* (null outside a match)
        constexpr uint32_t PlayerControllers = 0x47A6FC; // PlayerController[] (0x24 bytes each), +0x19 = free cam on

        // bool g_isFinalBuild (.data, initialised to 1). When set, the engine defines the Lua global
        // gFinalBuild = 1 for the shell and the game, and the pause menu hides its "Fake Console"
        // and "Free Cam" entries. Clearing it before the scripts start restores both entries.
        constexpr uint32_t FinalBuildFlag = 0x4776CC;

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
        constexpr Func lua_close        { "lua_close",        0x2642E0, {0x55,0x8B,0xEC,0x56,0x8B,0x75,0x08,0x6A} };
    }

    constexpr Func kAllFuncs[] = {
        Rva::RegisterScriptCallbacks, Rva::LuaPrint, Rva::LuaAlert, Rva::GameWndProc,
        Rva::RedConsolePrint, Rva::RedConsoleExecute, Rva::RedConsoleCreate, Rva::DoConsoleCmd,
        Rva::FreeCamUp, Rva::FreeCamDown, Rva::FreeCamMoveFaster, Rva::FreeCamMoveSlower,
        Rva::FreeCamTurnFaster, Rva::FreeCamTurnSlower, Rva::SetFreeCameraView, Rva::CharacterOnDeath, Rva::HealthApplyDamage, Rva::ModelSetBoneScale, Rva::FindEntityClass, Rva::LoadDataFile,
        Rva::lua_gettop, Rva::lua_settop, Rva::lua_tostring, Rva::lua_tonumber, Rva::lua_isnumber,
        Rva::lua_pushnumber, Rva::lua_pushstring, Rva::lua_pushcclosure, Rva::lua_setglobal,
        Rva::lua_getglobal, Rva::lua_dobuffer, Rva::lua_error, Rva::lua_close,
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
