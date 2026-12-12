// SWBFE Launcher
// Starts Battlefront.exe suspended, injects SWBFE.dll, then resumes the game.
//
// Usage:
//   SWBFELauncher.exe [game args...]
//   or as a Steam launch option:  "<path>\SWBFELauncher.exe" %command%
//     (Steam then passes the full path of Battlefront.exe as the first argument)
//
// Settings are read from SWBFE.ini next to the launcher (see SWBFE.ini in the repo).

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <string>
#include <vector>

namespace
{
    constexpr wchar_t kTitle[]       = L"SWBF Enhancement Launcher";
    constexpr wchar_t kDefaultExe[]  = L"Battlefront.exe";
    constexpr wchar_t kDefaultDll[]  = L"SWBFE.dll";
    constexpr wchar_t kSteamAppId[]  = L"1058020"; // Star Wars Battlefront (Classic, 2004)

    std::wstring g_iniPath;

    void Fail(const std::wstring& msg)
    {
        DWORD err = GetLastError();
        std::wstring text = msg;
        if (err != 0)
        {
            wchar_t* sys = nullptr;
            FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                           nullptr, err, 0, reinterpret_cast<LPWSTR>(&sys), 0, nullptr);
            text += L"\n\nError " + std::to_wstring(err);
            if (sys) { text += L": "; text += sys; LocalFree(sys); }
        }
        MessageBoxW(nullptr, text.c_str(), kTitle, MB_ICONERROR | MB_OK);
    }

    std::wstring DirOf(const std::wstring& path)
    {
        size_t pos = path.find_last_of(L"\\/");
        return pos == std::wstring::npos ? L"." : path.substr(0, pos);
    }

    std::wstring ModuleDir()
    {
        wchar_t buf[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, buf, MAX_PATH);
        return DirOf(buf);
    }

    std::wstring IniString(const wchar_t* section, const wchar_t* key, const wchar_t* def)
    {
        wchar_t buf[2048] = {};
        GetPrivateProfileStringW(section, key, def, buf, ARRAYSIZE(buf), g_iniPath.c_str());
        return buf;
    }

    bool FileExists(const std::wstring& path)
    {
        DWORD a = GetFileAttributesW(path.c_str());
        return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
    }

    bool EndsWithI(const std::wstring& s, const std::wstring& suffix)
    {
        return s.size() >= suffix.size() &&
               _wcsicmp(s.c_str() + s.size() - suffix.size(), suffix.c_str()) == 0;
    }

    std::wstring Quote(const std::wstring& s)
    {
        if (s.find_first_of(L" \t\"") == std::wstring::npos && !s.empty()) return s;
        return L"\"" + s + L"\"";
    }

    // Loads the DLL inside the (still suspended) target via a remote LoadLibraryW thread.
    bool InjectDll(HANDLE process, const std::wstring& dllPath)
    {
        const SIZE_T bytes = (dllPath.size() + 1) * sizeof(wchar_t);
        void* remote = VirtualAllocEx(process, nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (!remote) { Fail(L"VirtualAllocEx failed."); return false; }

        bool ok = false;
        if (WriteProcessMemory(process, remote, dllPath.c_str(), bytes, nullptr))
        {
            // kernel32 is mapped at the same address in every 32-bit process of this boot session,
            // so our own LoadLibraryW address is valid in the target. The launcher MUST be built as Win32.
            auto loadLibrary = reinterpret_cast<LPTHREAD_START_ROUTINE>(
                GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW"));

            HANDLE thread = CreateRemoteThread(process, nullptr, 0, loadLibrary, remote, 0, nullptr);
            if (thread)
            {
                if (WaitForSingleObject(thread, 30000) == WAIT_OBJECT_0)
                {
                    DWORD hmod = 0;
                    GetExitCodeThread(thread, &hmod);
                    ok = hmod != 0;
                    if (!ok) { SetLastError(0); Fail(L"LoadLibraryW returned NULL inside the game.\nIs " + dllPath + L" a 32-bit build and are its dependencies present?"); }
                }
                else Fail(L"Timed out waiting for the DLL to load.");
                CloseHandle(thread);
            }
            else Fail(L"CreateRemoteThread failed.");
        }
        else Fail(L"WriteProcessMemory failed.");

        VirtualFreeEx(process, remote, 0, MEM_RELEASE);
        return ok;
    }
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int)
{
    const std::wstring launcherDir = ModuleDir();
    g_iniPath = launcherDir + L"\\SWBFE.ini";

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);

    // 1) Resolve the game executable.
    //    Priority: first argument ending in .exe (Steam %command%) > ini GamePath > launcher folder.
    std::wstring gameExe;
    int firstGameArg = 1;
    if (argc > 1 && EndsWithI(argv[1], L".exe"))
    {
        gameExe = argv[1];
        firstGameArg = 2;
    }
    if (gameExe.empty())
    {
        std::wstring iniGame = IniString(L"Launcher", L"GamePath", L"");
        gameExe = iniGame.empty() ? launcherDir + L"\\" + kDefaultExe : iniGame;
    }
    if (!FileExists(gameExe))
    {
        SetLastError(0);
        Fail(L"Could not find the game executable:\n" + gameExe +
             L"\n\nPut the launcher next to Battlefront.exe or set GamePath in SWBFE.ini.");
        return 1;
    }
    const std::wstring gameDir = DirOf(gameExe);

    // 2) Resolve the hook DLL (absolute path, next to the launcher by default).
    std::wstring dll = IniString(L"Launcher", L"HookDll", kDefaultDll);
    if (dll.find(L':') == std::wstring::npos) dll = launcherDir + L"\\" + dll;
    if (!FileExists(dll))
    {
        SetLastError(0);
        Fail(L"Could not find the hook DLL:\n" + dll);
        return 1;
    }

    // 3) Build the command line: exe + passthrough args + extra args from the ini.
    //    The game understands e.g. /win /resolution W H /nointro /nomovies /noframelock /nosound.
    std::wstring cmd = Quote(gameExe);
    for (int i = firstGameArg; i < argc; ++i) cmd += L" " + Quote(argv[i]);
    std::wstring extra = IniString(L"Launcher", L"Arguments", L"");
    if (!extra.empty()) cmd += L" " + extra;
    LocalFree(argv);

    // 4) Make sure the Steam runtime / SteamStub know which app this is, so the game does not
    //    ask Steam to relaunch it (which would start a fresh, un-hooked process).
    SetEnvironmentVariableW(L"SteamAppId", kSteamAppId);
    SetEnvironmentVariableW(L"SteamGameId", kSteamAppId);

    // 5) Start suspended, inject, resume.
    STARTUPINFOW si{ sizeof(si) };
    PROCESS_INFORMATION pi{};
    std::vector<wchar_t> cmdBuf(cmd.begin(), cmd.end());
    cmdBuf.push_back(L'\0');

    if (!CreateProcessW(gameExe.c_str(), cmdBuf.data(), nullptr, nullptr, FALSE,
                        CREATE_SUSPENDED, nullptr, gameDir.c_str(), &si, &pi))
    {
        Fail(L"Failed to start " + gameExe);
        return 1;
    }

    if (!InjectDll(pi.hProcess, dll))
    {
        TerminateProcess(pi.hProcess, 1);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return 1;
    }

    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);

    // 6) Stay alive while the game runs (keeps Steam's "playing" state on the launcher when it
    //    is used as a launch option). Set WaitForExit=0 in the ini to exit immediately.
    DWORD exitCode = 0;
    if (GetPrivateProfileIntW(L"Launcher", L"WaitForExit", 1, g_iniPath.c_str()) != 0)
    {
        WaitForSingleObject(pi.hProcess, INFINITE);
        GetExitCodeProcess(pi.hProcess, &exitCode);
    }
    CloseHandle(pi.hProcess);
    return static_cast<int>(exitCode);
}
