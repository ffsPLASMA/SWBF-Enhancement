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

#define SWBFE_VERSION "0.1.0"

namespace
{
    using RegisterScriptCallbacks_t = void(__cdecl*)(lua_State*);
    RegisterScriptCallbacks_t oRegisterScriptCallbacks = nullptr;
    lua_CFunction             oLuaPrint = nullptr;
    lua_CFunction             oLuaAlert = nullptr;

    std::wstring g_scriptsDir;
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

    // SWBFE_Exec("debugmenu.invincible") -> 1 if the engine console accepted it, otherwise nil
    int __cdecl L_SWBFE_Exec(lua_State* L)
    {
        const char* cmd = Lua::tostring(L, 1);
        if (!cmd) { Lua::error(L, "SWBFE_Exec: string expected"); return 0; }
        if (EngineConsole::Execute(cmd)) { Lua::pushnumber(L, 1.0f); return 1; }
        return 0;
    }

    // SWBFE_ToggleFreeCam() -> 1 if toggled, nil if no match is running.
    // Use this instead of ScriptCB_Freecamera(): it switches the view and the controls together.
    int __cdecl L_SWBFE_ToggleFreeCam(lua_State* L)
    {
        if (FreeCam::Toggle()) { Lua::pushnumber(L, 1.0f); return 1; }
        return 0;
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
    ok &= CreateAndEnableHook(Game::Addr(Game::Rva::LuaAlert), reinterpret_cast<void*>(&Hooked_alert),
                              reinterpret_cast<void**>(&oLuaAlert), "luaB__ALERT");
    State::luaReady = true;
    return ok;
}
