// Hooks into the game's Lua 4 script system.
//  * print() writes to the SWBFE log again (the retail build discards it).
//  * New global functions (SWBFE_*) are registered in every Lua state.
//  * Every SWBFE\scripts\*.lua file is executed in every new Lua state ("autorun").
#include "Hooks.h"
#include "Game.h"
#include "Lua.h"
#include "Log.h"
#include "Config.h"
#include "State.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string>
#include <vector>
#include <algorithm>
#include <map>

#define SWBFE_VERSION "0.1.0"

namespace
{
    using RegisterScriptCallbacks_t = void(__cdecl*)(lua_State*);
    RegisterScriptCallbacks_t oRegisterScriptCallbacks = nullptr;
    lua_CFunction             oLuaPrint = nullptr;
    lua_CFunction             oLuaAlert = nullptr;

    std::wstring g_scriptsDir;

    // Every Lua state the game has open. The game runs several at once (shell/interface and the
    // mission script), and Game::GetLuaState() only returns one of them, so per-frame callbacks and
    // SWBFE_Broadcast go to all of them. States are removed again in the lua_close hook.
    std::vector<lua_State*> g_states;
    using lua_close_t = void(__cdecl*)(lua_State*);
    lua_close_t oLuaClose = nullptr;

    std::map<std::string, std::string> g_shared;   // SWBFE_SetShared / SWBFE_GetShared

    void __cdecl Hooked_lua_close(lua_State* L)
    {
        LOG("Lua state closed (L=%p)", L);
        for (size_t i = 0; i < g_states.size(); ++i)
            if (g_states[i] == L) { g_states.erase(g_states.begin() + i); break; }
        oLuaClose(L);
    }

    int RunIn(lua_State* L, const char* code, size_t len, const char* chunk)
    {
        const int top = Lua::gettop(L);
        const int rc = Lua::dobuffer(L, code, len, chunk);
        Lua::settop(L, top);
        return rc;
    }
    int          g_stateCount = 0;
    ULONGLONG    g_startTick = GetTickCount64();

    std::string JoinArgs(lua_State* L)
    {
        std::string out;
        const int n = Lua::gettop(L);
        for (int i = 1; i <= n; ++i)
        {
            if (i > 1) out += '\t';
            const char* s = Lua::tostring(L, i); // converts numbers, NULL for nil/table/function/userdata
            out += s ? s : "<non-string>";
        }
        return out;
    }

    // ---- Lua functions exposed to scripts -------------------------------------------------

    int __cdecl Hooked_print(lua_State* L)
    {
        LOG("[lua] %s", JoinArgs(L).c_str());
        return 0;
    }

    // _ALERT(msg) -- Lua routes every error message (syntax errors, runtime errors + traceback) here.
    int __cdecl Hooked_alert(lua_State* L)
    {
        const char* msg = Lua::tostring(L, 1);
        std::string text = msg ? msg : "<no message>";
        while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) text.pop_back();
        LOG("[lua error] %s", text.c_str());
        return 0;
    }

    // SWBFE_Log(...)  -- same as print, always enabled.
    int __cdecl L_SWBFE_Log(lua_State* L)
    {
        LOG("[lua] %s", JoinArgs(L).c_str());
        return 0;
    }

    // SWBFE_GetVersion() -> "0.1.0"
    int __cdecl L_SWBFE_GetVersion(lua_State* L)
    {
        Lua::pushstring(L, SWBFE_VERSION);
        return 1;
    }

    // SWBFE_GetTime() -> seconds since the game started (float)
    int __cdecl L_SWBFE_GetTime(lua_State* L)
    {
        Lua::pushnumber(L, static_cast<float>(GetTickCount64() - g_startTick) / 1000.0f);
        return 1;
    }

    // SWBFE_IsKeyDown(vk) -> 1 or nil.  Virtual-key code, e.g. 0x70 for F1.
    int __cdecl L_SWBFE_IsKeyDown(lua_State* L)
    {
        if (!Lua::isnumber(L, 1)) { Lua::error(L, "SWBFE_IsKeyDown: number expected"); return 0; }
        const int vk = static_cast<int>(Lua::tonumber(L, 1));
        if (GetAsyncKeyState(vk) & 0x8000) { Lua::pushnumber(L, 1.0f); return 1; }
        return 0; // nothing pushed = nil
    }

    // SWBFE_Exec("debugmenu.invincible" [, quiet]) -> the command's console output (e.g. "invincible = 1"),
    // 1 if it printed nothing, nil if the engine console is unavailable. quiet = don't log the output.
    int __cdecl L_SWBFE_Exec(lua_State* L)
    {
        const char* cmd = Lua::tostring(L, 1);
        if (!cmd) { Lua::error(L, "SWBFE_Exec: string expected"); return 0; }
        const bool quiet = Lua::gettop(L) >= 2 && (Lua::isnumber(L, 2) ? Lua::tonumber(L, 2) != 0 : Lua::tostring(L, 2) != nullptr);
        std::string out;
        if (!EngineConsole::Execute(cmd, &out, quiet)) return 0;
        if (out.empty()) Lua::pushnumber(L, 1.0f); else Lua::pushstring(L, out.c_str());
        return 1;
    }

    // SWBFE_ToggleFreeCam() -> 1 if toggled, nil if no match is running.
    // Use this instead of ScriptCB_Freecamera(): it switches the view and the controls together.
    int __cdecl L_SWBFE_ToggleFreeCam(lua_State* L)
    {
        if (FreeCam::Toggle()) { Lua::pushnumber(L, 1.0f); return 1; }
        return 0;
    }

    // SWBFE_ShowText(text [, seconds]) -- shows a centered message on screen (default 3 s).
    int __cdecl L_SWBFE_ShowText(lua_State* L)
    {
        const char* text = Lua::tostring(L, 1);
        const float secs = Lua::isnumber(L, 2) ? Lua::tonumber(L, 2) : 3.0f;
        DebugMenu::ShowBanner(text ? text : "", secs);
        return 0;
    }

    // SWBFE_Broadcast(code) -- runs a Lua code string in every open Lua state (including this one).
    // Needed because the mission script and the in-game interface live in different states.
    int __cdecl L_SWBFE_Broadcast(lua_State* L)
    {
        const char* code = Lua::tostring(L, 1);
        if (!code) { Lua::error(L, "SWBFE_Broadcast: string expected"); return 0; }
        const std::string copy = code;            // the argument lives in L's stack
        const std::vector<lua_State*> states = g_states;
        for (lua_State* s : states) RunIn(s, copy.c_str(), copy.size(), "=broadcast");
        return 0;
    }

    // SWBFE_IsNewestState() -> 1 if this is the most recently created Lua state that is still open.
    // During a match that is the state the game keeps running (the mission script's own state is
    // set up first), so per-match logic can run in exactly one place.
    int __cdecl L_SWBFE_IsNewestState(lua_State* L)
    {
        if (!g_states.empty() && g_states.back() == L) { Lua::pushnumber(L, 1.0f); return 1; }
        return 0;
    }

    // SWBFE_SetShared(key, value) / SWBFE_GetShared(key) -> string or nil.
    // A small string store shared by all Lua states (they cannot see each other's variables).
    int __cdecl L_SWBFE_SetShared(lua_State* L)
    {
        const char* k = Lua::tostring(L, 1);
        const char* v = Lua::tostring(L, 2);
        if (!k) { Lua::error(L, "SWBFE_SetShared: key expected"); return 0; }
        if (v) g_shared[k] = v; else g_shared.erase(k);
        return 0;
    }

    int __cdecl L_SWBFE_GetShared(lua_State* L)
    {
        const char* k = Lua::tostring(L, 1);
        if (!k) return 0;
        auto it = g_shared.find(k);
        if (it == g_shared.end()) return 0;
        Lua::pushstring(L, it->second.c_str());
        return 1;
    }

    // Internal: used by the debug menu to collect entry labels.
    int __cdecl L_SWBFE__MenuItem(lua_State* L)
    {
        DebugMenu::AddItem(Lua::tostring(L, 1));
        return 0;
    }

    void RegisterSwbfeFunctions(lua_State* L)
    {
        Lua::Register(L, "SWBFE__MenuItem",  L_SWBFE__MenuItem);
        Lua::Register(L, "SWBFE_Exec",       L_SWBFE_Exec);
        Lua::Register(L, "SWBFE_Log",        L_SWBFE_Log);
        Lua::Register(L, "SWBFE_GetVersion", L_SWBFE_GetVersion);
        Lua::Register(L, "SWBFE_GetTime",    L_SWBFE_GetTime);
        Lua::Register(L, "SWBFE_IsKeyDown",  L_SWBFE_IsKeyDown);
        Lua::Register(L, "SWBFE_ToggleFreeCam", L_SWBFE_ToggleFreeCam);
        Lua::Register(L, "SWBFE_ShowText",   L_SWBFE_ShowText);
        Lua::Register(L, "SWBFE_Broadcast",  L_SWBFE_Broadcast);
        Lua::Register(L, "SWBFE_IsNewestState", L_SWBFE_IsNewestState);
        Lua::Register(L, "SWBFE_SetShared",  L_SWBFE_SetShared);
        Lua::Register(L, "SWBFE_GetShared",  L_SWBFE_GetShared);
        Units::Register(L);
        Props::Register(L);
    }

    void RunAutorunScripts(lua_State* L)
    {
        WIN32_FIND_DATAW fd;
        HANDLE find = FindFirstFileW((g_scriptsDir + L"\\*.lua").c_str(), &fd);
        if (find == INVALID_HANDLE_VALUE) return;
        do
        {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            const std::wstring path = g_scriptsDir + L"\\" + fd.cFileName;
            HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
            if (f == INVALID_HANDLE_VALUE) continue;
            DWORD size = GetFileSize(f, nullptr), read = 0;
            std::vector<char> buf(size + 1, '\0');
            ReadFile(f, buf.data(), size, &read, nullptr);
            CloseHandle(f);

            char name[MAX_PATH];
            WideCharToMultiByte(CP_ACP, 0, fd.cFileName, -1, name, sizeof(name), nullptr, nullptr);
            const int top = Lua::gettop(L);
            const int rc = Lua::dobuffer(L, buf.data(), read, name);
            Lua::settop(L, top); // drop any return values
            LOG("Autorun %s -> %s", name, rc == 0 ? "ok" : "error (see log above)");
        } while (FindNextFileW(find, &fd));
        FindClose(find);
    }

    // ---- Detours -----------------------------------------------------------------------------

    void __cdecl Hooked_RegisterScriptCallbacks(lua_State* L)
    {
        oRegisterScriptCallbacks(L); // let the game register its ScriptCB_* functions first
        State::luaThreadId = GetCurrentThreadId();

        ++g_stateCount;
        if (std::find(g_states.begin(), g_states.end(), L) == g_states.end()) g_states.push_back(L);
        LOG("Lua state #%d initialised (L=%p)", g_stateCount, L);

        RegisterSwbfeFunctions(L);
        if (Config::Get().autorunScripts) RunAutorunScripts(L);
    }
}

bool Hooks::InstallLuaHooks(const std::wstring& swbfeDir)
{
    g_scriptsDir = swbfeDir + L"\\scripts";
    Lua::Resolve();

    bool ok = CreateAndEnableHook(Game::Addr(Game::Rva::RegisterScriptCallbacks),
                                  reinterpret_cast<void*>(&Hooked_RegisterScriptCallbacks),
                                  reinterpret_cast<void**>(&oRegisterScriptCallbacks), "RegisterScriptCallbacks");
    if (Config::Get().luaPrint)
        ok &= CreateAndEnableHook(Game::Addr(Game::Rva::LuaPrint), reinterpret_cast<void*>(&Hooked_print),
                                  reinterpret_cast<void**>(&oLuaPrint), "luaB_print");
    ok &= CreateAndEnableHook(Game::Addr(Game::Rva::lua_close), reinterpret_cast<void*>(&Hooked_lua_close),
                              reinterpret_cast<void**>(&oLuaClose), "lua_close");
    ok &= CreateAndEnableHook(Game::Addr(Game::Rva::LuaAlert), reinterpret_cast<void*>(&Hooked_alert),
                              reinterpret_cast<void**>(&oLuaAlert), "luaB__ALERT");
    State::luaReady = true;
    return ok;
}

bool LuaUpdate::RunInNewest(const char* code, size_t len, const char* chunk)
{
    if (!State::luaReady || g_states.empty() || GetCurrentThreadId() != State::luaThreadId) return false;
    RunIn(g_states.back(), code, len, chunk);
    return true;
}

void LuaUpdate::Tick()
{
    static ULONGLONG last = 0;
    const ULONGLONG now = GetTickCount64();
    if (now - last < 100) return;
    last = now;
    if (!State::luaReady || GetCurrentThreadId() != State::luaThreadId) return;

    // Calls SWBFE_OnUpdate() in every open state; a state whose callback fails 5 times in a row is skipped.
    static std::vector<std::pair<lua_State*, int>> errors;
    static const char kCode[] = "if SWBFE_OnUpdate then SWBFE_OnUpdate() end";
    const std::vector<lua_State*> states = g_states;
    for (lua_State* L : states)
    {
        int* err = nullptr;
        for (auto& e : errors) if (e.first == L) err = &e.second;
        if (!err) { errors.emplace_back(L, 0); err = &errors.back().second; }
        if (*err >= 5) continue;
        if (RunIn(L, kCode, sizeof(kCode) - 1, "=SWBFE_OnUpdate") == 0) { *err = 0; continue; }
        if (++*err >= 5) LOG("SWBFE_OnUpdate failed 5 times in a row in state %p - stopped calling it there", L);
    }
    // Forget error counts of closed states (their address may be reused by a new state).
    for (size_t i = 0; i < errors.size();)
        if (std::find(g_states.begin(), g_states.end(), errors[i].first) == g_states.end()) errors.erase(errors.begin() + i);
        else ++i;
}
