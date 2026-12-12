// Brings back the engine's developer command console ("RedConsole").
//
// The retail game still creates the console object and its command tree (e.g. the "debugmenu"
// directory with invincible, unlimitedammo, framerate, rendercollision, ToggleHolos, skipplayer...),
// but nothing displays its output or lets you type into it. SWBFE:
//   * hooks RedConsole::Print and mirrors every line into the SWBFE log/console as "[engine] ..."
//   * executes command lines through RedConsole_Execute (from the SWBFE console with a leading '/',
//     or from Lua with SWBFE_Exec("...")).
#include "Hooks.h"
#include "Game.h"
#include "Log.h"
#include "State.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string>

namespace
{
    using Print_t   = void(__thiscall*)(void* console, const char* line);
    using Execute_t = void(__cdecl*)(void* console, const char* commandLine);

    Print_t oPrint = nullptr;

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
            LOG("[engine] %s", text.c_str());
        }
        oPrint(console, line);
    }
}

bool EngineConsole::Execute(const char* commandLine)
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
    Game::Addr<Execute_t>(Game::Rva::RedConsoleExecute)(console, buf.data());
    return true;
}

bool Hooks::InstallEngineConsoleHooks()
{
    return CreateAndEnableHook(Game::Addr(Game::Rva::RedConsolePrint), reinterpret_cast<void*>(&Hooked_Print),
                               reinterpret_cast<void**>(&oPrint), "RedConsole::Print");
}
