#include "Config.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdlib>

Config& Config::Get()
{
    static Config instance;
    return instance;
}

void Config::Load(const std::wstring& iniPath)
{
    auto b = [&](const wchar_t* key, bool def) {
        return GetPrivateProfileIntW(L"Hook", key, def ? 1 : 0, iniPath.c_str()) != 0;
    };
    console        = b(L"Console", console);
    luaPrint       = b(L"LuaPrint", luaPrint);
    autorunScripts = b(L"AutorunScripts", autorunScripts);
    showFpsInTitle = b(L"ShowFpsInTitle", showFpsInTitle);
    borderless     = b(L"Borderless", borderless);
    runInBackground= b(L"RunInBackground", runInBackground);
    debugMenu      = b(L"DebugMenu", debugMenu);
    {
        wchar_t key[32] = {};
        GetPrivateProfileStringW(L"Hook", L"MenuKey", L"0x70", key, 32, iniPath.c_str());
        menuKey = static_cast<int>(wcstol(key, nullptr, 0)) & 0xFF;
        if (menuKey == 0) menuKey = 0x70;
    }

    char title[256] = {};
    char path[MAX_PATH * 2] = {};
    WideCharToMultiByte(CP_ACP, 0, iniPath.c_str(), -1, path, sizeof(path), nullptr, nullptr);
    GetPrivateProfileStringA("Hook", "WindowTitle", "", title, sizeof(title), path);
    windowTitle = title;
}
