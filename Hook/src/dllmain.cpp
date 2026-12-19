// SWBFE.dll -- injected into Battlefront.exe by SWBFELauncher.exe.
//
// Start-up sequence:
//   1. The launcher creates the game suspended and loads this DLL with a remote LoadLibraryW.
//   2. DllMain spawns InitThread (never do real work under the loader lock).
//   3. InitThread loads SWBFE.ini, opens the log and installs hooks on system DLLs
//      (user32, d3d9) immediately -- those are not touched by Steam's DRM.
//   4. The game's own .text is still encrypted by SteamStub at this point. InitThread waits until
//      the stub has decrypted it, verifies the build, then hooks game functions (Lua).
#include "Config.h"
#include "Game.h"
#include "Hooks.h"
#include "Log.h"
#include <MinHook.h>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string>

namespace
{
    HMODULE g_self = nullptr;

    std::wstring SelfDir()
    {
        wchar_t buf[MAX_PATH] = {};
        GetModuleFileNameW(g_self, buf, MAX_PATH);
        std::wstring p = buf;
        return p.substr(0, p.find_last_of(L"\\/"));
    }

    DWORD WINAPI InitThread(LPVOID)
    {
        const std::wstring dir = SelfDir();
        const std::wstring swbfeDir = dir + L"\\SWBFE";

        Config::Get().Load(dir + L"\\SWBFE.ini");
        Log::Init(swbfeDir, Config::Get().console);
        if (Config::Get().console) LuaConsole::StartInputThread();
        LOG("SWBF Enhancement loaded. Game base: 0x%08X", static_cast<unsigned>(Game::Base()));

        if (MH_Initialize() != MH_OK)
        {
            LOG("MH_Initialize failed - no hooks installed.");
            return 1;
        }

        Crash::Install(swbfeDir);
        Hooks::InstallWindowHooks();
        Hooks::InstallD3D9Hooks();

        LOG("Waiting for SteamStub to decrypt the game code...");
        if (!Game::WaitForUnpack(60000))
        {
            LOG("Game code never matched the expected signatures. Unsupported Battlefront.exe version? Game hooks disabled.");
            return 1;
        }
        LOG("Game code decrypted.");

        if (!Game::VerifyAll())
        {
            LOG("Some signatures did not match. Game hooks disabled to avoid crashing.");
            return 1;
        }

        Hooks::InstallLuaHooks(swbfeDir);
        Hooks::InstallGameWindowHooks();
        Hooks::InstallEngineConsoleHooks();
        Hooks::InstallFreeCamHooks();
        Events::Install();
        Props::Install();
        LOG("Initialisation complete.");
        return 0;
    }
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID)
{
    switch (reason)
    {
    case DLL_PROCESS_ATTACH:
        g_self = module;
        DisableThreadLibraryCalls(module);
        if (HANDLE t = CreateThread(nullptr, 0, InitThread, nullptr, 0, nullptr)) CloseHandle(t);
        break;
    case DLL_PROCESS_DETACH:
        // Process is exiting: do not unhook (other threads are already gone), just flush the log.
        // If the log ends without this line, the game was terminated without a normal exit.
        LOG("Game is exiting normally (DLL unloaded).");
        Log::Shutdown();
        break;
    }
    return TRUE;
}
