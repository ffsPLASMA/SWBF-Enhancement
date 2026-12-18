// Brings back the engine's developer command console ("RedConsole").
//
// The retail game still creates the console object and its command tree (e.g. the "debugmenu"
// directory with invincible, unlimitedammo, framerate, rendercollision, ToggleHolos, skipplayer...),
// but nothing displays its output or lets you type into it. SWBFE:
//   * hooks RedConsole::Print and sends every line to the SWBFE log/console as "[engine] ..." instead
//     (the original would refresh the hidden on-screen console, which crashes after a map change)
//   * executes command lines through RedConsole_Execute (from the SWBFE console with a leading '/',
//     or from Lua with SWBFE_Exec("...")).
#include "Hooks.h"
#include "Game.h"
#include "Log.h"
#include "State.h"
#include "Config.h"
#include "Lua.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string>

namespace
{
    using Print_t   = void(__thiscall*)(void* console, const char* line);
    using Execute_t = void(__cdecl*)(void* console, const char* commandLine);

    Print_t oPrint = nullptr;

    std::string* g_capture = nullptr;   // collects output while EngineConsole::Execute runs
    bool         g_quiet   = false;     // don't log output while capturing

    using Create_t = void(__cdecl*)();

    // Kept in its own function: SEH (__try) cannot share a function with C++ objects that need unwinding.
    bool CallCreateGuarded()
    {
#ifdef _MSC_VER
        __try { Game::Addr<Create_t>(Game::Rva::RedConsoleCreate)(); return true; }
        __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
#else
        Game::Addr<Create_t>(Game::Rva::RedConsoleCreate)();
        return true;
#endif
    }

    void* EnsureConsole()
    {
        void* console = Game::GetRedConsole();
        if (console) return console;

        static bool tried = false;
        if (tried) return nullptr;
        tried = true;

        LOG("Creating the engine console (not created by the retail game)...");
        if (!CallCreateGuarded()) { LOG("Creating the engine console crashed - engine commands unavailable"); return nullptr; }
        console = Game::GetRedConsole();
        LOG(console ? "Engine console created at %p" : "Engine console creation returned nothing (%p)", console);
        return console;
    }

    // __fastcall with a dummy EDX is the usual way to detour a __thiscall member function.
    void __fastcall Hooked_Print(void* console, void* /*edx*/, const char* line)
    {
        if (line && *line)
        {
            std::string text = line;
            while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) text.pop_back();
            if (g_capture) { if (!g_capture->empty()) *g_capture += '\n'; *g_capture += text; }
            if (!g_quiet) LOG("[engine] %s", text.c_str());
        }
        // The original is deliberately NOT called. It stores the line in the console's 12-line buffer
        // and then refreshes the console's on-screen text objects (0x67FDB0 -> 0x680060 -> 0x6A3EE0).
        // Retail never shows that display, and after a map change its text objects are stale: the
        // refresh then writes through a garbage pointer (crash at Battlefront.exe+0x6C0A8, seen
        // 2026-12-18 after "debugmenu.invincible"). Nothing in the game reads the buffer back.
        (void)console;
    }
}

bool EngineConsole::Execute(const char* commandLine, std::string* output, bool quiet)
{
    if (State::luaThreadId && GetCurrentThreadId() != State::luaThreadId)
    {
        LOG("EngineConsole::Execute called off the game thread - ignored");
        return false;
    }
    void* console = EnsureConsole();
    if (!console) return false;
    // The engine tokenises the line in place on a copy, but pass a writable buffer to be safe.
    std::string buf = commandLine;
    Crash::Breadcrumb("engine command", commandLine);
    g_capture = output;
    g_quiet = quiet && output;
    Game::Addr<Execute_t>(Game::Rva::RedConsoleExecute)(console, buf.data());
    g_capture = nullptr;
    g_quiet = false;
    return true;
}

namespace
{
    lua_CFunction oDoConsoleCmd = nullptr;

    // The shipped Fake Console screen calls this; make sure the console object exists first
    // (the retail game never creates it, and the engine would dereference NULL).
    int __cdecl Hooked_DoConsoleCmd(lua_State* L)
    {
        if (!EnsureConsole()) return 0;
        return oDoConsoleCmd(L);
    }
}

bool Hooks::InstallEngineConsoleHooks()
{
    if (Config::Get().devMenus)
    {
        uint8_t* flag = reinterpret_cast<uint8_t*>(Game::Base() + Game::Rva::FinalBuildFlag);
        if (*flag == 1) { *flag = 0; LOG("Developer menus enabled (gFinalBuild cleared)"); }
        else LOG("FinalBuild flag has unexpected value %u - left alone", *flag);
    }
    CreateAndEnableHook(Game::Addr(Game::Rva::DoConsoleCmd), reinterpret_cast<void*>(&Hooked_DoConsoleCmd),
                        reinterpret_cast<void**>(&oDoConsoleCmd), "ScriptCB_DoConsoleCmd");
    return CreateAndEnableHook(Game::Addr(Game::Rva::RedConsolePrint), reinterpret_cast<void*>(&Hooked_Print),
                               reinterpret_cast<void**>(&oPrint), "RedConsole::Print");
}
