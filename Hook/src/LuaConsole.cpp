// Interactive Lua console.
//
// A background thread reads lines from the console window and queues them. The queue is drained
// on the game's own thread (from the D3D9 Present hook), because the Lua VM is not thread-safe:
// running code from the input thread would corrupt the state.
//
// Input syntax:
//   <lua code>        executed as a chunk, e.g.   ScriptCB_SetAmbientMusic("...")
//   =<expression>     shortcut for print(<expression>), e.g.   =SWBFE_GetTime()
//   /<command>        engine console command, e.g.   /debugmenu.invincible   or   /debugmenu  (list)
#include "Hooks.h"
#include "Game.h"
#include "Lua.h"
#include "Log.h"
#include "State.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <deque>
#include <mutex>
#include <string>

namespace
{
    std::mutex              g_lock;
    std::deque<std::string> g_queue;

    DWORD WINAPI InputThread(LPVOID)
    {
        HANDLE in = CreateFileW(L"CONIN$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                nullptr, OPEN_EXISTING, 0, nullptr);
        if (in == INVALID_HANDLE_VALUE) { LOG("Lua console: no console input available"); return 1; }

        DWORD mode = 0;
        GetConsoleMode(in, &mode);
        SetConsoleMode(in, mode | ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT | ENABLE_PROCESSED_INPUT);

        std::string line;
        char buf[1024];
        DWORD read = 0;
        while (ReadConsoleA(in, buf, sizeof(buf), &read, nullptr) && read > 0)
        {
            line.append(buf, read);
            size_t nl;
            while ((nl = line.find('\n')) != std::string::npos)
            {
                std::string cmd = line.substr(0, nl);
                line.erase(0, nl + 1);
                while (!cmd.empty() && (cmd.back() == '\r' || cmd.back() == ' ')) cmd.pop_back();
                if (cmd.empty()) continue;

                std::lock_guard<std::mutex> guard(g_lock);
                g_queue.push_back(std::move(cmd));
            }
        }
        CloseHandle(in);
        return 0;
    }

    void Execute(lua_State* L, const std::string& input)
    {
        std::string code = input;
        if (code[0] == '=') code = "print(" + code.substr(1) + ")";

        LOG("> %s", input.c_str());
        const int top = Lua::gettop(L);
        const int rc = Lua::dobuffer(L, code.c_str(), code.size(), "=console");
        Lua::settop(L, top);
        if (rc != 0) LOG("(error %d - details above)", rc); // _ALERT hook logs the message itself
    }
}

void LuaConsole::StartInputThread()
{
    if (HANDLE t = CreateThread(nullptr, 0, InputThread, nullptr, 0, nullptr)) CloseHandle(t);
    LOG("Lua console ready: type Lua code and press Enter (=expr prints a value, /cmd runs an engine command, /debugmenu lists debug commands).");
}

void LuaConsole::Pump()
{
    if (!State::luaReady || !State::luaThreadId) return;
    if (GetCurrentThreadId() != State::luaThreadId)
    {
        static bool warned = false;
        if (!warned) { warned = true; LOG("Lua console: rendering and Lua run on different threads; console input disabled"); }
        return;
    }

    std::deque<std::string> pending;
    {
        std::lock_guard<std::mutex> guard(g_lock);
        if (g_queue.empty()) return;
        pending.swap(g_queue);
    }

    lua_State* L = static_cast<lua_State*>(Game::GetLuaState());
    if (!L)
    {
        LOG("Lua console: no active Lua state right now, %u command(s) dropped", static_cast<unsigned>(pending.size()));
        return;
    }
    for (const std::string& cmd : pending)
    {
        if (cmd[0] == '/')
        {
            LOG("> %s", cmd.c_str());
            EngineConsole::Execute(cmd.c_str() + 1);
        }
        else
            Execute(L, cmd);
    }
}
